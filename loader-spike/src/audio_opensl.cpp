// G10.3a: OpenSL ES core + float32 software mixer + miniaudio (WASAPI + null) backend + WAV test dump.
// Replaces the silent OpenSL ES stub in shims.cpp when built with -DG103A.
#ifdef G103A

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

// Compile miniaudio lean: ONLY WASAPI + null backends, no decoding/encoding/node-graph/engine.
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MA_ENABLE_NULL
#include "../include/miniaudio.h"

#define SYSV __attribute__((sysv_abi))
extern void slog(const char* fmt, ...);
extern const std::string& g91_startup_ini_path();

namespace {

constexpr uint32_t kOutRate = 48000;
constexpr uint32_t kOutChannels = 2;
constexpr uint32_t kPeriodMs = 20;
constexpr float kMasterGain = 0.75f;
#ifdef G103B
constexpr size_t kMaxActiveVoices = 64;
constexpr float kGainRampSamples = 384.0f;   // 8 ms @ 48 kHz: smooth slider & 3D volume transitions without pops
#endif

typedef uint32_t SLres;
typedef void (SYSV *PFN_BqCb)(void* caller, void* pContext);

struct SLDataSource {
    void* pLocator;
    void* pFormat;
};

#ifdef G103B
struct SLDataLocator_ABQ {
    uint32_t locatorType;
    uint32_t numBuffers;
};
#endif

struct SLDataFormat_PCM {
    uint32_t formatType;
    uint32_t numChannels;
    uint32_t samplesPerSec;   // milliHz (e.g. 44100000)
    uint32_t bitsPerSample;
    uint32_t containerSize;
    uint32_t channelMask;
    uint32_t endianness;
};

struct SLAndroidSimpleBufferQueueState {
    uint32_t count;
    uint32_t index;
};

// 5 OpenSL ES interface IDs imported by liborigingame.so
static char g_sl_iid_bytes[5][16];
static const void* g_iid_engine = g_sl_iid_bytes[0];
static const void* g_iid_play   = g_sl_iid_bytes[1];
static const void* g_iid_volume = g_sl_iid_bytes[2];
static const void* g_iid_pitch  = g_sl_iid_bytes[3];
static const void* g_iid_abq    = g_sl_iid_bytes[4];

struct BufChunk {
    const uint8_t* ptr;
    uint32_t bytes;
    uint32_t frames;
};

struct SlObj;
struct SlItf {
    const void* vtbl;
    SlObj* owner;
};

struct SlObj {
    int kind = 0;   // 0=Engine, 1=OutputMix, 2=AudioPlayer
    SlItf obj{}, eng{}, play{}, bq{}, vol{}, pitch{};

    // AudioPlayer state
    uint32_t channels = 2;
    uint32_t sample_rate = 44100;
    uint32_t bits = 16;
    uint32_t play_state = 1;   // 1=STOPPED, 2=PAUSED, 3=PLAYING
    int16_t vol_mb = 0;        // 0 mB = 1.0 linear
    int16_t pitch_pm = 1000;   // 1000 = 1.0x
    uint32_t mute = 0;
    float gain = 1.0f;
#ifdef G103B
    float cur_gain = 1.0f;
    bool is_stream = false;
#ifdef G111
    bool dedup_muted = false;
#endif
    long long voice_id = 0;
    LARGE_INTEGER create_qpc{};
    LARGE_INTEGER play_qpc{};
    bool has_play_qpc = false;
    bool first_audible_recorded = false;
    int vol_changes = 0;
    int16_t min_vol_mb = 0;
    int16_t max_vol_mb = -9600;
    int pitch_changes = 0;
    int16_t min_pitch_pm = 1000;
    int16_t max_pitch_pm = 1000;
    int enqueue_count = 0;
    int cb_count = 0;
    uint32_t max_queue_depth = 0;
    bool looped = false;
#endif

    std::deque<BufChunk> queue;
    double frac_pos = 0.0;
    uint32_t played_index = 0;
    PFN_BqCb cb = nullptr;
    void* cb_ctx = nullptr;

    bool destroying = false;
    bool deferred_delete = false;
};

struct CbItem {
    SlObj* owner;
    void* caller;
    PFN_BqCb cb;
    void* ctx;
};

// CLI / INI config
static std::string g_wav_path;
static bool g_force_null = false;
#ifdef G103B
static std::string g_stems_dir;
static FILE* g_stem_mix_file = nullptr;
static FILE* g_stem_stream_file = nullptr;
static FILE* g_stem_sfx_file = nullptr;
static std::atomic<long long> g_stem_frames{0};
static std::vector<float> g_stream_buf;
static std::vector<float> g_sfx_buf;
static std::atomic<long long> g_voices_evicted{0};
static std::atomic<long long> g_limiter_hits{0};
static std::atomic<long long> g_clipped_samples{0};
static std::atomic<long long> g_pitch_non1_voices{0};
static std::atomic<long long> g_loop_voices{0};
static std::atomic<long long> g_3d_attenuated_voices{0};
static std::mutex g_stat_mx;
static std::unordered_map<uint64_t, long long> g_fmt_counts;
static std::vector<double> g_latencies_ms;
static int g_detail_log_count = 0;
#endif

// Runtime state
static std::atomic<bool> g_active{false};
static std::atomic<bool> g_silent_fallback{false};
static std::atomic<bool> g_shutdown_done{false};

// Counters
static std::atomic<long long> g_players_created{0};
static std::atomic<long long> g_players_destroyed{0};
static std::atomic<long long> g_bq_enqueued{0};
static std::atomic<long long> g_bq_callbacks{0};
static std::atomic<long long> g_underruns{0};
static std::atomic<long long> g_peak_active_voices{0};
static std::atomic<long long> g_wav_frames{0};

// Mixer & voices
static std::mutex g_mix_mx;
static std::vector<SlObj*> g_voices;

// Callback dispatch thread (FM_AudioCb)
static std::mutex g_cb_mx;
static std::condition_variable g_cb_cv;
static std::condition_variable g_cb_done_cv;
static std::deque<CbItem> g_cb_q;
static SlObj* g_cb_in_flight = nullptr;
static bool g_cb_stop = false;
static DWORD g_cb_tid = 0;
static std::thread g_cb_thread;

// WAV writer (written only from audio callback thread + closed on shutdown)
static FILE* g_wav_file = nullptr;
static std::vector<int16_t> g_wav_scratch;

// miniaudio context & device
static ma_context g_ma_ctx;
static bool g_ma_ctx_init = false;
static ma_device g_ma_dev;
static bool g_ma_dev_init = false;

// Timing / underrun tracking
static LARGE_INTEGER g_qpc_freq{};
static LARGE_INTEGER g_start_qpc{};
static LARGE_INTEGER g_last_cb_qpc{};
static bool g_has_cb_qpc = false;

static float mb_to_gain(int16_t mb, uint32_t mute) {
    if (mute || mb <= -9000) return 0.0f;
    if (mb >= 0) return 1.0f;
    return powf(10.0f, (float)mb / 2000.0f);
}

static bool read_audio_enabled_ini() {
    const std::string& path = g91_startup_ini_path();
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return true;   // default enabled=1
    bool in_audio = false;
    bool enabled = true;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
        size_t b = s.find_first_not_of(" \t");
        if (b == std::string::npos) continue;
        s = s.substr(b);
        if (s[0] == '#' || s[0] == ';') continue;
        if (s[0] == '[') { in_audio = (s == "[audio]"); continue; }
        if (!in_audio) continue;
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string k = s.substr(0, eq), v = s.substr(eq + 1);
        while (!k.empty() && (k.back() == ' ' || k.back() == '\t')) k.pop_back();
        size_t vb = v.find_first_not_of(" \t");
        v = (vb == std::string::npos) ? "" : v.substr(vb);
        if (k == "enabled") {
            enabled = !(v == "0" || v == "off" || v == "false" || v == "OFF" || v == "FALSE");
        }
    }
    fclose(f);
    return enabled;
}

static void wav_open(const std::string& path) {
    if (path.empty()) return;
    g_wav_file = fopen(path.c_str(), "wb");
    if (!g_wav_file) {
        slog("G10.3a WAV open FAILED: %s", path.c_str());
        return;
    }
    uint8_t hdr[44] = {};
    memcpy(hdr + 0, "RIFF", 4);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    uint32_t fmt_sz = 16;
    uint16_t audio_fmt = 1;   // PCM
    uint16_t ch = (uint16_t)kOutChannels;
    uint32_t sr = kOutRate;
    uint32_t byte_rate = sr * ch * 2;
    uint16_t block_align = (uint16_t)(ch * 2);
    uint16_t bps = 16;
    memcpy(hdr + 16, &fmt_sz, 4);
    memcpy(hdr + 20, &audio_fmt, 2);
    memcpy(hdr + 22, &ch, 2);
    memcpy(hdr + 24, &sr, 4);
    memcpy(hdr + 28, &byte_rate, 4);
    memcpy(hdr + 32, &block_align, 2);
    memcpy(hdr + 34, &bps, 2);
    memcpy(hdr + 36, "data", 4);
    fwrite(hdr, 1, 44, g_wav_file);
    slog("G10.3a WAV recording opened: %s (48000 Hz, 16-bit stereo)", path.c_str());
}

static void wav_close() {
    if (!g_wav_file) return;
    uint64_t frames = (uint64_t)g_wav_frames.load();
    uint32_t data_bytes = (uint32_t)(frames * kOutChannels * 2ULL);
    uint32_t riff_bytes = 36u + data_bytes;
    fseek(g_wav_file, 4, SEEK_SET);
    fwrite(&riff_bytes, 1, 4, g_wav_file);
    fseek(g_wav_file, 40, SEEK_SET);
    fwrite(&data_bytes, 1, 4, g_wav_file);
    fclose(g_wav_file);
    g_wav_file = nullptr;
    slog("G10.3a WAV finalized: %llu frames (%.2f s, %u data bytes) -> %s",
         (unsigned long long)frames, (double)frames / (double)kOutRate, data_bytes, g_wav_path.c_str());
}

#ifdef G103B
static FILE* wav_open_one(const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) { slog("G10.3b stem WAV open FAILED: %s", path.c_str()); return nullptr; }
    uint8_t hdr[44] = {};
    memcpy(hdr + 0, "RIFF", 4);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    uint32_t fmt_sz = 16; uint16_t audio_fmt = 1, ch = (uint16_t)kOutChannels, block_align = (uint16_t)(ch * 2), bps = 16;
    uint32_t sr = kOutRate, byte_rate = sr * ch * 2;
    memcpy(hdr + 16, &fmt_sz, 4); memcpy(hdr + 20, &audio_fmt, 2); memcpy(hdr + 22, &ch, 2);
    memcpy(hdr + 24, &sr, 4); memcpy(hdr + 28, &byte_rate, 4); memcpy(hdr + 32, &block_align, 2);
    memcpy(hdr + 34, &bps, 2); memcpy(hdr + 36, "data", 4);
    fwrite(hdr, 1, 44, f);
    return f;
}

static void wav_close_one(FILE*& f, uint64_t frames, const std::string& label) {
    if (!f) return;
    uint32_t data_bytes = (uint32_t)(frames * kOutChannels * 2ULL);
    uint32_t riff_bytes = 36u + data_bytes;
    fseek(f, 4, SEEK_SET); fwrite(&riff_bytes, 1, 4, f);
    fseek(f, 40, SEEK_SET); fwrite(&data_bytes, 1, 4, f);
    fclose(f); f = nullptr;
    slog("G10.3b stem WAV finalized (%s): %llu frames (%.2f s)", label.c_str(), (unsigned long long)frames, (double)frames / (double)kOutRate);
}

static void stems_open(const std::string& dir) {
    if (dir.empty()) return;
    CreateDirectoryA(dir.c_str(), nullptr);
    g_stem_mix_file = wav_open_one(dir + "/mix.wav");
    g_stem_stream_file = wav_open_one(dir + "/stream.wav");
    g_stem_sfx_file = wav_open_one(dir + "/sfx.wav");
    slog("G10.3b stems opened in %s (mix.wav, stream.wav, sfx.wav)", dir.c_str());
}

static void stems_close() {
    uint64_t f = (uint64_t)g_stem_frames.load();
    wav_close_one(g_stem_mix_file, f, "mix");
    wav_close_one(g_stem_stream_file, f, "stream");
    wav_close_one(g_stem_sfx_file, f, "sfx");
}

static void wav_write_f32(FILE* f, const float* buf, size_t total_samples, bool count_clip) {
    if (!f) return;
    if (g_wav_scratch.size() < total_samples) g_wav_scratch.resize(total_samples);
    long long clips = 0;
    for (size_t i = 0; i < total_samples; ++i) {
        float x = buf[i];
        if (x > 1.0f) x = 1.0f;
        if (x < -1.0f) x = -1.0f;
        int16_t s = (int16_t)lrintf(x * 32767.0f);
        if (count_clip && (s == 32767 || s == -32767 || s == -32768)) clips++;
        g_wav_scratch[i] = s;
    }
    if (clips > 0) g_clipped_samples.fetch_add(clips, std::memory_order_relaxed);
    fwrite(g_wav_scratch.data(), sizeof(int16_t), total_samples, f);
}

static void record_voice_summary(const SlObj* o) {
    if (!o || o->kind != 2) return;
    if (o->min_pitch_pm != 1000 || o->max_pitch_pm != 1000) g_pitch_non1_voices.fetch_add(1, std::memory_order_relaxed);
    if (o->looped) g_loop_voices.fetch_add(1, std::memory_order_relaxed);
    if (!o->is_stream && o->vol_changes >= 2 && o->min_vol_mb != o->max_vol_mb) g_3d_attenuated_voices.fetch_add(1, std::memory_order_relaxed);
    double dur_ms = 0.0;
    if (g_qpc_freq.QuadPart > 0 && o->create_qpc.QuadPart > 0) {
        LARGE_INTEGER end_qpc{};
        QueryPerformanceCounter(&end_qpc);
        dur_ms = (double)(end_qpc.QuadPart - o->create_qpc.QuadPart) * 1000.0 / (double)g_qpc_freq.QuadPart;
    }
    std::lock_guard<std::mutex> lk(g_stat_mx);
    bool interesting = (o->is_stream || o->looped || o->min_pitch_pm != 1000 || o->max_pitch_pm != 1000 || o->vol_changes >= 3);
    if (g_detail_log_count < 16 || (interesting && g_detail_log_count < 40)) {
        g_detail_log_count++;
        slog("G10.3b voice #%lld [%s] %uHz %uch %ubit | vol=[%d..%d]mB (%d chg) | pitch=[%d..%d]pm (%d chg) | enq=%d cb=%d maxQ=%u loop=%d | life=%.0fms",
             o->voice_id, o->is_stream ? "STREAM" : "SFX", o->sample_rate, o->channels, o->bits,
             (int)o->min_vol_mb, (int)o->max_vol_mb, o->vol_changes,
             (int)o->min_pitch_pm, (int)o->max_pitch_pm, o->pitch_changes,
             o->enqueue_count, o->cb_count, o->max_queue_depth, (int)o->looped, dur_ms);
    }
}
#endif

static inline float read_sample(const uint8_t* ptr, uint32_t frame, uint32_t ch, uint32_t channels, uint32_t bits) {
    uint32_t idx = frame * channels + (channels == 1 ? 0 : ch);
    if (bits == 8) {
        return ((float)ptr[idx] - 128.0f) * (1.0f / 128.0f);
    }
    int16_t s;
    memcpy(&s, ptr + idx * 2, 2);
    return (float)s * (1.0f / 32768.0f);
}

static void cb_thread_main() {
    g_cb_tid = GetCurrentThreadId();
    slog("G10.3a FM_AudioCb thread started (tid=%lu)", (unsigned long)g_cb_tid);
    for (;;) {
        CbItem item{};
        {
            std::unique_lock<std::mutex> lk(g_cb_mx);
            g_cb_cv.wait(lk, [] { return g_cb_stop || !g_cb_q.empty(); });
            if (g_cb_stop && g_cb_q.empty()) break;
            item = g_cb_q.front();
            g_cb_q.pop_front();
            if (!item.owner || item.owner->destroying || !item.cb) continue;
            g_cb_in_flight = item.owner;
        }
        g_bq_callbacks.fetch_add(1, std::memory_order_relaxed);
        item.cb(item.caller, item.ctx);
        SlObj* to_del = nullptr;
        {
            std::lock_guard<std::mutex> lk(g_cb_mx);
            if (g_cb_in_flight && g_cb_in_flight->deferred_delete) {
                to_del = g_cb_in_flight;
            }
            g_cb_in_flight = nullptr;
        }
        g_cb_done_cv.notify_all();
        if (to_del) {
            delete to_del;
            g_players_destroyed.fetch_add(1, std::memory_order_relaxed);
        }
    }
    slog("G10.3a FM_AudioCb thread exiting");
}

static void audio_data_callback(ma_device* pDevice, void* pOutput, const void* pInput, ma_uint32 frameCount) {
    (void)pDevice;
    (void)pInput;
    float* out = (float*)pOutput;
    memset(out, 0, (size_t)frameCount * kOutChannels * sizeof(float));

    // Underrun watchdog: flag if callback interval exceeds 4x nominal period
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (g_has_cb_qpc && g_qpc_freq.QuadPart > 0) {
        double dt_ms = (double)(now.QuadPart - g_last_cb_qpc.QuadPart) * 1000.0 / (double)g_qpc_freq.QuadPart;
        double nominal_ms = (double)frameCount * 1000.0 / (double)kOutRate;
        if (dt_ms > nominal_ms * 4.0 && dt_ms > 80.0) {
            g_underruns.fetch_add(1, std::memory_order_relaxed);
        }
    }
    g_last_cb_qpc = now;
    g_has_cb_qpc = true;

    std::vector<CbItem> finished;
    long long active_now = 0;
#ifdef G103B
    const size_t total_samples = (size_t)frameCount * kOutChannels;
    const bool write_stems = (g_stem_mix_file || g_stem_stream_file || g_stem_sfx_file);
    if (write_stems) {
        if (g_stream_buf.size() < total_samples) g_stream_buf.resize(total_samples);
        if (g_sfx_buf.size() < total_samples) g_sfx_buf.resize(total_samples);
        memset(g_stream_buf.data(), 0, total_samples * sizeof(float));
        memset(g_sfx_buf.data(), 0, total_samples * sizeof(float));
    }
    std::vector<double> new_latencies;
#endif

    {
        std::lock_guard<std::mutex> lk(g_mix_mx);
#ifdef G103B
        // 64-voice limit policy: if > kMaxActiveVoices playing, evict lowest-gain (oldest tie) SFX voice cleanly
        size_t playing_cnt = 0;
        for (SlObj* v : g_voices) {
            if (v && !v->destroying && v->play_state == 3 && !v->queue.empty()) playing_cnt++;
        }
        while (playing_cnt > kMaxActiveVoices) {
            SlObj* victim = nullptr;
            for (SlObj* v : g_voices) {
                if (!v || v->destroying || v->play_state != 3 || v->queue.empty()) continue;
                if (!victim) { victim = v; continue; }
                // Prefer evicting SFX over streams, then lower gain, then older voice_id
                if (victim->is_stream && !v->is_stream) { victim = v; continue; }
                if (!victim->is_stream && v->is_stream) continue;
                if (v->gain < victim->gain - 0.001f || (fabsf(v->gain - victim->gain) <= 0.001f && v->voice_id < victim->voice_id)) {
                    victim = v;
                }
            }
            if (!victim) break;
            while (!victim->queue.empty()) {
                victim->queue.pop_front();
                victim->played_index++;
                if (victim->cb) finished.push_back({victim, &victim->bq, victim->cb, victim->cb_ctx});
            }
            victim->frac_pos = 0.0;
            g_voices_evicted.fetch_add(1, std::memory_order_relaxed);
            playing_cnt--;
        }
#endif
        for (SlObj* v : g_voices) {
            if (!v || v->destroying || v->play_state != 3 || v->queue.empty()) continue;
            active_now++;
#ifdef G103B
#ifdef G111
            const float target_gain = v->dedup_muted ? 0.0f : v->gain;
#else
            const float target_gain = v->gain;
#endif
            float cg = v->cur_gain;
            const float max_delta = 1.0f / kGainRampSamples;
            float* stem_dst = write_stems ? (v->is_stream ? g_stream_buf.data() : g_sfx_buf.data()) : nullptr;
#else
            const float gain = v->gain;
#endif
            const double pitch = (double)(v->pitch_pm < 250 ? 250 : (v->pitch_pm > 4000 ? 4000 : v->pitch_pm)) / 1000.0;
            const double step = ((double)v->sample_rate / (double)kOutRate) * pitch;

            for (ma_uint32 i = 0; i < frameCount; ++i) {
                while (!v->queue.empty() && v->frac_pos >= (double)v->queue.front().frames) {
                    v->frac_pos -= (double)v->queue.front().frames;
                    v->queue.pop_front();
                    v->played_index++;
#ifdef G103B
                    v->cb_count++;
#endif
                    if (v->cb) {
                        finished.push_back({v, &v->bq, v->cb, v->cb_ctx});
                    }
                }
                if (v->queue.empty()) {
                    v->frac_pos = 0.0;
                    break;
                }
#ifdef G103B
                if (cg < target_gain) { cg += max_delta; if (cg > target_gain) cg = target_gain; }
                else if (cg > target_gain) { cg -= max_delta; if (cg < target_gain) cg = target_gain; }
                const float gain = cg;
#endif
                if (gain > 0.0f) {
                    const BufChunk& c = v->queue.front();
                    uint32_t f0 = (uint32_t)v->frac_pos;
                    if (f0 >= c.frames) f0 = c.frames - 1;
                    uint32_t f1 = (f0 + 1 < c.frames) ? (f0 + 1) : f0;
                    float t = (float)(v->frac_pos - (double)f0);
                    float sL0 = read_sample(c.ptr, f0, 0, v->channels, v->bits);
                    float sL1 = read_sample(c.ptr, f1, 0, v->channels, v->bits);
                    float sL = (sL0 + (sL1 - sL0) * t) * gain;
                    float sR = sL;
                    if (v->channels >= 2) {
                        float sR0 = read_sample(c.ptr, f0, 1, v->channels, v->bits);
                        float sR1 = read_sample(c.ptr, f1, 1, v->channels, v->bits);
                        sR = (sR0 + (sR1 - sR0) * t) * gain;
                    }
                    out[i * 2 + 0] += sL;
                    out[i * 2 + 1] += sR;
#ifdef G103B
                    if (stem_dst) {
                        stem_dst[i * 2 + 0] += sL;
                        stem_dst[i * 2 + 1] += sR;
                    }
                    if (!v->first_audible_recorded && !v->is_stream && (fabsf(sL) > 1e-4f || fabsf(sR) > 1e-4f)) {
                        v->first_audible_recorded = true;
                        LARGE_INTEGER ref = v->has_play_qpc ? v->play_qpc : v->create_qpc;
                        if (g_qpc_freq.QuadPart > 0 && ref.QuadPart > 0) {
                            double lat = (double)(now.QuadPart - ref.QuadPart) * 1000.0 / (double)g_qpc_freq.QuadPart
                                       + ((double)i * 1000.0 / (double)kOutRate);
                            if (lat >= 0.0 && lat < 5000.0) new_latencies.push_back(lat);
                        }
                    }
#endif
                }
                v->frac_pos += step;
            }
#ifdef G103B
            v->cur_gain = cg;
#endif
            // Check exact boundary at end of period
            while (!v->queue.empty() && v->frac_pos >= (double)v->queue.front().frames) {
                v->frac_pos -= (double)v->queue.front().frames;
                v->queue.pop_front();
                v->played_index++;
#ifdef G103B
                v->cb_count++;
#endif
                if (v->cb) {
                    finished.push_back({v, &v->bq, v->cb, v->cb_ctx});
                }
            }
        }
    }

#ifdef G103B
    if (!new_latencies.empty()) {
        std::lock_guard<std::mutex> lk(g_stat_mx);
        for (double l : new_latencies) g_latencies_ms.push_back(l);
    }
#endif

    long long prev_peak = g_peak_active_voices.load(std::memory_order_relaxed);
    while (active_now > prev_peak && !g_peak_active_voices.compare_exchange_weak(prev_peak, active_now)) {}

    if (!finished.empty()) {
        {
            std::lock_guard<std::mutex> lk(g_cb_mx);
            for (const auto& it : finished) g_cb_q.push_back(it);
        }
        g_cb_cv.notify_one();
    }

    // Master gain + soft limiter (tanhf) to prevent clipping in heavy battles
#ifndef G103B
    const size_t total_samples = (size_t)frameCount * kOutChannels;
#endif
    long long lim_hits = 0;
    for (size_t i = 0; i < total_samples; ++i) {
        float pre = out[i] * kMasterGain;
        if (fabsf(pre) > 0.90f) lim_hits++;
        out[i] = tanhf(pre);
    }
#ifdef G103B
    if (lim_hits > 0) g_limiter_hits.fetch_add(lim_hits, std::memory_order_relaxed);
    if (write_stems) {
        for (size_t i = 0; i < total_samples; ++i) {
            g_stream_buf[i] = tanhf(g_stream_buf[i] * kMasterGain);
            g_sfx_buf[i] = tanhf(g_sfx_buf[i] * kMasterGain);
        }
        wav_write_f32(g_stem_mix_file, out, total_samples, true);
        wav_write_f32(g_stem_stream_file, g_stream_buf.data(), total_samples, false);
        wav_write_f32(g_stem_sfx_file, g_sfx_buf.data(), total_samples, false);
        g_stem_frames.fetch_add(frameCount, std::memory_order_relaxed);
    }
#endif

    if (g_wav_file) {
        if (g_wav_scratch.size() < total_samples) g_wav_scratch.resize(total_samples);
        for (size_t i = 0; i < total_samples; ++i) {
            float x = out[i];
            if (x > 1.0f) x = 1.0f;
            if (x < -1.0f) x = -1.0f;
            g_wav_scratch[i] = (int16_t)lrintf(x * 32767.0f);
        }
        fwrite(g_wav_scratch.data(), sizeof(int16_t), total_samples, g_wav_file);
        g_wav_frames.fetch_add(frameCount, std::memory_order_relaxed);
    }
}

static bool init_backend() {
    if (g_active.load()) return true;
    if (!read_audio_enabled_ini()) {
        g_silent_fallback.store(true);
        slog("G10.3a audio disabled via startup.ini ([audio] enabled=0) -> silent stub mode");
        return false;
    }

    QueryPerformanceFrequency(&g_qpc_freq);
    QueryPerformanceCounter(&g_start_qpc);

    if (!g_wav_path.empty()) wav_open(g_wav_path);
#ifdef G103B
    if (!g_stems_dir.empty()) stems_open(g_stems_dir);
#endif

    g_cb_stop = false;
    g_cb_thread = std::thread(cb_thread_main);

    ma_backend backends[2];
    ma_uint32 backend_count = 0;
    if (g_force_null) {
        backends[backend_count++] = ma_backend_null;
    } else {
        backends[backend_count++] = ma_backend_wasapi;
        backends[backend_count++] = ma_backend_null;
    }

    ma_context_config ctx_cfg = ma_context_config_init();
    ma_result r = ma_context_init(backends, backend_count, &ctx_cfg, &g_ma_ctx);
    if (r != MA_SUCCESS) {
        slog("G10.3a miniaudio context init FAILED (%d) -> silent stub fallback", (int)r);
        g_silent_fallback.store(true);
        return false;
    }
    g_ma_ctx_init = true;

    ma_device_config dev_cfg = ma_device_config_init(ma_device_type_playback);
    dev_cfg.playback.format = ma_format_f32;
    dev_cfg.playback.channels = kOutChannels;
    dev_cfg.sampleRate = kOutRate;
    dev_cfg.periodSizeInMilliseconds = kPeriodMs;
    dev_cfg.dataCallback = audio_data_callback;

    r = ma_device_init(&g_ma_ctx, &dev_cfg, &g_ma_dev);
    if (r != MA_SUCCESS) {
        slog("G10.3a miniaudio device init FAILED (%d) -> silent stub fallback", (int)r);
        g_silent_fallback.store(true);
        return false;
    }
    g_ma_dev_init = true;

    r = ma_device_start(&g_ma_dev);
    if (r != MA_SUCCESS) {
        slog("G10.3a miniaudio device start FAILED (%d) -> silent stub fallback", (int)r);
        g_silent_fallback.store(true);
        return false;
    }

    g_active.store(true);
    const char* bname = (g_ma_ctx.backend == ma_backend_wasapi) ? "WASAPI" :
                        (g_ma_ctx.backend == ma_backend_null) ? "NULL" : "OTHER";
    slog("G10.3a audio backend started: %s (48000 Hz, f32 stereo, %u ms period, miniaudio %s)",
         bname, kPeriodMs, MA_VERSION_STRING);
    return true;
}

// ------------------------- OpenSL ES vtable implementations -------------------------
static SlObj* sl_of(void* self) { return ((SlItf*)self)->owner; }

static SYSV SLres sl_ok() { return 0; }
static SYSV SLres sl_unsupported() { return 0x0C; }

static SYSV SLres sl_obj_realize(void*, uint32_t) { return 0; }
static SYSV SLres sl_obj_getstate(void*, uint32_t* s) { if (s) *s = 2; return 0; }   // SL_OBJECT_STATE_REALIZED

static SYSV SLres sl_obj_getitf(void* self, const void* iid, void** out) {
    SlObj* o = sl_of(self);
    SlItf* r = nullptr;
    if (o->kind == 0 && iid == g_iid_engine) r = &o->eng;
    else if (o->kind == 2 && iid == g_iid_play) r = &o->play;
    else if (o->kind == 2 && iid == g_iid_abq) r = &o->bq;
    else if (o->kind == 2 && iid == g_iid_volume) r = &o->vol;
    else if (o->kind == 2 && iid == g_iid_pitch) r = &o->pitch;
    if (out) *out = r ? (void*)r : nullptr;
    if (!r) {
        if (!(o->kind == 1 && iid == g_iid_volume)) {
            slog("G10.3a OpenSL GetInterface(kind %d, iid %p) -> unsupported", o->kind, iid);
        }
        return 0x0C;
    }
    return 0;
}

static SYSV void sl_obj_destroy(void* self) {
    if (!self) return;
    SlObj* o = sl_of(self);
    if (!o) return;
    if (o->kind == 2) {
        {
            std::lock_guard<std::mutex> lk(g_mix_mx);
            o->destroying = true;
            o->queue.clear();
            auto it = std::find(g_voices.begin(), g_voices.end(), o);
            if (it != g_voices.end()) g_voices.erase(it);
        }
        // Cancel any pending callbacks for this player before deleting it
        bool defer = false;
        {
            std::unique_lock<std::mutex> lk(g_cb_mx);
            for (auto it = g_cb_q.begin(); it != g_cb_q.end(); ) {
                if (it->owner == o) it = g_cb_q.erase(it);
                else ++it;
            }
            if (g_cb_in_flight == o) {
                if (GetCurrentThreadId() == g_cb_tid) {
                    o->deferred_delete = true;
                    defer = true;
                } else {
                    g_cb_done_cv.wait(lk, [o] { return g_cb_in_flight != o; });
                }
            }
        }
        if (!defer) {
#ifdef G103B
            record_voice_summary(o);
#endif
            delete o;
            g_players_destroyed.fetch_add(1, std::memory_order_relaxed);
        }
        return;
    }
    delete o;
}

static void* g_sl_obj_vt[10] = {
    (void*)sl_obj_realize, (void*)sl_obj_realize, (void*)sl_obj_getstate, (void*)sl_obj_getitf,
    (void*)sl_ok, (void*)sl_ok, (void*)sl_obj_destroy, (void*)sl_ok, (void*)sl_ok, (void*)sl_ok
};

static SlObj* sl_new(int kind);

static SYSV SLres sl_eng_player(void*, void** out, const void* pAudioSrc, const void*, uint32_t, const void*, const void*) {
    SlObj* o = sl_new(2);
    if (pAudioSrc) {
        const SLDataSource* src = (const SLDataSource*)pAudioSrc;
#ifdef G103B
        if (src->pLocator) {
            const SLDataLocator_ABQ* loc = (const SLDataLocator_ABQ*)src->pLocator;
            o->is_stream = (loc->numBuffers >= 2);
        }
#endif
        if (src->pFormat) {
            const SLDataFormat_PCM* pcm = (const SLDataFormat_PCM*)src->pFormat;
            if (pcm->formatType == 2) {
                o->channels = (pcm->numChannels >= 2) ? 2 : 1;
                uint32_t hz = pcm->samplesPerSec / 1000u;
                if (hz < 8000u) hz = 44100u;
                if (hz > 192000u) hz = 192000u;
                o->sample_rate = hz;
                o->bits = (pcm->bitsPerSample == 8) ? 8 : 16;
            }
        }
    }
    long long n = g_players_created.fetch_add(1, std::memory_order_relaxed) + 1;
#ifdef G103B
    o->voice_id = n;
    QueryPerformanceCounter(&o->create_qpc);
    {
        uint64_t fkey = ((uint64_t)o->sample_rate << 16) | ((uint64_t)o->channels << 8) | (uint64_t)o->bits;
        std::lock_guard<std::mutex> lk(g_stat_mx);
        g_fmt_counts[fkey]++;
    }
#endif
    if (!g_silent_fallback.load()) {
        std::lock_guard<std::mutex> lk(g_mix_mx);
        g_voices.push_back(o);
    }
    if (n <= 4 || n % 50 == 0) {
        slog("G10.3a AudioPlayer #%lld created (%u Hz, %u ch, %u-bit)", n, o->sample_rate, o->channels, o->bits);
    }
    if (out) *out = &o->obj;
    return 0;
}

static SYSV SLres sl_eng_mix(void*, void** out, uint32_t, const void*, const void*) {
    SlObj* o = sl_new(1);
    if (out) *out = &o->obj;
    return 0;
}

static void* g_sl_eng_vt[15] = {
    (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_eng_player, (void*)sl_unsupported, (void*)sl_unsupported,
    (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_eng_mix, (void*)sl_unsupported, (void*)sl_unsupported,
    (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported
};

static SYSV SLres sl_play_set(void* s, uint32_t st) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->play_state = st;
#ifdef G103B
    if (st == 3 && !o->has_play_qpc) {
        QueryPerformanceCounter(&o->play_qpc);
        o->has_play_qpc = true;
#ifdef G111
        o->cur_gain = o->dedup_muted ? 0.0f : o->gain;
#else
        o->cur_gain = o->gain;   // start at initial gain without artificial fade-in latency
#endif
    }
#endif
    if (st == 1) {   // STOPPED
        o->frac_pos = 0.0;
    }
    return 0;
}
static SYSV SLres sl_play_get(void* s, uint32_t* st) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    if (st) *st = o->play_state;
    return 0;
}
static SYSV SLres sl_get_u32_zero(void*, uint32_t* v) { if (v) *v = 0; return 0; }

static void* g_sl_play_vt[12] = {
    (void*)sl_play_set, (void*)sl_play_get, (void*)sl_get_u32_zero, (void*)sl_get_u32_zero,
    (void*)sl_ok, (void*)sl_ok, (void*)sl_get_u32_zero, (void*)sl_ok,
    (void*)sl_ok, (void*)sl_get_u32_zero, (void*)sl_ok, (void*)sl_get_u32_zero
};

static SYSV SLres sl_bq_enqueue(void* s, const void* buf, uint32_t size) {
    g_bq_enqueued.fetch_add(1, std::memory_order_relaxed);
    if (g_silent_fallback.load() || !buf || size == 0) return 0;
    SlObj* o = sl_of(s);
    uint32_t bpf = o->channels * (o->bits / 8u);
    if (bpf == 0) bpf = 2;
    uint32_t frames = size / bpf;
    if (frames == 0) return 0;
    std::lock_guard<std::mutex> lk(g_mix_mx);
    if (!o->destroying) {
        o->queue.push_back({(const uint8_t*)buf, size, frames});
#ifdef G103B
        o->enqueue_count++;
        if (o->queue.size() > o->max_queue_depth) o->max_queue_depth = (uint32_t)o->queue.size();
        if (!o->is_stream && (o->enqueue_count >= 2 && GetCurrentThreadId() == g_cb_tid)) o->looped = true;
#ifdef G111
        // G11.1 polish: deduplicate identical non-stream SFX stacked within 75 ms (e.g. multiple Hub reward chimes).
        // Keep the voice running silently so SoundOpenSL's callback & lifecycle stay 100% intact.
        if (!o->is_stream && !o->looped && o->enqueue_count == 1) {
            struct DedupEntry { const void* buf; uint32_t sz; ULONGLONG ms; };
            static DedupEntry s_dedup[32] = {};
            static int s_dedup_next = 0;
            static long long s_dedup_count = 0;
            const ULONGLONG now_ms = GetTickCount64();
            bool dup = false;
            for (auto& e : s_dedup) {
                if (e.buf == buf && e.sz == size && now_ms >= e.ms && (now_ms - e.ms) < 75) {
                    dup = true;
                    break;
                }
            }
            if (dup) {
                o->dedup_muted = true;
                o->cur_gain = 0.0f;
                long long n = ++s_dedup_count;
                if (n <= 10 || n % 50 == 0) {
                    slog("G11.1 audio dedup: muted stacked identical SFX #%lld (buf=%p sz=%u, <75ms)", n, buf, size);
                }
            } else {
                s_dedup[s_dedup_next] = {buf, size, now_ms};
                s_dedup_next = (s_dedup_next + 1) & 31;
            }
        }
#endif
#endif
    }
    return 0;
}

static SYSV SLres sl_bq_clear(void* s) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->queue.clear();
    o->frac_pos = 0.0;
    return 0;
}

static SYSV SLres sl_bq_state(void* s, SLAndroidSimpleBufferQueueState* st) {
    if (!st) return 0;
    if (g_silent_fallback.load()) { st->count = 0; st->index = 0; return 0; }
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    st->count = (uint32_t)o->queue.size();
    st->index = o->played_index;
    return 0;
}

static SYSV SLres sl_bq_regcb(void* s, PFN_BqCb cb, void* ctx) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->cb = cb;
    o->cb_ctx = ctx;
    return 0;
}

static void* g_sl_bq_vt[4] = {
    (void*)sl_bq_enqueue, (void*)sl_bq_clear, (void*)sl_bq_state, (void*)sl_bq_regcb
};

static SYSV SLres sl_vol_set(void* s, int16_t v) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->vol_mb = v;
    o->gain = mb_to_gain(o->vol_mb, o->mute);
#ifdef G103B
    if (o->vol_changes == 0) {
        o->min_vol_mb = v; o->max_vol_mb = v;
        if (!o->has_play_qpc) o->cur_gain = o->gain;
    } else {
        if (v < o->min_vol_mb) o->min_vol_mb = v;
        if (v > o->max_vol_mb) o->max_vol_mb = v;
    }
    o->vol_changes++;
#endif
    return 0;
}
static SYSV SLres sl_vol_get(void* s, int16_t* v) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    if (v) *v = o->vol_mb;
    return 0;
}
static SYSV SLres sl_vol_max(void*, int16_t* v) { if (v) *v = 0; return 0; }
static SYSV SLres sl_vol_setmute(void* s, uint32_t m) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->mute = m;
    o->gain = mb_to_gain(o->vol_mb, o->mute);
    return 0;
}
static SYSV SLres sl_vol_getmute(void* s, uint32_t* m) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    if (m) *m = o->mute;
    return 0;
}
static SYSV SLres sl_vol_getpos(void*, int16_t* v) { if (v) *v = 0; return 0; }

static void* g_sl_vol_vt[9] = {
    (void*)sl_vol_set, (void*)sl_vol_get, (void*)sl_vol_max, (void*)sl_vol_setmute, (void*)sl_vol_getmute,
    (void*)sl_ok, (void*)sl_vol_getmute, (void*)sl_ok, (void*)sl_vol_getpos
};

static SYSV SLres sl_pitch_set(void* s, int16_t p) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    o->pitch_pm = p;
#ifdef G103B
    if (o->pitch_changes == 0) { o->min_pitch_pm = p; o->max_pitch_pm = p; }
    else { if (p < o->min_pitch_pm) o->min_pitch_pm = p; if (p > o->max_pitch_pm) o->max_pitch_pm = p; }
    o->pitch_changes++;
#endif
    return 0;
}
static SYSV SLres sl_pitch_get(void* s, int16_t* p) {
    SlObj* o = sl_of(s);
    std::lock_guard<std::mutex> lk(g_mix_mx);
    if (p) *p = o->pitch_pm;
    return 0;
}
static SYSV SLres sl_pitch_caps(void*, int16_t* mn, int16_t* mx) {
    if (mn) *mn = 500;
    if (mx) *mx = 2000;
    return 0;
}

static void* g_sl_pitch_vt[3] = {
    (void*)sl_pitch_set, (void*)sl_pitch_get, (void*)sl_pitch_caps
};

static SlObj* sl_new(int kind) {
    SlObj* o = new SlObj;
    o->kind = kind;
    o->obj   = {g_sl_obj_vt, o};
    o->eng   = {g_sl_eng_vt, o};
    o->play  = {g_sl_play_vt, o};
    o->bq    = {g_sl_bq_vt, o};
    o->vol   = {g_sl_vol_vt, o};
    o->pitch = {g_sl_pitch_vt, o};
    return o;
}

static SYSV uint32_t g103a_slCreateEngine(void** eng, uint32_t, const void*, uint32_t, const void*, const void*) {
    init_backend();
    SlObj* o = sl_new(0);
    if (eng) *eng = &o->obj;
    return 0;
}

}   // namespace

void g103a_set_wav_path(const std::string& path) { g_wav_path = path; }
void g103a_set_force_null(bool on) { g_force_null = on; }
#ifdef G103B
void g103b_set_stems_dir(const std::string& dir) { g_stems_dir = dir; }
#endif

void g103a_register_opensl(std::unordered_map<std::string, void*>& m) {
    m["slCreateEngine"] = (void*)g103a_slCreateEngine;
    m["SL_IID_ENGINE"] = (void*)&g_iid_engine;
    m["SL_IID_PLAY"] = (void*)&g_iid_play;
    m["SL_IID_VOLUME"] = (void*)&g_iid_volume;
    m["SL_IID_PITCH"] = (void*)&g_iid_pitch;
    m["SL_IID_ANDROIDSIMPLEBUFFERQUEUE"] = (void*)&g_iid_abq;
}

void g103a_shutdown() {
    if (g_shutdown_done.exchange(true)) return;
    if (g_ma_dev_init) {
        ma_device_stop(&g_ma_dev);
        ma_device_uninit(&g_ma_dev);
        g_ma_dev_init = false;
    }
    if (g_ma_ctx_init) {
        ma_context_uninit(&g_ma_ctx);
        g_ma_ctx_init = false;
    }
    if (g_cb_thread.joinable()) {
        {
            std::lock_guard<std::mutex> lk(g_cb_mx);
            g_cb_stop = true;
            g_cb_q.clear();
        }
        g_cb_cv.notify_all();
        g_cb_thread.join();
    }
    wav_close();
#ifdef G103B
    stems_close();
    {
        std::lock_guard<std::mutex> lk(g_mix_mx);
        for (SlObj* v : g_voices) record_voice_summary(v);
    }
    {
        std::lock_guard<std::mutex> lk(g_stat_mx);
        std::string fmts;
        for (const auto& kv : g_fmt_counts) {
            uint32_t sr = (uint32_t)(kv.first >> 16);
            uint32_t ch = (uint32_t)((kv.first >> 8) & 0xFF);
            uint32_t bits = (uint32_t)(kv.first & 0xFF);
            char b[64];
            snprintf(b, sizeof b, "%uHz/%uch/%ubit=%lld ", sr, ch, bits, kv.second);
            fmts += b;
        }
        slog("G10.3b formats seen: %s", fmts.empty() ? "(none)" : fmts.c_str());
        double avg_l = 0.0, p95_l = 0.0, max_l = 0.0;
        if (!g_latencies_ms.empty()) {
            std::sort(g_latencies_ms.begin(), g_latencies_ms.end());
            double sum = 0.0;
            for (double x : g_latencies_ms) sum += x;
            avg_l = sum / (double)g_latencies_ms.size();
            size_t i95 = (size_t)((double)(g_latencies_ms.size() - 1) * 0.95);
            p95_l = g_latencies_ms[i95];
            max_l = g_latencies_ms.back();
        }
        slog("G10.3b battle metrics: sfx_lat_n=%zu avg=%.2fms p95=%.2fms max=%.2fms | evicted=%lld limiter_hits=%lld clipped=%lld | pitch_non1=%lld loops=%lld atten_3d=%lld",
             g_latencies_ms.size(), avg_l, p95_l, max_l,
             g_voices_evicted.load(), g_limiter_hits.load(), g_clipped_samples.load(),
             g_pitch_non1_voices.load(), g_loop_voices.load(), g_3d_attenuated_voices.load());
    }
#endif

    double wall_s = 0.0;
    if (g_qpc_freq.QuadPart > 0 && g_start_qpc.QuadPart > 0) {
        LARGE_INTEGER end_qpc{};
        QueryPerformanceCounter(&end_qpc);
        wall_s = (double)(end_qpc.QuadPart - g_start_qpc.QuadPart) / (double)g_qpc_freq.QuadPart;
    }
    double wav_s = (double)g_wav_frames.load() / (double)kOutRate;
    slog("G10.3a audio stats: players_created=%lld players_destroyed=%lld bq_enqueued=%lld bq_callbacks=%lld underruns=%lld peak_active_voices=%lld wav_s=%.2f wall_s=%.2f mode=%s",
         g_players_created.load(), g_players_destroyed.load(), g_bq_enqueued.load(),
         g_bq_callbacks.load(), g_underruns.load(), g_peak_active_voices.load(),
         wav_s, wall_s, g_silent_fallback.load() ? "silent" : (g_force_null ? "null" : "wasapi"));
}

#endif
