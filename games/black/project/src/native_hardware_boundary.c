/* The native host never dispatches an emulated NV2A command stream.
 * Keep a fatal boundary if the kernel's disabled hardware path is reached. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "black_win32.h"
static void unsupported(const char *name) {
    fprintf(stderr, "Black native host: unsupported hardware path %s\n", name);
    abort();
}
void nv2a_pb_scan(uint32_t put) {
    (void)put; unsupported("nv2a_pb_scan");
}
void nv2a_pb_scan_segment(uint32_t start, uint32_t end) {
    (void)start; (void)end; unsupported("nv2a_pb_scan_segment");
}
void nv2a_pb_scan_report(void) { unsupported("nv2a_pb_scan_report"); }
void nv2a_pb_resync(uint32_t get) { (void)get; unsupported("nv2a_pb_resync"); }
int nv2a_pb_dma_walk(void) { unsupported("nv2a_pb_dma_walk"); return 0; }
int nv2a_pb_scan_in_call(void) { return 0; }
void xbox_OhciReport(void) { fprintf(stderr, "Black native host: no OHCI controller attached\n"); }
void xbox_OhciServicePendingInterrupts(void) {
    /* No OHCI device is attached in SetNoHardware mode, hence no queued
     * completions to deliver. This does not synthesize guest USB interrupts
     * or claim that a controller is connected. Guest MMIO stays unmapped. */
    static LONG reported;
    if (InterlockedCompareExchange(&reported, 1, 0) == 0)
        fprintf(stderr, "Black native host: OHCI queue empty; native input not integrated\n");
}
void xbox_FramebufferWindowSetTitle(const uint16_t *name, int count) {
    char title[512];
    int length = 0;
    while (length < count && length < 127 && name[length]) ++length;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, (const WCHAR *)name,
                                   length, title, sizeof(title)-1, NULL, NULL);
    title[bytes > 0 ? bytes : 0] = 0;
    fprintf(stderr, "Black native host title: %s\n", title);
}
/* The scanout window belongs to the emulated framebuffer path; natively the D3D11 renderer presents at Swap, so
 * the kernel's display-mode notifications have nothing to drive. */
void xbox_FramebufferWindowSet(uint32_t address, uint32_t pitch) { (void)address; (void)pitch; }
void xbox_FramebufferWindowStart(void) {}
/* The NV2A executor's present and statistics calls (src/kernel/nv2a_pb_exec.c) are unreachable natively too. */
void xbox_FramebufferWindowPresentSurface(uint32_t fb_va, uint32_t pitch, uint32_t bpp, uint32_t sx, uint32_t sy) {
    (void)fb_va; (void)pitch; (void)bpp; (void)sx; (void)sy; unsupported("xbox_FramebufferWindowPresentSurface");
}
void xbox_FramebufferWindowSetAA(uint32_t sy) { (void)sy; }
void xbox_FramebufferWindowFrameStats(uint32_t draws) { (void)draws; }
int xbox_VideoIsPlaying(void) { unsupported("xbox_VideoIsPlaying"); return 0; }
int xbox_VideoPlayFile(const char *path) { (void)path; unsupported("xbox_VideoPlayFile"); return 0; }

/* Keyboard state from the native renderer's window goes to the runtime's keyboard (src/input/keyboard.c), which
 * pad 0 reads through xinput_device.c. */
void xbox_InputKeySet(int vk, int down);
void xbox_InputKeysClear(void);
void black_key_event(int key, int down)
{
    if (key < 0) { xbox_InputKeysClear(); return; }   /* focus lost */
    if (key < 256) xbox_InputKeySet(key, down != 0);
}
/* No OHCI controller in the native host: no guest address belongs to it. */
int xbox_OhciOwnsAddress(uint32_t xbox_va) { (void)xbox_va; return 0; }
int xbox_OhciHandleMmio(void *ctx, uint32_t xbox_va) { (void)ctx; (void)xbox_va; return 0; }
