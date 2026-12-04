#!/usr/bin/env python3
"""settings_check: checks that the PC settings the launcher writes reach a running Xbox port (games/<game>).

usage: python tools/xboxport/settings_check.py games/<game> --game-files DIR [--seconds N] [--only NAME ...]

The ports with the Direct3D 8 HLE renderer read their [opcoes] ini next to the executable (the file named by
"ini" in the game's launcher.json) and print what they took from it ("[OPTIONS] ...") and what the renderer
does ("[HLE-D3D11] MSAA: ...", "swap N: F fps"). For each case this writes the keys, starts the built
executable from the folder that holds game_files for a few seconds, stops it and checks that output. The ini
is restored afterwards (removed again when it did not exist).
"""
import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

# name: (writes {key: value} in [opcoes], checks on the output: a text, or (regex, test of its numbers))
CASES = {
    'fps-60': ({'limite_fps': 60}, ['fps 60,', (r'swap \d+: ([\d.]+) fps', lambda v: 55 <= max(v) <= 62)]),
    'fps-30': ({'limite_fps': 30}, ['fps 30,', (r'swap \d+: ([\d.]+) fps', lambda v: 27 <= max(v) <= 32)]),
    'fps-unlimited': ({'limite_fps': 0, 'vsync': 0}, ['fps 0,', (r'swap \d+: ([\d.]+) fps', lambda v: max(v) > 62)]),
    'vsync-on': ({'vsync': 1}, ['vsync 1,']),
    'vsync-off': ({'vsync': 0}, ['vsync 0,']),
    'msaa-off': ({'msaa': 0}, [re.compile(r'MSAA: 1x')]),
    'msaa-4': ({'msaa': 4}, [re.compile(r'MSAA: 4x')]),
    'scale-720p': ({'resolucao': 2}, ['scale 2,']),
    'aspect-16-9': ({'proporcao': 1}, ['aspect 1,']),
    'window': ({'modo_tela': 0}, ['display 0,']),
    'borderless': ({'modo_tela': 1}, ['display 1,']),
    'vulkan': ({'api_grafica': 1}, ['api 1,', re.compile(r'(?i)dxvk|vulkan')]),
}


def write_ini(path, base, writes):
    lines = base.splitlines() if base else []
    if not any(l.strip().lower() == '[opcoes]' for l in lines):
        lines += ['[opcoes]']
    start = next(i for i, l in enumerate(lines) if l.strip().lower() == '[opcoes]')
    end = next((i for i in range(start + 1, len(lines)) if lines[i].strip().startswith('[')), len(lines))
    for key, value in writes.items():
        for i in range(start + 1, end):
            if re.match(rf'\s*{re.escape(key)}\s*=', lines[i], re.I):
                lines[i] = f'{key}={value}'
                break
        else:
            lines.insert(end, f'{key}={value}')
            end += 1
    path.write_text('\n'.join(lines) + '\n', encoding='utf-8')


def play_profile(game):
    """The environment the game's own tools/play.py gives the executable (its PROFILE), as play does."""
    play = game / 'tools' / 'play.py'
    if not play.is_file():
        return {}
    import ast
    for node in ast.parse(play.read_text(encoding='utf-8')).body:
        if isinstance(node, ast.Assign) and any(getattr(t, 'id', '') == 'PROFILE' for t in node.targets):
            return ast.literal_eval(node.value)
    return {}


def run(exe, cwd, seconds, profile):
    out = exe.parent / 'settings_check.log'
    env = {k: v for k, v in os.environ.items() if not k.startswith('RECOMP_')}
    env.update(profile)
    with out.open('wb') as log:
        p = subprocess.Popen([str(exe)], cwd=cwd, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            p.wait(seconds)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
    text = out.read_text(encoding='utf-8', errors='replace')
    out.unlink()
    return text


def check(text, expect):
    missing = []
    for e in expect:
        if isinstance(e, str):
            ok = e in text
        elif isinstance(e, tuple):
            values = [float(v) for v in re.findall(e[0], text)]
            ok = bool(values) and e[1](values)
            e = f'{e[0]} -> {values[-6:]}'
        else:
            ok = bool(e.search(text))
            e = e.pattern
        if not ok:
            missing.append(e)
    return missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('game')
    ap.add_argument('--game-files', required=True)
    ap.add_argument('--seconds', type=float, default=40)
    ap.add_argument('--only', nargs='*')
    args = ap.parse_args()
    game = Path(args.game).resolve()
    kit = json.loads((game / 'launcher.json').read_text(encoding='utf-8'))
    exe, ini = game / kit['exe'], game / kit['ini']
    files = Path(args.game_files).resolve()
    if files.name != 'game_files' or not exe.is_file():
        raise SystemExit('need the built executable and a folder named game_files')
    original = ini.read_bytes() if ini.is_file() else None
    profile = play_profile(game)
    failed = 0
    try:
        for name, (writes, expect) in CASES.items():
            if args.only and name not in args.only:
                continue
            write_ini(ini, original.decode('utf-8', errors='replace') if original else '', writes)
            text = run(exe, files.parent, args.seconds, profile)
            missing = check(text, expect)
            print(f'{"ok  " if not missing else "FAIL"} {name}' + (f'  missing: {missing}' if missing else ''))
            for l in [l for l in text.splitlines() if l.startswith('[OPTIONS]') or 'MSAA:' in l][:2]:
                print('       ' + l.strip()[:200])
            fps = re.findall(r'swap \d+: ([\d.]+) fps', text)
            if fps:
                print('       fps: ' + ' '.join(fps[-8:]))
            failed += bool(missing)
            time.sleep(1)
    finally:
        if original is None:
            ini.unlink(missing_ok=True)
        else:
            ini.write_bytes(original)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
