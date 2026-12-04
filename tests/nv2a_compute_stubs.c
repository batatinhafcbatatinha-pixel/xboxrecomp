#include <string.h>
#include "nv2a_gpu_compute.h"

void xbox_Nv2aNotify(uint32_t subchannel, uint32_t parameter)
{
    (void)subchannel;
    (void)parameter;
}

void xbox_FramebufferWindowPresentSurface(uint32_t fb_va, uint32_t pitch,
                                           uint32_t bpp, uint32_t sx, uint32_t sy)
{
    (void)fb_va;
    (void)pitch;
    (void)bpp;
    (void)sx;
    (void)sy;
}

int nv2a_gpu_transform(Nv2aVshState *state, const Nv2aVshInput *input,
                       Nv2aVshOutput *output, size_t count)
{
    (void)state;
    (void)input;
    (void)output;
    (void)count;
    return 0;
}

int nv2a_gpu_enabled(void) { return 0; }

int nv2a_gpu_host_buffers(size_t pixels, size_t texels, Nv2aGpuPixel **input,
                          Nv2aGpuPixel **output, uint32_t **texture)
{
    (void)pixels;
    (void)texels;
    (void)input;
    (void)output;
    (void)texture;
    return 0;
}

void nv2a_gpu_get_stats(Nv2aGpuStats *stats)
{
    if (stats)
        memset(stats, 0, sizeof(*stats));
}

int nv2a_gpu_draw(const Nv2aGpuParams *params, const Nv2aGpuPixel *input,
                  const uint32_t *texture, Nv2aGpuPixel *output)
{
    (void)params;
    (void)input;
    (void)texture;
    (void)output;
    return 0;
}

int nv2a_gpu_surface_upload(const Nv2aGpuPixel *pixels, size_t count)
{
    (void)pixels;
    (void)count;
    return 0;
}

int nv2a_gpu_surface_draw(const Nv2aGpuParams *params, const uint32_t *texture,
                          uint32_t stride, int zpass)
{
    (void)params;
    (void)texture;
    (void)stride;
    (void)zpass;
    return 0;
}

int nv2a_gpu_surface_download(Nv2aGpuPixel *pixels, size_t count,
                              uint64_t stats[3])
{
    (void)pixels;
    (void)count;
    (void)stats;
    return 0;
}

void nv2a_gpu_fallback(const char *reason) { (void)reason; }
void nv2a_gpu_report(void) {}
