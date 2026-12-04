# Runtime reapplication audit

Reference: `15f46cc`; upstream reference: `37b61d5`; merge base: `193e2995ffaec871bb3be43a43bd66aa5fccfeb1`. Starting checkout: `428c6ab`, branch `fix/reapply-ours`.

## Result and limits

Restored the DMA walk as the default, resident GPU synchronization at flip/semaphore completion, executor ownership for framebuffer dumps, presentation compatibility, and correct physical-pixel handling. Two requested port builds link successfully. The third does not link; details below. No game was launched, no generated source was changed, and nothing was pushed. Loading completion remains unverified.

The most relevant lost behavior is the default segment walk: its learned lowest PUT skips commands at the actual ring base. The older implementation explicitly followed GET/JUMP/CALL to preserve ordered software notifications. The current DMA scanner already implements that behavior, including partial methods and published GET, but was opt-in. It is now the default; `RECOMP_PB_WALK=segment` retains the comparison path. `xbox_Nv2aNotify`, interrupt delivery, and W1C completion are present in the bridge. Whether the real workload completes that handshake requires the owner's run.

## Changes

- `src/kernel/nv2a_pb_scan.c`: default to DMA, preserve the current scanner API and partial-packet state, sample the vblank clock at DMA walk start as the segment walk does.
- `src/kernel/xbox_memory_layout.c`: update the legacy-mode comment; keep upstream GET initialization/resynchronization and later runtime work.
- `src/kernel/nv2a_pb_exec.c`: restore executor-thread marking, GPU download before FLIP_STALL and the direct semaphore release, per-flip span-cache expiration, and the missing diagnostic format argument. Remove duplicate vertex AA scaling. Keep upstream physical clip/vertex coordinates and rasterize them once; resolve AA only at scanout/dump. Use one 2048-wide depth-buffer definition for allocation, CPU indexing, and GPU readback; the merged file previously used 2048 above a later 1280 redefinition.
- `src/video/fb_present.c`: restore `xbox_FramebufferWindowPresent`, validate surface arguments, and advance by `sy` physical rows per resolved output row. Keep the SRW publication lock, legacy 8-byte-pitch presentation, and current presenter.
- Regression fixtures cover default DMA selection, physical AA clear bounds, and resolved AA row selection. The already-pending shared compute stubs and two CMake references are included to make the existing CPU-only raster/texture tests link without a hardware backend. They were present before this task.

## Missing-line audit

Method: for every file modified from the merge base to `15f46cc`, take the added lines from `git diff`, then count those whose exact text is absent from the current file. UTF-8 decoding; whitespace is significant; repeated added lines count repeatedly. This is a textual inventory, not a semantic coverage metric. Current `src/` count: **812**. Restoring identical spelling is inappropriate where it would replace newer APIs. Counts and dispositions for every runtime file with remaining lines follow.

| File under src/ | Lines | Disposition of remaining blocks |
| --- | ---: | --- |
| kernel/nv2a_pb_exec.c | 122 | Array declaration differs by comment; fetch validation uses `guest_span_ok` and `attr_elem_bytes`. Hardware parameter/combiner/atlas construction lives in `gpu_xf_triangle`; CPU fallback now uses the ordered batch queue. GPU transforms use dynamically allocated inputs, immediate attributes, snapshots and constant writeback. AA sample expansion is deliberately replaced by upstream physical coordinates, including clear bounds and depth indexing. Present calls retain the new signature/AA metadata. Old clip-space helpers are superseded by `xf_clip_dist`/`xf_clip_poly`: they avoid assuming viewport scale constants. This retains upstream near/eye clipping rather than restoring the old far-plane inference; far-plane equivalence is not claimed. Thread marking, flip synchronization/cache expiration and report format were restored. |
| apu/apu_xaudio2.c | 103 | Non-Windows ring/output code moved to `apu_sdl2.c`; Windows starvation accounting now distinguishes intentional drains and uses current backend counters. Keep later ASIO support and the current output contract. |
| apu/apu_core.c | 97 | Low-RAM tags replaced by physical RAM naming/aliases and a live contiguous-page map, including high RAM support. ISR lock/IRQL/token operations are retained in `apu_call_isr` with deferred delivery. DSP output, capture timing and backend submission are in the expanded monitor path; the legacy mixer is not substituted for DSP output. Shadow comparison is a callback (`g_apu_shadow_compare`) instead of a hard HLE dependency. The old physical-resolution A/B switch is not restored over the new addressing policy. |
| kernel/kernel_bridge.c | 89 | Thread creation now wraps `bridge_spawn_guest_thread` with guest objects/TLS and token ownership. Callback register snapshots replace ESP-only restoration. Synchronization keeps per-interrupt exclusion and adds the dispatch gate. Nanosecond paced vblank/timer scheduling replaces the QPC helper; explicit off/tick/paced modes and current gate semantics stay. Timer paths retain OHCI/notification processing before DPCs/timeouts. Event preparation moved to `ke_guest_event_prepare`, with corrected successful WaitAll/WaitAny consumption. The old guest lock is named `RECOMP_PORT_GUEST_LOCK` to coexist with the newer CPU gate. Old address-specific trace and `RECOMP_VBLANK_HZ` diagnostics are intentionally not restored. |
| apu/apu_vp.c | 80 | Upstream linear interpolation stores state in each device's voice filter rather than a global source queue; source consumption is computed without over-reading. Voice-end versus starvation behavior is retained through active state. The old global queue and `RECOMP_VP_NORESAMPLE` comparison switch are not restored. Existing VP tests pass; no claim of bit-identical resampling. |
| video/fb_present.c | 67 | Producer/consumer mutual exclusion is provided by exclusive/shared SRW locking and `fb_copy_presented_frame`. INIT_ONCE/critical-section plumbing and event wake scheduling are superseded by the current presenter/vsync loop; timing equivalence is not claimed. Keyboard storage/API moved to `src/input/keyboard.c`; POSIX presentation is in `fb_present_sdl.c`. Wrapper and sample-row behavior restored; legacy bpp=8 support retained. |
| kernel/kernel_path.c | 55 | Partition geometry/table construction is shared through `s_part_sectors` and `xbox_build_partition_table`; POSIX uses sparse open/pwrite/ftruncate. Bare device parsing uses `xbox_partition_device_digit`. Case resolution uses `fold_case`. Save-root override and rule-boundary handling are later functionality and remain. |
| platform/mmio_decode.h | 55 | Generic two-operand/group-1 ALU decoder covers the removed register-read operations. `mmio_alu`, sized register helpers and immediate decoding replace the duplicated switches and improve flags/subregister handling. Decoder tests pass. |
| input/xinput_device.c | 43 | Shared keyboard module/poll and merge replace hardcoded local key mapping and platform key definitions. Native pad retrieval retains current port-input integration. Keep remapping and merged keyboard behavior. |
| kernel/nv2a_pb_scan.c | 41 | Old `nv2a_pb_run` is replaced by the current DMA scanner/resync API. JUMP/CALL/RETURN and partial methods are already covered there; this change restores selection of that path. Method counting and the constant-upload fast path remain. |
| kernel/xbox_memory_layout.c | 17 | Old local GET loop replaced by scanner-owned GET with explicit resync; restored DMA selection makes it active. Trace uses current trace gating; native-renderer and flip-hold acknowledgement rules remain. |
| usb/ohci.c | 15 | Bus resolution follows physical RAM aliases. ISR save/restore, object locking, IRQL and guest tokens are in the current service routine; dispatch-gate/posted interrupt handling replaces the old bounded-only holdoff. Connection trace wording differs. |
| kernel/kernel_xbox.c | 14 | `video_flags` centralizes current EEPROM video flags and retains both old widescreen/whole-value overrides alongside newer settings. Do not restore obsolete flag composition. |
| kernel/kernel_memory.c | 4 | `MmGetPhysicalAddress` uses `xbox_PhysRamName`; restoring tagged addresses would disagree with the newer APU/OHCI resolution scheme. |
| kernel/xbox_memory_layout.h | 4 | Runtime-selected region/stack locations replace compile-time override guards. |
| platform/win32_compat.c | 3 | `GetFileAttributesA(LPCSTR)` remains with the current implementation/signature and error handling. |
| apu/apu_mmio_hook.c | 3 | Architecture/platform include routing changed for portable context handling; decoder integration remains. |

Outside `src/`, the inventory also finds two HLE attribution-comment lines and 13 translator/test lines, plus project/build/launcher/documentation differences. This pass does not roll back those newer project APIs or reconstruct the prior 24-commit history. In particular the >=6 acknowledgement-site acceptance and later build-worker settings must remain. The task's ten priority runtime files were inspected; the remaining project differences are not claimed as a completed historical audit.

## Validation

All commands ran from this worktree with LLVM `D:/llvm22`. Logs are private under `.local/` and are not committed.

- Root CTest: 7/7 passed (`check-root.log`).
- Standalone CTest projects passed: xaudio2, apu_vp, apu_irq, apu_mixdown, kernel_regressions, memory_regressions, vblank_ack, nv2a_raster_batch, nv2a_tex_filter (12 tests), input_map, cmake_d3d8_consumer, nv2a_pb_walk, mmio_decode, fb_present. For input_map the first stale build directory lacked build.ninja; the existing `input_map-cl` directory rebuilt and passed.
- Final affected fixtures rebuilt and passed after the final source changes. Negative controls restored each old defect separately: default DMA selection, AA presentation row stride and duplicate raster sample expansion each made its regression fail (CTest exit 8). Restoring the fix made each pass (exit 0). Evidence: `negative-*.log` and `positive-*.log`.
- First requested port: build helper with `--reuse-generated` and LLVM22, exit 0 (`build-a.log`).
- Second requested port: existing configured build rebuilt with LLVM22, exit 0 (`build-b.log`). Its helper does not accept `--llvm-dir`.
- Third requested port: existing configured build compiled the changed runtime, then failed linking (`build-c.log`): `xbox_apu.lib` and `xbox_usb.lib` absent; duplicate symbols `sub_00082210`, `sub_002744C9`, `sub_002744E8` between generated units and overrides. Its requested helper path does not exist. Generated-code/override reconciliation is left to the lead under the briefing's provenance restriction; no link-success claim is made.
- `tests/audio_mixer/run.py` could not start its compiler (WinError 2; `check-audio_mixer.log`). It is not a passing test.
- `git diff --check` passes.

Hardware compute readback, real interrupt handshakes, and progress beyond loading require the owner's execution. The build/test gates are therefore partially complete, not full acceptance.
