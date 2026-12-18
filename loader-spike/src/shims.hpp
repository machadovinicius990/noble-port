// G2 minimal loader spike: shared declarations.
// All functions the Android library calls use the System V x86-64 calling
// convention, so every shim is declared with SYSV.
#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <atomic>

#define SYSV __attribute__((sysv_abi))

// System V x86-64 va_list element (va_list is an array of one of these).
struct sysv_va {
    uint32_t gp_offset;
    uint32_t fp_offset;
    uint8_t* overflow_arg_area;
    uint8_t* reg_save_area;
};

inline uint64_t va_gp(sysv_va* v) {
    if (v->gp_offset < 48) {
        uint64_t r = *reinterpret_cast<uint64_t*>(v->reg_save_area + v->gp_offset);
        v->gp_offset += 8;
        return r;
    }
    uint64_t r = *reinterpret_cast<uint64_t*>(v->overflow_arg_area);
    v->overflow_arg_area += 8;
    return r;
}

inline double va_fp(sysv_va* v) {
    if (v->fp_offset < 176) {
        double r = *reinterpret_cast<double*>(v->reg_save_area + v->fp_offset);
        v->fp_offset += 16;
        return r;
    }
    double r = *reinterpret_cast<double*>(v->overflow_arg_area);
    v->overflow_arg_area += 8;
    return r;
}

// Logging (our own code, Microsoft ABI).
void slog(const char* fmt, ...);
void slog_open(const char* path);

// First call of each shim is logged once: evidence of what the library used.
#define TR() do { static std::atomic<int> c_{0}; if (c_.fetch_add(1) == 0) slog("first-call %s", __func__); } while (0)

// sysv printf formatter (shims.cpp).
std::string sysv_format(const char* fmt, sysv_va* va);

// Registry of shims by imported symbol name.
void register_shims(std::unordered_map<std::string, void*>& m);

// Image info shared with the shims (dl_iterate_phdr, crash reports).
struct ImageInfo {
    uint8_t* base = nullptr;
    size_t size = 0;
    const void* phdr = nullptr;
    uint16_t phnum = 0;
};
extern ImageInfo g_image;

// JNI / Android pieces created by the shims and used by the runner.
void* jni_make_vm();          // JavaVM*
void* jni_env();              // JNIEnv*
void* jni_activity_object();  // jobject for the activity
const char* run_dir();        // data dir used for Java-provided paths
