"""Generate and compile Black AOT code without launching game instructions."""
import argparse
import hashlib
import json
import os
import re
import shlex
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / 'project'
from toolkit import TOOLKIT
EXPECTED = 'df2739c372d254a90aeeccf5971d12097f22d89fbb90db021fda96dd4deb68f6'
WINDOWS = os.name == 'nt'
BUILD = Path(os.environ.get('BLACK_BUILD_ROOT', str(PROJECT / ('out' if WINDOWS else 'out-linux')))).resolve()


def parallel_args(jobs):
    """The jobs option of a build command.

    Under the launcher's worker monitor (PORT_WORKERS_AUTO=1 and a jobserver in MAKEFLAGS; port-installer's
    setup/port_workers.py) there is none: Ninja takes its jobs from the jobserver, which the monitor moves with the
    free RAM and the CPU. Otherwise it is the number given."""
    if os.environ.get('PORT_WORKERS_AUTO') == '1' and 'jobserver-auth' in os.environ.get('MAKEFLAGS', ''):
        return []
    return ['--parallel', str(jobs)]


def env_jobs():
    """PORT_JOBS: the number of jobs the launcher's setup chose (0 when it is not set)."""
    try:
        return max(0, int(os.environ.get('PORT_JOBS', '0')))
    except ValueError:
        return 0


def guard():
    size = sum(p.stat().st_size for p in PROJECT.rglob('*') if p.is_file())
    if not BUILD.is_relative_to(PROJECT):
        size += sum(p.stat().st_size for p in BUILD.rglob('*') if p.is_file())
    if size >= 2 * 1024 ** 3:
        raise RuntimeError('2 GiB project budget reached')


def run(command, cwd, log):
    guard()
    print(subprocess.list2cmdline(list(map(str, command))), flush=True)
    (ROOT / 'analysis').mkdir(exist_ok=True)
    with (ROOT / 'analysis' / log).open('w', encoding='utf-8') as stream:
        proc = subprocess.Popen(list(map(str, command)), cwd=cwd, stdout=stream,
                                stderr=subprocess.STDOUT,
                                env={**os.environ, 'PYTHONIOENCODING': 'utf-8'})
        try:
            while proc.poll() is None:
                guard()
                time.sleep(2)
        except BaseException:
            if WINDOWS:
                subprocess.run(['taskkill', '/PID', str(proc.pid), '/T', '/F'], capture_output=True)
            else:
                proc.kill()
            proc.wait()
            raise
        if proc.returncode:
            raise RuntimeError(f'Exit {proc.returncode}; see analysis/{log}')
    guard()


def strict_missing_code():
    """Make the generator's declared gaps explicit failures, preserving their addresses."""
    gen = PROJECT / 'src/recomp/gen'
    unresolved = gen / 'recomp_stubs_unresolved.c'
    trapped = []
    if unresolved.exists():
        text = unresolved.read_text(encoding='utf-8')
        for line in text.splitlines():
            match = re.match(r'void (\w+)\(void\).*(?:direct call|missing direct target) 0x([0-9A-Fa-f]+)', line)
            if match:
                trapped.append((match[1], int(match[2], 16)))
        strict = ['#include "recomp_funcs.h"', '#include <stdlib.h>', '#include <stdio.h>']
        for name, address in trapped:
            strict.append(f'void {name}(void) {{ fprintf(stderr, "Black: missing direct target 0x{address:08X}\\n"); abort(); }}')
        new_text = '\n'.join(strict) + '\n'
        if new_text != text:
            unresolved.write_text(new_text, encoding='utf-8')
    failed = []
    for path in gen.glob('recomp_*.c'):
        if path == unresolved:
            continue
        text = path.read_text(encoding='utf-8')
        names = re.findall(r'void (\w+)\(void\) \{ /\* translation failed \*/ \}', text)
        for name in names:
            text = text.replace(f'void {name}(void) {{ /* translation failed */ }}',
                                f'void {name}(void) {{ recomp_unimpl("translation failed: {name}", 0); }}')
        if names:
            path.write_text(text, encoding='utf-8')
            failed.extend(names)
    (ROOT / 'analysis/aot/strict-policy.json').write_text(json.dumps(dict(
        missingDirectTargets=[dict(name=n, address=f'0x{a:08X}') for n, a in trapped],
        failedTranslations=failed, policy='abort; no success/no-op substitution',
        gameExecuted=False), indent=2) + '\n', encoding='utf-8')



def analyze():
    """Disassembly and function identification of your default.xbe (analysis/, never published): the inputs of
    the translation. Same stages and options as scripts/analyze_local.py; skipped when already present."""
    analysis = ROOT / 'analysis'
    xbe, dis, identified = ROOT / 'default.xbe', analysis / 'disasm', analysis / 'func-id'
    if not (dis / 'functions.json').is_file():
        run([sys.executable, '-u', '-m', 'tools.xbe_parser', xbe, '--quiet', '--json', analysis / 'xbe-analysis.json'],
            TOOLKIT, 'xbe-parse.log')
        run([sys.executable, '-u', '-m', 'tools.disasm', xbe, '--analysis-json', analysis / 'xbe-analysis.json',
             '--text-only', '-o', dis], TOOLKIT, 'disasm.log')
    if not (identified / 'identified_functions.json').is_file():
        run([sys.executable, '-u', '-m', 'tools.func_id', xbe, '--functions', dis / 'functions.json',
             '--strings', dis / 'strings.json', '--xrefs', dis / 'xrefs.json', '-o', identified], TOOLKIT, 'func-id.log')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('stage', choices=['generate', 'configure', 'build'], default='generate', nargs='?')
    args = ap.parse_args()
    guard()
    BUILD.mkdir(parents=True, exist_ok=True)
    temporary = BUILD / 'compiler-temp'
    temporary.mkdir(exist_ok=True)
    os.environ['TMP'] = os.environ['TEMP'] = str(temporary)
    if hashlib.sha256((ROOT / 'default.xbe').read_bytes()).hexdigest() != EXPECTED:
        raise RuntimeError('Wrong Black executable identity')
    if args.stage == 'generate':
        analyze()
        run([sys.executable, '-u', '-m', 'tools.recomp', '--guest-cpu-yield', ROOT / 'default.xbe', '--all',
             '--game-name', 'Black USA', '--disasm-dir', ROOT / 'analysis/disasm',
             '--func-id-dir', ROOT / 'analysis/func-id', '--split', '128',
             '--gen-dir', PROJECT / 'src/recomp/gen', '-o', ROOT / 'analysis/aot'],
            TOOLKIT, 'aot-generation.log')
        strict_missing_code()
        subprocess.run([sys.executable, str(ROOT / 'scripts/recover_direct_leaves.py')], check=True)
        subprocess.run([sys.executable, str(ROOT / 'scripts/recover_boot_functions.py')], check=True)
        subprocess.run([sys.executable, str(ROOT / 'scripts/recover_missing_functions.py')], check=True)
        subprocess.run([sys.executable, str(ROOT / 'scripts/lower_native_instructions.py')], check=True)
        return
    if not (PROJECT / 'src/recomp/gen/recomp_funcs.h').is_file():
        raise RuntimeError('Generate AOT code first: generate-native.cmd')
    subprocess.run([sys.executable, str(ROOT / 'scripts/recover_direct_leaves.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/recover_boot_functions.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/recover_missing_functions.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/lower_native_instructions.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/wrap_native_gpu.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/make_native_copies.py')], check=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts/apply_native_overrides.py')], check=True)
    run(['cmake', '-S', PROJECT, '-B', BUILD, '-G', 'Ninja',
         '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_C_COMPILER=' + ('clang-cl' if WINDOWS else 'clang'),
         # e.g. BLACK_CMAKE_ARGS="-DDXVK_NATIVE_DIR=... -DVKD3D_DIR=..." on Linux
         *shlex.split(os.environ.get('BLACK_CMAKE_ARGS', ''))], ROOT, 'native-configure.log')
    if args.stage == 'build':
        run(['cmake', '--build', BUILD, *parallel_args(os.environ.get('BLACK_BUILD_JOBS') or env_jobs() or 2)], ROOT, 'native-build.log')
        (ROOT / 'build-location.txt').write_text(str(BUILD) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
