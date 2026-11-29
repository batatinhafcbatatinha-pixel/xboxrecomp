/* Windows only: the XAudio2 backend is COM and Windows-only; POSIX hosts use the SDL2
 * backend in apu_sdl2.c.
 */
#if defined(_WIN32)
/* Windows SDK only; no audio device required.
 * cmake -S tests/xaudio2 -B build/xaudio2-test
 * cmake --build build/xaudio2-test --config Debug
 * ctest --test-dir build/xaudio2-test -C Debug --output-on-failure
 *
 * The backend (src/apu/apu_xaudio2.c) queues every submission as its own
 * buffer in a ring of XA2_NUM_BUFS (32) slots of up to XA2_BUF_SAMPLES (1024),
 * bounds the queue in samples (XA2_MAX) and in buffers (two slots spare),
 * restarts a starved voice with a cushion of silence, and nudges the playback
 * rate toward XA2_TARGET queued samples.
 */
#define COBJMACROS
#include <windows.h>
#include <xaudio2.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FAKE_SLOTS 32          /* the backend's XA2_NUM_BUFS */
#define FAKE_BUF_BYTES (1024 * 4)

static HRESULT com_result, create_result, master_result, source_result;
static HRESULT start_result, submit_result;
static int com_refs, releases, master_destroys, source_destroys, failures;
static IXAudio2 engine;
static IXAudio2MasteringVoice master;
static IXAudio2SourceVoice source;
static IXAudio2MasteringVoiceVtbl master_vtable;
static IXAudio2SourceVoiceVtbl source_vtable;
static const BYTE *queued[FAKE_SLOTS];
static BYTE snapshots[FAKE_SLOTS][FAKE_BUF_BYTES];
static UINT32 queued_bytes[FAKE_SLOTS], queue_count;
static UINT64 played;          /* samples the fake voice has consumed */
static float last_ratio, last_volume;
static int ratio_calls, volume_calls;

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #test); failures++; \
} } while (0)

static HRESULT fake_com_init(void)
{
    if (SUCCEEDED(com_result)) com_refs++;
    return com_result;
}

static HRESULT fake_create(IXAudio2 **out)
{
    if (SUCCEEDED(create_result)) *out = &engine;
    return create_result;
}

static HRESULT fake_master(IXAudio2MasteringVoice **out)
{
    if (SUCCEEDED(master_result)) *out = &master;
    return master_result;
}

static HRESULT fake_source(IXAudio2SourceVoice **out)
{
    if (SUCCEEDED(source_result)) *out = &source;
    return source_result;
}

static void STDMETHODCALLTYPE destroy_master(IXAudio2MasteringVoice *voice)
{
    CHECK(voice == &master);
    master_destroys++;
}

static void STDMETHODCALLTYPE destroy_source(IXAudio2SourceVoice *voice)
{
    CHECK(voice == &source);
    source_destroys++;
    queue_count = 0;
}

/* No buffer the voice still holds was overwritten by a later submission. */
static void check_queued(void)
{
    for (UINT32 i = 0; i < queue_count; i++)
        CHECK(memcmp(queued[i], snapshots[i], queued_bytes[i]) == 0);
}

static void fake_state(XAUDIO2_VOICE_STATE *state, UINT32 flags)
{
    memset(state, 0, sizeof(*state));
    state->BuffersQueued = queue_count;
    if (!(flags & XAUDIO2_VOICE_NOSAMPLESPLAYED))
        state->SamplesPlayed = played;
}

static HRESULT fake_submit(const XAUDIO2_BUFFER *buffer)
{
    check_queued();
    if (FAILED(submit_result)) return submit_result;
    CHECK(queue_count < FAKE_SLOTS);
    CHECK(buffer->AudioBytes <= FAKE_BUF_BYTES);
    if (queue_count >= FAKE_SLOTS || buffer->AudioBytes > FAKE_BUF_BYTES) return E_FAIL;
    queued[queue_count] = buffer->pAudioData;
    queued_bytes[queue_count] = buffer->AudioBytes;
    memcpy(snapshots[queue_count], buffer->pAudioData, buffer->AudioBytes);
    queue_count++;
    return S_OK;
}

/* The voice finishes its oldest buffer. */
static void play_one(void)
{
    if (!queue_count) return;
    played += queued_bytes[0] / 4;
    for (UINT32 i = 0; i + 1 < queue_count; i++) {
        queued[i] = queued[i + 1];
        queued_bytes[i] = queued_bytes[i + 1];
        memcpy(snapshots[i], snapshots[i + 1], queued_bytes[i]);
    }
    queue_count--;
}

static HRESULT fake_ratio(float ratio)
{
    last_ratio = ratio;
    ratio_calls++;
    return S_OK;
}

static HRESULT fake_volume(IXAudio2MasteringVoice *voice, float volume)
{
    CHECK(voice == &master);
    last_volume = volume;
    volume_calls++;
    return S_OK;
}

/* Replace only external APIs; compile the real backend, including its ring. */
#define CoInitializeEx(...) fake_com_init()
#define CoUninitialize() ((void)--com_refs)
#define XAudio2Create(out, ...) fake_create(out)
#undef IXAudio2_CreateMasteringVoice
#define IXAudio2_CreateMasteringVoice(engine, out, ...) fake_master(out)
#undef IXAudio2_CreateSourceVoice
#define IXAudio2_CreateSourceVoice(engine, out, ...) fake_source(out)
#undef IXAudio2_Release
#define IXAudio2_Release(...) ((void)++releases)
#undef IXAudio2SourceVoice_Start
#define IXAudio2SourceVoice_Start(...) start_result
#undef IXAudio2SourceVoice_Stop
#define IXAudio2SourceVoice_Stop(...) ((void)0)
#undef IXAudio2SourceVoice_FlushSourceBuffers
#define IXAudio2SourceVoice_FlushSourceBuffers(...) ((void)0)
#undef IXAudio2SourceVoice_GetState
#define IXAudio2SourceVoice_GetState(source, state, flags) fake_state(state, flags)
#undef IXAudio2SourceVoice_SubmitSourceBuffer
#define IXAudio2SourceVoice_SubmitSourceBuffer(source, buffer, ...) fake_submit(buffer)
#undef IXAudio2SourceVoice_SetFrequencyRatio
#define IXAudio2SourceVoice_SetFrequencyRatio(source, ratio, ...) fake_ratio(ratio)
#undef IXAudio2MasteringVoice_SetVolume
#define IXAudio2MasteringVoice_SetVolume(voice, volume, ...) fake_volume(voice, volume)
#include "../../src/apu/apu_xaudio2.c"

static void reset(void)
{
    /* Fake resources are static, so even a broken cleanup can be reset. */
    g_xa2 = NULL;
    g_xa2_master = NULL;
    g_xa2_source = NULL;
    g_xa2_initialized = 0;
    g_xa2_next_buf = 0;
    g_xa2_frames_written = 0;
    memset(g_xa2_size, 0, sizeof(g_xa2_size));
    g_xa2_avg = XA2_TARGET;
    g_xa2_ratio = 1.0f;
    g_xa2_underruns = g_xa2_drops = g_xa2_submits = 0;
    g_xa2_volume = -1.0f;
    g_xa2_drain_expected = 0;
    com_refs = releases = master_destroys = source_destroys = 0;
    queue_count = 0;
    played = 0;
    last_ratio = last_volume = 0.0f;
    ratio_calls = volume_calls = 0;
    com_result = create_result = master_result = source_result = S_OK;
    start_result = submit_result = S_OK;
}

static void check_init_failures(HRESULT com_hr)
{
    HRESULT *stages[] = { &create_result, &master_result, &source_result, &start_result };
    for (int stage = 0; stage < 4; stage++) {
        reset();
        com_result = com_hr;
        *stages[stage] = E_FAIL;
        CHECK(xa2_init() == 0);
        CHECK(!xa2_is_active());
        CHECK(com_refs == 0);
        CHECK(releases == (stage >= 1));
        CHECK(master_destroys == (stage >= 2));
        CHECK(source_destroys == (stage >= 3));
        CHECK(!g_xa2 && !g_xa2_master && !g_xa2_source);
        xa2_shutdown();
        CHECK(releases == (stage >= 1));
    }
}

static int all_bytes(const BYTE *p, UINT32 n, BYTE value)
{
    for (UINT32 i = 0; i < n; i++)
        if (p[i] != value) return 0;
    return 1;
}

int main(void)
{
    static int16_t samples[2048][2];
    static int16_t period[256][2];

    master_vtable.DestroyVoice = destroy_master;
    source_vtable.DestroyVoice = destroy_source;
    master.lpVtbl = &master_vtable;
    source.lpVtbl = &source_vtable;

    /* Startup failures release what was created, in order. */
    check_init_failures(S_OK);
    check_init_failures(S_FALSE);
    check_init_failures(RPC_E_CHANGED_MODE);
    reset();
    com_result = E_FAIL;
    CHECK(xa2_init() == 0 && !xa2_is_active() && com_refs == 0);

    /* The fixed contract: 1024-sample buffers, a high mark at XA2_TARGET. */
    reset();
    CHECK(xa2_submit_samples(&samples[0][0], 256) == 0);   /* not initialized */
    CHECK(xa2_queued_samples() == 0 && xa2_samples_played() == 0);
    CHECK(xa2_init() == 1 && xa2_is_active());
    CHECK(xa2_init() == 1 && com_refs == 1);
    CHECK(xa2_get_buffer_size() == 1024);
    CHECK(xa2_get_buffer_count() == 2);
    {
        int low, high;
        xa2_pacing_marks(xa2_get_buffer_size(), xa2_get_buffer_count(), 256, &low, &high);
        CHECK(high == 2048 && low == 1024);
    }

    /* Each submission is queued at once as its own buffer, clamped to 1024
     * samples; a refused submission changes nothing. */
    memset(samples, 1, sizeof(samples));
    CHECK(xa2_submit_samples(&samples[0][0], 256) == 1);
    CHECK(queue_count == 1 && queued_bytes[0] == 256 * 4);
    CHECK(xa2_queued_samples() == 256);
    submit_result = E_FAIL;
    for (int i = 0; i < 3; i++) {
        memset(samples, 2 + i, sizeof(samples));
        CHECK(xa2_submit_samples(&samples[0][0], 1024) == 0);
        CHECK(g_xa2_next_buf == 1 && g_xa2_frames_written == 1);
        check_queued();
    }
    submit_result = S_OK;
    memset(samples, 7, sizeof(samples));
    CHECK(xa2_submit_samples(&samples[0][0], 2048) == 1);
    CHECK(queue_count == 2 && queued_bytes[1] == 1024 * 4);
    CHECK(all_bytes(snapshots[1], queued_bytes[1], 7));
    CHECK(xa2_queued_samples() == 256 + 1024);
    CHECK(g_xa2_frames_written == 2);

    /* Bounded in samples: refused once more than XA2_MAX (8192) are queued. */
    for (int i = 0; i < 7; i++)
        CHECK(xa2_submit_samples(&samples[0][0], 1024) == 1);
    CHECK(xa2_queued_samples() == 256 + 8 * 1024);
    CHECK(xa2_submit_samples(&samples[0][0], 1024) == 0);
    CHECK(queue_count == 9 && g_xa2_drops == 1);
    check_queued();
    play_one();                                       /* 8192 left: accepted */
    CHECK(xa2_submit_samples(&samples[0][0], 1024) == 1);
    CHECK(xa2_samples_played() == 256);
    xa2_shutdown();
    CHECK(!xa2_is_active() && releases == 1);
    CHECK(master_destroys == 1 && source_destroys == 1);
    xa2_shutdown();
    CHECK(releases == 1 && master_destroys == 1 && source_destroys == 1);

    /* Bounded in buffers: two of the 32 slots stay spare, so short buffers
     * stop at 30 even below XA2_MAX; the ring then wraps without
     * overwriting a buffer the voice still holds. */
    reset();
    CHECK(xa2_init() == 1);
    for (int i = 0; i < 30; i++) {
        memset(period, i + 1, sizeof(period));
        CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    }
    CHECK(xa2_submit_samples(&period[0][0], 256) == 0);
    CHECK(queue_count == 30 && g_xa2_drops == 1);
    for (int round = 0; round < 70; round++) {
        play_one();
        memset(period, 0x40 + round, sizeof(period));
        CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
        check_queued();
    }
    CHECK(queue_count == 30 && g_xa2_next_buf == 100 % 32);
    xa2_shutdown();

    /* Starvation: a voice that ran dry after audio started is one underrun,
     * and restarts with 1024 samples of silence ahead of the new audio. A
     * drain announced with xa2_expect_drain (a pause) is not an underrun. */
    reset();
    CHECK(xa2_init() == 1);
    memset(period, 3, sizeof(period));
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    CHECK(queue_count == 1 && xa2_underruns() == 0);  /* the first buffer is no underrun */
    play_one();
    CHECK(xa2_queued_samples() == 0);
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    CHECK(xa2_underruns() == 1);
    CHECK(queue_count == 2 && queued_bytes[0] == 1024 * 4 && queued_bytes[1] == 256 * 4);
    CHECK(all_bytes(snapshots[0], queued_bytes[0], 0) && all_bytes(snapshots[1], queued_bytes[1], 3));
    CHECK(xa2_queued_samples() == 1024 + 256);
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);   /* not dry: no cushion */
    CHECK(queue_count == 3 && xa2_underruns() == 1);
    xa2_expect_drain();
    while (queue_count) play_one();
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    CHECK(xa2_underruns() == 1 && queue_count == 2);      /* cushion, no underrun */
    while (queue_count) play_one();
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    CHECK(xa2_underruns() == 2);                          /* the announcement was used */
    xa2_expect_drain();
    CHECK(xa2_queued_samples() > 0);                      /* still playing: announcement void */
    while (queue_count) play_one();
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    CHECK(xa2_underruns() == 3);
    CHECK(xa2_samples_played() == played);
    xa2_shutdown();

    /* Rate nudge: a queue held above XA2_TARGET plays faster, one held below
     * plays slower, never beyond 0.5%. */
    reset();
    CHECK(xa2_init() == 1);
    for (int i = 0; i < 400; i++) {
        if (queue_count >= 8) play_one();
        CHECK(xa2_submit_samples(&samples[0][0], 1024) == 1);
    }
    CHECK(ratio_calls > 0 && last_ratio > 1.004f && last_ratio <= 1.005f);
    while (queue_count) play_one();
    xa2_queued_samples();
    CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    for (int i = 0; i < 400; i++) {
        play_one();
        CHECK(xa2_submit_samples(&period[0][0], 256) == 1);
    }
    CHECK(last_ratio < 0.997f && last_ratio >= 0.995f);
    xa2_shutdown();

    /* Volume: asked before the voice existed, applied when it opens; asked
     * later, applied at once. */
    reset();
    xa2_set_volume(0.25f);
    CHECK(volume_calls == 0);
    CHECK(xa2_init() == 1);
    CHECK(volume_calls == 1 && fabsf(last_volume - 0.25f) < 1e-6f);
    xa2_set_volume(0.0f);
    CHECK(volume_calls == 2 && last_volume == 0.0f);
    xa2_shutdown();

    /* Pacing contract (apu_core.c mcpx_apu_pace_step): one 256-sample period
     * is submitted only while xa2_queued_samples() < high. A voice that plays
     * at the device rate (32-sample steps, starting once the queue first
     * reaches the high mark) is never refused a period, never overwritten,
     * and never runs dry. */
    {
        int low, high, refused = 0, started = 0, credit = 0, submits = 0;
        reset();
        CHECK(xa2_init() == 1);
        xa2_pacing_marks(xa2_get_buffer_size(), xa2_get_buffer_count(), 256, &low, &high);
        for (int step = 0; step < 20000; step++) {
            if (started) {
                credit += 32;
                while (queue_count > 0 && credit >= (int)(queued_bytes[0] / 4)) {
                    credit -= (int)(queued_bytes[0] / 4);
                    play_one();
                }
                if (queue_count == 0) credit = 0;
            }
            if (xa2_queued_samples() < high) {
                memset(period, step & 0xff, sizeof(period));
                if (!xa2_submit_samples(&period[0][0], 256)) refused++;
                submits++;
            } else {
                started = 1;
            }
            check_queued();
        }
        printf("pacing 1024 x 2: marks %d..%d samples, %d periods, %d refused, %u underruns\n",
               low, high, submits, refused, xa2_underruns());
        CHECK(refused == 0);
        CHECK(xa2_underruns() == 0);
        CHECK(submits > 20000 * 32 / 256 - 16);   /* kept the device rate */
        xa2_shutdown();
    }

    /* The init line names the sizes (last, since stderr is redirected). */
    {
        char line[512] = "";
        FILE *f;
        reset();
        fflush(stderr);
        if (freopen("xa2_init_line.txt", "w", stderr)) {
            xa2_init();
            fflush(stderr);
            xa2_shutdown();
            fclose(stderr);
            f = fopen("xa2_init_line.txt", "r");
            if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
            if (!strstr(line, "32 x 1024-sample buffers")) {
                printf("FAIL: init line does not name 32 x 1024: %s\n", line);
                failures++;
            }
        }
    }

    printf("XAudio2 regression: %d failures\n", failures);
    return failures ? 1 : 0;
}

#else
#include <stdio.h>
int main(void) { printf("xaudio2: Windows-only, skipped\n"); return 77; }
#endif
