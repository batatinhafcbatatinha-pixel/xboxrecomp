# MCPX APU Emulation Library
# Extracted from xemu (https://github.com/xemu-project/xemu)
#
# Voice Processor (VP): ADPCM/PCM decode, sample mixing, envelopes, filters
# Global Processor (GP): Stub - effects bypass
# Encode Processor (EP): Stub - direct mixbin passthrough

add_library(xbox_apu STATIC
    apu_core.c
    apu_vp.c
    apu_dsp.c
    apu_dsp_real.c
    apu_gp_watch.c
    dsp/dsp_runtime.c
    dsp/dsp_dma.c
    dsp/interp/dsp_cpu.c
    dsp/interp/debug.c
    apu_mmio_hook.c
    apu_xaudio2.c
    apu_sdl2.c
    apu_wav.c
)

target_include_directories(xbox_apu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# qemu_shim.h lives in nv2a/ - shared QEMU type abstraction
target_include_directories(xbox_apu PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../nv2a
    ${CMAKE_CURRENT_SOURCE_DIR}/dsp
)

if(MSVC)
    target_compile_options(xbox_apu PRIVATE
        /O2
        /W3
        /wd4244  # conversion warnings (float/double/int)
        /wd4146  # unary minus on unsigned
        /wd4267  # size_t to int conversion
    )
    target_compile_definitions(xbox_apu PRIVATE
        _CRT_SECURE_NO_WARNINGS
        _USE_MATH_DEFINES
    )
endif()

if(WIN32)
    # xaudio2_8 for XAudio2Create, which apu_xaudio2.c calls directly.
    # It was missing: nothing had ever referenced this library from a linked
    # target, so the archive was built and never pulled in, and the first
    # target to actually call into the APU failed at link with an undefined
    # XAudio2Create rather than at build time here.
    # dbghelp: apu_gp_watch.c names the guest code behind a RECOMP_GP_WATCH hit.
    target_link_libraries(xbox_apu PRIVATE platform kernel32 winmm xaudio2_8 ole32 dbghelp)
    # The sound output chosen in the launcher (port_input's audio devices):
    # port_input.c is already built into xbox_input on Windows.
    target_link_libraries(xbox_apu PRIVATE xbox_input)
else()
    # POSIX (macOS, Linux): platform layer (Win32 primitives on POSIX),
    # SDL2 for the audio device (apu_sdl2.c) and libm
    find_package(SDL2 REQUIRED)
    target_link_libraries(xbox_apu PRIVATE platform SDL2::SDL2 m)
    # The sound output chosen in the launcher: xbox_input has no port_input
    # here (its pads come from SDL2), so the APU builds it.
    target_sources(xbox_apu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/port_input/port_input.c)
endif()
target_include_directories(xbox_apu PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/port_input)
target_compile_definitions(xbox_apu PRIVATE XBOX_PORT_AUDIO)
