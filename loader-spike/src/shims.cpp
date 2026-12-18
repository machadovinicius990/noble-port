// G2 minimal loader spike: System V shims for the imports of the Android
// x86-64 liborigingame.so. Only what initialization needs is implemented;
// every other import is resolved by the loader to a logging stub.
//
// No graphics, audio, input, network, save/load or gameplay is implemented
// here: EGL/GLES/OpenSL calls fall into logging stubs or report "unsupported".

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <direct.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cctype>
#include <cwctype>
#include <ctime>
#include <cstdarg>
#include <mutex>
#include <vector>
#include <string>
#include <algorithm>
#include <atomic>
#include <unordered_map>
#include "shims.hpp"

ImageInfo g_image;
std::string g_run_dir;
const char* run_dir() { return g_run_dir.c_str(); }

// ---------------------------------------------------------------- logging
static FILE* g_log = nullptr;
static CRITICAL_SECTION g_log_cs;
static LARGE_INTEGER g_t0, g_freq;

void slog_open(const char* path) {
    InitializeCriticalSection(&g_log_cs);
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_t0);
    g_log = fopen(path, "wb");
}

void slog(const char* fmt, ...) {
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    double s = double(t.QuadPart - g_t0.QuadPart) / double(g_freq.QuadPart);
    EnterCriticalSection(&g_log_cs);
    fprintf(stderr, "[%9.4f t%05lu] %s\n", s, GetCurrentThreadId(), buf);
    if (g_log) { fprintf(g_log, "[%9.4f t%05lu] %s\n", s, GetCurrentThreadId(), buf); fflush(g_log); }
    LeaveCriticalSection(&g_log_cs);
}

// ------------------------------------------------------- runtime thunks
// mov edi, idx ; movabs rax, handler ; jmp rax
static uint8_t* g_pool = nullptr;
static size_t g_pool_used = 0;
static std::mutex g_pool_mx;
void* make_thunk(uint32_t idx, void* handler) {
    std::lock_guard<std::mutex> lk(g_pool_mx);
    if (!g_pool) g_pool = (uint8_t*)VirtualAlloc(nullptr, 1 << 20, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    uint8_t* p = g_pool + g_pool_used;
    g_pool_used += 32;
    p[0] = 0xBF; memcpy(p + 1, &idx, 4);
    p[5] = 0x48; p[6] = 0xB8; memcpy(p + 7, &handler, 8);
    p[15] = 0xFF; p[16] = 0xE0;
    return p;
}

// ---------------------------------------------------------------- errno
static thread_local int t_errno = 0;
static void set_errno_from_crt() { t_errno = errno; }
extern "C" SYSV int* sh___errno() { return &t_errno; }

// ----------------------------------------------------------------- memory
#ifdef G111C_DIAG
extern void g111c_on_alloc(void* p, size_t sz, void* ret0, void* fp);
extern void g111c_on_free(void* p);
extern void g111c_on_realloc(void* old_p, void* new_p, size_t new_sz, void* ret0, void* fp);
#endif
extern "C" SYSV void* sh_malloc(size_t n) {
    void* p = _aligned_malloc(n ? n : 1, 16);
#ifdef G111C_DIAG
    g111c_on_alloc(p, n ? n : 1, __builtin_return_address(0), __builtin_frame_address(0));
#endif
    return p;
}
extern "C" SYSV void sh_free(void* p) {
    if (p) {
#ifdef G111C_DIAG
        g111c_on_free(p);
#endif
        _aligned_free(p);
    }
}
extern "C" SYSV void* sh_calloc(size_t a, size_t b) {
    size_t n = a * b; void* p = _aligned_malloc(n ? n : 1, 16);
    if (p) memset(p, 0, n);
#ifdef G111C_DIAG
    g111c_on_alloc(p, n ? n : 1, __builtin_return_address(0), __builtin_frame_address(0));
#endif
    return p;
}
extern "C" SYSV void* sh_realloc(void* p, size_t n) {
    if (!p) {
        void* r = _aligned_malloc(n ? n : 1, 16);
#ifdef G111C_DIAG
        g111c_on_alloc(r, n ? n : 1, __builtin_return_address(0), __builtin_frame_address(0));
#endif
        return r;
    }
    if (!n) {
#ifdef G111C_DIAG
        g111c_on_free(p);
#endif
        _aligned_free(p); return nullptr;
    }
    void* r = _aligned_realloc(p, n, 16);
#ifdef G111C_DIAG
    g111c_on_realloc(p, r, n, __builtin_return_address(0), __builtin_frame_address(0));
#endif
    return r;
}
extern "C" SYSV int sh_posix_memalign(void** out, size_t al, size_t n) {
    if (al < 16) al = 16;
    void* p = _aligned_malloc(n ? n : 1, al);
    if (!p) return 12;
#ifdef G111C_DIAG
    g111c_on_alloc(p, n ? n : 1, __builtin_return_address(0), __builtin_frame_address(0));
#endif
    *out = p; return 0;
}
extern "C" SYSV int sh_munmap(void*, size_t) { TR(); return 0; }
static char* my_strdup(const char* s) { size_t n = strlen(s) + 1; char* p = (char*)sh_malloc(n); memcpy(p, s, n); return p; }

// ----------------------------------------------------------------- string
extern "C" SYSV void* sh_memchr(const void* s, int c, size_t n) { return (void*)memchr(s, c, n); }
extern "C" SYSV int sh_memcmp(const void* a, const void* b, size_t n) { return memcmp(a, b, n); }
extern "C" SYSV void* sh_memcpy(void* d, const void* s, size_t n) { return memcpy(d, s, n); }
extern "C" SYSV void* sh_memmove(void* d, const void* s, size_t n) { return memmove(d, s, n); }
extern "C" SYSV void* sh_memset(void* d, int c, size_t n) { return memset(d, c, n); }
extern "C" SYSV char* sh_strcat(char* d, const char* s) { return strcat(d, s); }
extern "C" SYSV char* sh_strchr(const char* s, int c) { return (char*)strchr(s, c); }
extern "C" SYSV int sh_strcmp(const char* a, const char* b) { return strcmp(a, b); }
extern "C" SYSV char* sh_strcpy(char* d, const char* s) { return strcpy(d, s); }
extern "C" SYSV size_t sh_strlen(const char* s) { return strlen(s); }
extern "C" SYSV int sh_strncmp(const char* a, const char* b, size_t n) { return strncmp(a, b, n); }
extern "C" SYSV char* sh_strncpy(char* d, const char* s, size_t n) { return strncpy(d, s, n); }
extern "C" SYSV char* sh_strpbrk(const char* s, const char* a) { return (char*)strpbrk(s, a); }
extern "C" SYSV char* sh_strrchr(const char* s, int c) { return (char*)strrchr(s, c); }
extern "C" SYSV char* sh_strstr(const char* s, const char* a) { return (char*)strstr(s, a); }
extern "C" SYSV char* sh_strtok_r(char* s, const char* d, char** save) { return strtok_s(s, d, save); }
extern "C" SYSV size_t sh_strlcpy(char* d, const char* s, size_t n) {
    size_t l = strlen(s);
    if (n) { size_t k = l < n - 1 ? l : n - 1; memcpy(d, s, k); d[k] = 0; }
    return l;
}
extern "C" SYSV char* sh_strerror(int e) { return strerror(e); }
extern "C" SYSV int sh_strerror_r(int e, char* b, size_t n) { strerror_s(b, n, e); return 0; }
extern "C" SYSV int sh_strcoll_l(const char* a, const char* b, void*) { return strcmp(a, b); }
extern "C" SYSV size_t sh_strxfrm_l(char* d, const char* s, size_t n, void*) { return strxfrm(d, s, n); }
// fortify
extern "C" SYSV void* sh___memcpy_chk(void* d, const void* s, size_t n, size_t) { return memcpy(d, s, n); }
extern "C" SYSV void* sh___memmove_chk(void* d, const void* s, size_t n, size_t) { return memmove(d, s, n); }
extern "C" SYSV char* sh___strcpy_chk(char* d, const char* s, size_t) { return strcpy(d, s); }
extern "C" SYSV char* sh___strncpy_chk(char* d, const char* s, size_t n, size_t) { return strncpy(d, s, n); }
extern "C" SYSV char* sh___strncat_chk(char* d, const char* s, size_t n, size_t) { return strncat(d, s, n); }
extern "C" SYSV size_t sh___strlcpy_chk(char* d, const char* s, size_t n, size_t) { return sh_strlcpy(d, s, n); }
extern "C" SYSV size_t sh___strlen_chk(const char* s, size_t) { return strlen(s); }
extern "C" SYSV char* sh___strchr_chk(const char* s, int c, size_t) { return (char*)strchr(s, c); }
extern "C" SYSV int sh___umask_chk(int) { return 0; }

// ------------------------------------------------------------ ctype/conv
extern "C" SYSV int sh_isalnum(int c) { return isalnum(c & 0xff); }
extern "C" SYSV int sh_isalpha(int c) { return isalpha(c & 0xff); }
extern "C" SYSV int sh_toupper(int c) { return toupper(c); }
extern "C" SYSV int sh_isdigit_l(int c, void*) { return isdigit(c & 0xff); }
extern "C" SYSV int sh_islower_l(int c, void*) { return islower(c & 0xff); }
extern "C" SYSV int sh_isupper_l(int c, void*) { return isupper(c & 0xff); }
extern "C" SYSV int sh_isxdigit_l(int c, void*) { return isxdigit(c & 0xff); }
extern "C" SYSV int sh_tolower_l(int c, void*) { return tolower(c); }
extern "C" SYSV int sh_toupper_l(int c, void*) { return toupper(c); }
static int wsafe(uint32_t c) { return c < 0x10000 ? (int)c : 0; }
extern "C" SYSV int sh_iswalpha_l(uint32_t c, void*) { return c < 0x10000 && iswalpha(wsafe(c)); }
extern "C" SYSV int sh_iswblank_l(uint32_t c, void*) { return c == ' ' || c == '\t'; }
extern "C" SYSV int sh_iswcntrl_l(uint32_t c, void*) { return c < 0x10000 && iswcntrl(wsafe(c)); }
extern "C" SYSV int sh_iswdigit_l(uint32_t c, void*) { return c >= '0' && c <= '9'; }
extern "C" SYSV int sh_iswlower_l(uint32_t c, void*) { return c < 0x10000 && iswlower(wsafe(c)); }
extern "C" SYSV int sh_iswprint_l(uint32_t c, void*) { return c < 0x10000 && iswprint(wsafe(c)); }
extern "C" SYSV int sh_iswpunct_l(uint32_t c, void*) { return c < 0x10000 && iswpunct(wsafe(c)); }
extern "C" SYSV int sh_iswspace_l(uint32_t c, void*) { return c < 0x10000 && iswspace(wsafe(c)); }
extern "C" SYSV int sh_iswupper_l(uint32_t c, void*) { return c < 0x10000 && iswupper(wsafe(c)); }
extern "C" SYSV int sh_iswxdigit_l(uint32_t c, void*) { return c < 128 && isxdigit((int)c); }
extern "C" SYSV uint32_t sh_towlower_l(uint32_t c, void*) { return c < 0x10000 ? towlower(wsafe(c)) : c; }
extern "C" SYSV uint32_t sh_towupper_l(uint32_t c, void*) { return c < 0x10000 ? towupper(wsafe(c)) : c; }
extern "C" SYSV uint32_t sh_towupper(uint32_t c) { return c < 0x10000 ? towupper(wsafe(c)) : c; }
extern "C" SYSV double sh_atof(const char* s) { return atof(s); }
extern "C" SYSV int sh_atoi(const char* s) { return atoi(s); }
extern "C" SYSV double sh_strtod(const char* s, char** e) { return strtod(s, e); }
extern "C" SYSV float sh_strtof(const char* s, char** e) { return strtof(s, e); }
extern "C" SYSV long double sh_strtold(const char* s, char** e) { return __mingw_strtold(s, e); }
extern "C" SYSV long double sh_strtold_l(const char* s, char** e, void*) { return __mingw_strtold(s, e); }
extern "C" SYSV long long sh_strtol(const char* s, char** e, int b) { return strtoll(s, e, b); }
extern "C" SYSV long long sh_strtoll(const char* s, char** e, int b) { return strtoll(s, e, b); }
extern "C" SYSV long long sh_strtoll_l(const char* s, char** e, int b, void*) { return strtoll(s, e, b); }
extern "C" SYSV unsigned long long sh_strtoul(const char* s, char** e, int b) { return strtoull(s, e, b); }
extern "C" SYSV unsigned long long sh_strtoull(const char* s, char** e, int b) { return strtoull(s, e, b); }
extern "C" SYSV unsigned long long sh_strtoull_l(const char* s, char** e, int b, void*) { return strtoull(s, e, b); }

// --------------------------------------------- wide chars (4-byte wchar_t)
typedef uint32_t wchar4;
static std::string narrow4(const wchar4* s, size_t* outLen = nullptr) {
    std::string r; while (*s) { r += (char)(*s < 128 ? *s : '?'); ++s; }
    if (outLen) *outLen = r.size();
    return r;
}
extern "C" SYSV size_t sh_wcslen(const wchar4* s) { size_t n = 0; while (s[n]) ++n; return n; }
extern "C" SYSV wchar4* sh_wmemchr(const wchar4* s, wchar4 c, size_t n) { for (size_t i = 0; i < n; ++i) if (s[i] == c) return (wchar4*)s + i; return nullptr; }
extern "C" SYSV int sh_wmemcmp(const wchar4* a, const wchar4* b, size_t n) { for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1; return 0; }
extern "C" SYSV wchar4* sh_wmemcpy(wchar4* d, const wchar4* s, size_t n) { memcpy(d, s, n * 4); return d; }
extern "C" SYSV wchar4* sh_wmemmove(wchar4* d, const wchar4* s, size_t n) { memmove(d, s, n * 4); return d; }
extern "C" SYSV wchar4* sh_wmemset(wchar4* d, wchar4 c, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = c; return d; }
extern "C" SYSV int sh_wcscoll_l(const wchar4* a, const wchar4* b, void*) { while (*a && *a == *b) { ++a; ++b; } return *a < *b ? -1 : *a > *b; }
extern "C" SYSV size_t sh_wcsxfrm_l(wchar4* d, const wchar4* s, size_t n, void*) { size_t l = sh_wcslen(s); if (n) { size_t k = l < n - 1 ? l : n - 1; memcpy(d, s, k * 4); d[k] = 0; } return l; }
template <class F> static auto wconv(const wchar4* s, wchar4** e, F f) {
    std::string n = narrow4(s); char* ne = nullptr; auto v = f(n.c_str(), &ne);
    if (e) *e = (wchar4*)s + (ne - n.c_str());
    return v;
}
extern "C" SYSV double sh_wcstod(const wchar4* s, wchar4** e) { return wconv(s, e, [](const char* a, char** b) { return strtod(a, b); }); }
extern "C" SYSV float sh_wcstof(const wchar4* s, wchar4** e) { return wconv(s, e, [](const char* a, char** b) { return strtof(a, b); }); }
extern "C" SYSV long double sh_wcstold(const wchar4* s, wchar4** e) { return wconv(s, e, [](const char* a, char** b) { return __mingw_strtold(a, b); }); }
extern "C" SYSV long long sh_wcstol(const wchar4* s, wchar4** e, int base) { return wconv(s, e, [base](const char* a, char** b) { return strtoll(a, b, base); }); }
extern "C" SYSV long long sh_wcstoll(const wchar4* s, wchar4** e, int base) { return wconv(s, e, [base](const char* a, char** b) { return strtoll(a, b, base); }); }
extern "C" SYSV unsigned long long sh_wcstoul(const wchar4* s, wchar4** e, int base) { return wconv(s, e, [base](const char* a, char** b) { return strtoull(a, b, base); }); }
extern "C" SYSV unsigned long long sh_wcstoull(const wchar4* s, wchar4** e, int base) { return wconv(s, e, [base](const char* a, char** b) { return strtoull(a, b, base); }); }
// multibyte: single-byte "C" locale semantics (MB_CUR_MAX == 1)
extern "C" SYSV size_t sh___ctype_get_mb_cur_max() { return 1; }
extern "C" SYSV size_t sh_mbrtowc(wchar4* pwc, const char* s, size_t n, void*) {
    if (!s) return 0; if (!n) return (size_t)-2;
    unsigned char c = (unsigned char)*s; if (pwc) *pwc = c; return c ? 1 : 0;
}
extern "C" SYSV size_t sh_mbrlen(const char* s, size_t n, void* ps) { return sh_mbrtowc(nullptr, s, n, ps); }
extern "C" SYSV int sh_mbtowc(wchar4* pwc, const char* s, size_t n) { if (!s) return 0; if (!n) return -1; unsigned char c = (unsigned char)*s; if (pwc) *pwc = c; return c ? 1 : 0; }
extern "C" SYSV size_t sh_mbsnrtowcs(wchar4* d, const char** src, size_t nms, size_t len, void*) {
    const char* s = *src; size_t i = 0;
    for (; i < nms && (!d || i < len); ++i) { unsigned char c = (unsigned char)s[i]; if (d) d[i] = c; if (!c) { if (d) *src = nullptr; return i; } }
    if (d) *src = s + i; return i;
}
extern "C" SYSV size_t sh_mbsrtowcs(wchar4* d, const char** src, size_t len, void* ps) { return sh_mbsnrtowcs(d, src, (size_t)-1, len, ps); }
extern "C" SYSV size_t sh_wcrtomb(char* s, wchar4 wc, void*) { if (!s) return 1; if (wc > 255) { t_errno = 84; return (size_t)-1; } *s = (char)wc; return 1; }
extern "C" SYSV size_t sh_wcsnrtombs(char* d, const wchar4** src, size_t nwc, size_t len, void*) {
    const wchar4* s = *src; size_t i = 0;
    for (; i < nwc && (!d || i < len); ++i) { wchar4 c = s[i]; if (c > 255) { t_errno = 84; return (size_t)-1; } if (d) d[i] = (char)c; if (!c) { if (d) *src = nullptr; return i; } }
    if (d) *src = s + i; return i;
}
extern "C" SYSV uint32_t sh_btowc(int c) { return c == -1 ? 0xFFFFFFFFu : (uint32_t)(c & 0xff); }
extern "C" SYSV int sh_wctob(uint32_t c) { return c < 256 ? (int)c : -1; }

// ----------------------------------------------------------------- locale
struct bionic_lconv {
    const char* decimal_point; const char* thousands_sep; const char* grouping;
    const char* int_curr_symbol; const char* currency_symbol; const char* mon_decimal_point;
    const char* mon_thousands_sep; const char* mon_grouping; const char* positive_sign; const char* negative_sign;
    char f[14];
};
static bionic_lconv g_lconv = {".", "", "", "", "", "", "", "", "", "", {127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127, 127}};
static char g_locale_dummy[64];
extern "C" SYSV void* sh_newlocale(int, const char* name, void*) { TR(); slog("newlocale(%s)", name ? name : "(null)"); return g_locale_dummy; }
extern "C" SYSV void* sh_uselocale(void*) { return (void*)-1; }
extern "C" SYSV void sh_freelocale(void*) {}
extern "C" SYSV void* sh_localeconv() { return &g_lconv; }
extern "C" SYSV const char* sh_setlocale(int, const char* n) { TR(); slog("setlocale(%s)", n ? n : "(query)"); return "C"; }

// ------------------------------------------------------------------- math
extern "C" SYSV double sh_sin(double x) { return sin(x); }
extern "C" SYSV double sh_cos(double x) { return cos(x); }
extern "C" SYSV double sh_tan(double x) { return tan(x); }
extern "C" SYSV double sh_asin(double x) { return asin(x); }
extern "C" SYSV double sh_acos(double x) { return acos(x); }
extern "C" SYSV double sh_atan(double x) { return atan(x); }
extern "C" SYSV double sh_atan2(double y, double x) { return atan2(y, x); }
extern "C" SYSV double sh_exp(double x) { return exp(x); }
extern "C" SYSV double sh_exp2(double x) { return exp2(x); }
extern "C" SYSV double sh_log(double x) { return log(x); }
extern "C" SYSV double sh_pow(double a, double b) { return pow(a, b); }
extern "C" SYSV double sh_ceil(double x) { return ceil(x); }
extern "C" SYSV double sh_round(double x) { return round(x); }
extern "C" SYSV double sh_ldexp(double x, int e) { return ldexp(x, e); }
extern "C" SYSV void sh_sincos(double x, double* s, double* c) { *s = sin(x); *c = cos(x); }
extern "C" SYSV float sh_sinf(float x) { return sinf(x); }
extern "C" SYSV float sh_cosf(float x) { return cosf(x); }
extern "C" SYSV float sh_tanf(float x) { return tanf(x); }
extern "C" SYSV float sh_asinf(float x) { return asinf(x); }
extern "C" SYSV float sh_acosf(float x) { return acosf(x); }
extern "C" SYSV float sh_atanf(float x) { return atanf(x); }
extern "C" SYSV float sh_atan2f(float y, float x) { return atan2f(y, x); }
extern "C" SYSV float sh_exp2f(float x) { return exp2f(x); }
extern "C" SYSV float sh_log10f(float x) { return log10f(x); }
extern "C" SYSV float sh_powf(float a, float b) { return powf(a, b); }
extern "C" SYSV float sh_roundf(float x) { return roundf(x); }
extern "C" SYSV float sh_cbrtf(float x) { return cbrtf(x); }
extern "C" SYSV void sh_sincosf(float x, float* s, float* c) { *s = sinf(x); *c = cosf(x); }

// --------------------------------------------------------- qsort / rand
static thread_local int (SYSV* t_cmp)(const void*, const void*) = nullptr;
static int __cdecl cmp_tramp(const void* a, const void* b) { return t_cmp(a, b); }
extern "C" SYSV void sh_qsort(void* base, size_t n, size_t sz, int (SYSV* cmp)(const void*, const void*)) {
    auto prev = t_cmp; t_cmp = cmp; qsort(base, n, sz, cmp_tramp); t_cmp = prev;
}
// bionic rand(): RAND_MAX = 0x7fffffff. Spike approximation, not bit-exact.
static uint64_t g_rand_state = 1;
extern "C" SYSV void sh_srand(unsigned s) { g_rand_state = s; }
extern "C" SYSV int sh_rand() { g_rand_state = g_rand_state * 6364136223846793005ull + 1442695040888963407ull; return (int)((g_rand_state >> 33) & 0x7fffffff); }

// ------------------------------------------------------------- process
extern "C" SYSV int sh___cxa_atexit(void*, void*, void*) { return 0; }
extern "C" SYSV void sh___cxa_finalize(void*) {}
#ifdef G101
void (*g_fatal_notice)(const char* what, unsigned code) = nullptr;   // G10.1: crash message (loader.cpp)
extern "C" SYSV void sh___stack_chk_fail() { slog("FATAL __stack_chk_fail"); fflush(nullptr); if (g_fatal_notice) g_fatal_notice("verificação de pilha", 0xC1); ExitProcess(0xC1); }
#else
extern "C" SYSV void sh___stack_chk_fail() { slog("FATAL __stack_chk_fail"); fflush(nullptr); ExitProcess(0xC1); }
#endif
void (*g_stack_dump)(const void*) = nullptr;
#ifdef G101
extern "C" SYSV void sh_abort() { slog("FATAL abort() called by the library"); int here = 0; if (g_stack_dump) g_stack_dump(&here); fflush(nullptr); if (g_fatal_notice) g_fatal_notice("abort", 0xC2); ExitProcess(0xC2); }
#else
extern "C" SYSV void sh_abort() { slog("FATAL abort() called by the library"); int here = 0; if (g_stack_dump) g_stack_dump(&here); fflush(nullptr); ExitProcess(0xC2); }
#endif
extern "C" SYSV void sh_exit(int c) { slog("exit(%d) called by the library", c); fflush(nullptr); ExitProcess((UINT)c); }
extern "C" SYSV void sh_android_set_abort_message(const char* m) { slog("android_set_abort_message: %s", m ? m : ""); }
extern "C" SYSV char* sh_getenv(const char* n) { TR(); slog("getenv(%s)", n); return nullptr; }
extern "C" SYSV long sh_sysconf(int name) {
    long r = -1;
    if (name == 39 || name == 40) r = 4096;        // _SC_PAGESIZE / _SC_PAGE_SIZE
    else if (name == 96 || name == 97) r = 4;     // _SC_NPROCESSORS_CONF / ONLN
    else if (name == 6) r = 100;                  // _SC_CLK_TCK
    slog("sysconf(%d) -> %ld", name, r);
    return r;
}
extern "C" SYSV int sh_sched_yield() { SwitchToThread(); return 0; }

// ---------------------------------------------------------------- pthread
static bool is_ptr(void* p) { return (uintptr_t)p > 0x10000; }
static CRITICAL_SECTION* mtx_get(void* m) {
    void** slot = (void**)m;
    void* p = *(void* volatile*)slot;
    if (is_ptr(p)) return (CRITICAL_SECTION*)p;
    auto* cs = new CRITICAL_SECTION; InitializeCriticalSection(cs);
    void* prev = InterlockedCompareExchangePointer(slot, cs, p);
    if (prev != p) { DeleteCriticalSection(cs); delete cs; return (CRITICAL_SECTION*)prev; }
    return cs;
}
extern "C" SYSV int sh_pthread_mutex_init(void* m, const void*) { *(void**)m = nullptr; mtx_get(m); return 0; }
extern "C" SYSV int sh_pthread_mutex_destroy(void*) { return 0; }
extern "C" SYSV int sh_pthread_mutex_lock(void* m) { EnterCriticalSection(mtx_get(m)); return 0; }
extern "C" SYSV int sh_pthread_mutex_trylock(void* m) { return TryEnterCriticalSection(mtx_get(m)) ? 0 : 16; }
extern "C" SYSV int sh_pthread_mutex_unlock(void* m) { LeaveCriticalSection(mtx_get(m)); return 0; }
extern "C" SYSV int sh_pthread_mutexattr_init(void* a) { *(int*)a = 0; return 0; }
extern "C" SYSV int sh_pthread_mutexattr_destroy(void*) { return 0; }
extern "C" SYSV int sh_pthread_mutexattr_settype(void* a, int t) { *(int*)a = t; return 0; }
extern "C" SYSV int sh_pthread_cond_init(void* c, const void*) { *(void**)c = nullptr; return 0; }
extern "C" SYSV int sh_pthread_cond_destroy(void*) { return 0; }
extern "C" SYSV int sh_pthread_cond_signal(void* c) { WakeConditionVariable((PCONDITION_VARIABLE)c); return 0; }
extern "C" SYSV int sh_pthread_cond_broadcast(void* c) { WakeAllConditionVariable((PCONDITION_VARIABLE)c); return 0; }
extern "C" SYSV int sh_pthread_cond_wait(void* c, void* m) { SleepConditionVariableCS((PCONDITION_VARIABLE)c, mtx_get(m), INFINITE); return 0; }
struct ts64 { int64_t sec; int64_t nsec; };
static int64_t realtime_ns() {
    FILETIME ft; GetSystemTimePreciseAsFileTime(&ft);
    uint64_t t = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return (int64_t)(t - 116444736000000000ull) * 100;
}
static int64_t mono_ns() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return (int64_t)((double)t.QuadPart * 1e9 / (double)g_freq.QuadPart); }
extern "C" SYSV int sh_pthread_cond_timedwait(void* c, void* m, const ts64* abs) {
    int64_t now = realtime_ns(), tgt = abs->sec * 1000000000ll + abs->nsec;
    DWORD ms = tgt > now ? (DWORD)((tgt - now) / 1000000) : 0;
    if (!SleepConditionVariableCS((PCONDITION_VARIABLE)c, mtx_get(m), ms)) return 110; // ETIMEDOUT
    return 0;
}
// rwlock: SRWLOCK at offset 0, exclusive owner thread id at offset 8
extern "C" SYSV int sh_pthread_rwlock_rdlock(void* l) { AcquireSRWLockShared((PSRWLOCK)l); return 0; }
extern "C" SYSV int sh_pthread_rwlock_wrlock(void* l) { AcquireSRWLockExclusive((PSRWLOCK)l); ((volatile DWORD*)l)[2] = GetCurrentThreadId(); return 0; }
extern "C" SYSV int sh_pthread_rwlock_unlock(void* l) {
    volatile DWORD* o = (volatile DWORD*)l;
    if (o[2] == GetCurrentThreadId()) { o[2] = 0; ReleaseSRWLockExclusive((PSRWLOCK)l); }
    else ReleaseSRWLockShared((PSRWLOCK)l);
    return 0;
}
extern "C" SYSV int sh_pthread_once(volatile long* o, void (SYSV* fn)()) {
    if (*(volatile int*)o == 2) return 0;
    if (InterlockedCompareExchange((volatile LONG*)o, 1, 0) == 0) { fn(); InterlockedExchange((volatile LONG*)o, 2); }
    else while (*(volatile int*)o != 2) SwitchToThread();
    return 0;
}
extern "C" SYSV int sh_pthread_key_create(unsigned* k, void*) { *k = TlsAlloc(); return 0; }
extern "C" SYSV int sh_pthread_key_delete(unsigned k) { TlsFree(k); return 0; }
extern "C" SYSV void* sh_pthread_getspecific(unsigned k) { return TlsGetValue(k); }
extern "C" SYSV int sh_pthread_setspecific(unsigned k, const void* v) { TlsSetValue(k, (void*)v); return 0; }
struct ThrStart { void* (SYSV* fn)(void*); void* arg; };
static std::mutex g_thr_mx;
static std::unordered_map<unsigned long, HANDLE> g_threads;
static DWORD WINAPI thr_tramp(LPVOID p) {
    ThrStart s = *(ThrStart*)p; delete (ThrStart*)p;
    slog("thread start fn=lib+0x%llx", (unsigned long long)((uint8_t*)s.fn - g_image.base));
    s.fn(s.arg);
    slog("thread end");
    return 0;
}
extern "C" SYSV int sh_pthread_create(unsigned long* th, const void*, void* (SYSV* fn)(void*), void* arg) {
    TR();
    DWORD tid = 0;
    HANDLE h = CreateThread(nullptr, 8u << 20, thr_tramp, new ThrStart{fn, arg}, 0, &tid);  // 8 MB committed: no stack probes in the library
    if (!h) return 11;
    { std::lock_guard<std::mutex> lk(g_thr_mx); g_threads[tid] = h; }
    *th = tid;
    slog("pthread_create -> t%05lu (fn=lib+0x%llx)", tid, (unsigned long long)((uint8_t*)fn - g_image.base));
    return 0;
}
extern "C" SYSV int sh_pthread_join(unsigned long th, void** ret) {
    HANDLE h; { std::lock_guard<std::mutex> lk(g_thr_mx); h = g_threads[th]; }
    if (h) WaitForSingleObject(h, INFINITE);
    if (ret) *ret = nullptr; return 0;
}
extern "C" SYSV int sh_pthread_detach(unsigned long) { return 0; }
extern "C" SYSV unsigned long sh_pthread_self() { return GetCurrentThreadId(); }
extern "C" SYSV int sh_pthread_equal(unsigned long a, unsigned long b) { return a == b; }
extern "C" SYSV int sh_pthread_attr_init(void* a) { memset(a, 0, 56); return 0; }
extern "C" SYSV int sh_pthread_attr_setdetachstate(void*, int) { return 0; }
extern "C" SYSV int sh_pthread_setname_np(unsigned long t, const char* n) { slog("pthread_setname_np(t%05lu, %s)", t, n); return 0; }
static HANDLE sem_get(void* s) {
    void** slot = (void**)s; void* p = *(void* volatile*)slot;
    if (is_ptr(p)) return p;
    HANDLE h = CreateSemaphoreA(nullptr, 0, 0x7fffffff, nullptr);
    void* prev = InterlockedCompareExchangePointer(slot, h, p);
    if (prev != p) { CloseHandle(h); return prev; }
    return h;
}
extern "C" SYSV int sh_sem_init(void* s, int, unsigned v) { *(void**)s = CreateSemaphoreA(nullptr, (LONG)v, 0x7fffffff, nullptr); return 0; }
extern "C" SYSV int sh_sem_destroy(void*) { return 0; }
extern "C" SYSV int sh_sem_post(void* s) { ReleaseSemaphore(sem_get(s), 1, nullptr); return 0; }
extern "C" SYSV int sh_sem_wait(void* s) { WaitForSingleObject(sem_get(s), INFINITE); return 0; }

// ------------------------------------------------------------------- time
#ifdef G99G
static std::mutex g_vclk_mx;
static bool g_vclk_frozen = false;
static int64_t g_vclk_rt_offset = 0;
static int64_t g_vclk_mo_offset = 0;
static int64_t g_vclk_rt_frozen = 0;
static int64_t g_vclk_mo_frozen = 0;

void g99g_vclock_set_frozen(bool frozen) {
    std::lock_guard<std::mutex> lk(g_vclk_mx);
    if (frozen == g_vclk_frozen) return;
    int64_t rrt = realtime_ns(), rmo = mono_ns();
    if (frozen) {
        g_vclk_rt_frozen = rrt + g_vclk_rt_offset;
        g_vclk_mo_frozen = rmo + g_vclk_mo_offset;
        g_vclk_frozen = true;
    } else {
        g_vclk_rt_offset = g_vclk_rt_frozen - rrt;
        g_vclk_mo_offset = g_vclk_mo_frozen - rmo;
        g_vclk_frozen = false;
    }
}

void g99g_vclock_step_ns(int64_t delta_ns) {
    std::lock_guard<std::mutex> lk(g_vclk_mx);
    if (!g_vclk_frozen) return;
    g_vclk_rt_frozen += delta_ns;
    g_vclk_mo_frozen += delta_ns;
}

static int64_t game_realtime_ns() {
    std::lock_guard<std::mutex> lk(g_vclk_mx);
    if (g_vclk_frozen) return g_vclk_rt_frozen;
    return realtime_ns() + g_vclk_rt_offset;
}

static int64_t game_mono_ns() {
    std::lock_guard<std::mutex> lk(g_vclk_mx);
    if (g_vclk_frozen) return g_vclk_mo_frozen;
    return mono_ns() + g_vclk_mo_offset;
}

extern "C" SYSV int sh_clock_gettime(int id, ts64* ts) {
    int64_t ns = id == 0 ? game_realtime_ns() : game_mono_ns();
    ts->sec = ns / 1000000000; ts->nsec = ns % 1000000000; return 0;
}
struct tv64 { int64_t sec; int64_t usec; };
extern "C" SYSV int sh_gettimeofday(tv64* tv, void*) { int64_t ns = game_realtime_ns(); if (tv) { tv->sec = ns / 1000000000; tv->usec = (ns / 1000) % 1000000; } return 0; }
#else
extern "C" SYSV int sh_clock_gettime(int id, ts64* ts) {
    int64_t ns = id == 0 ? realtime_ns() : mono_ns();
    ts->sec = ns / 1000000000; ts->nsec = ns % 1000000000; return 0;
}
struct tv64 { int64_t sec; int64_t usec; };
extern "C" SYSV int sh_gettimeofday(tv64* tv, void*) { int64_t ns = realtime_ns(); if (tv) { tv->sec = ns / 1000000000; tv->usec = (ns / 1000) % 1000000; } return 0; }
#endif
extern "C" SYSV int sh_nanosleep(const ts64* r, ts64* rem) { Sleep((DWORD)(r->sec * 1000 + (r->nsec + 999999) / 1000000)); if (rem) rem->sec = rem->nsec = 0; return 0; }
extern "C" SYSV int sh_usleep(unsigned us) { Sleep((us + 999) / 1000); return 0; }
extern "C" SYSV int64_t sh_time(int64_t* t) { int64_t v = realtime_ns() / 1000000000; if (t) *t = v; return v; }
struct bionic_tm { int v[9]; long long gmtoff; const char* zone; };
static thread_local bionic_tm t_tm;
static bionic_tm* fill_tm(const struct tm* src) { memcpy(t_tm.v, src, sizeof(int) * 9); t_tm.gmtoff = 0; t_tm.zone = "UTC"; return &t_tm; }
extern "C" SYSV bionic_tm* sh_localtime(const int64_t* t) { struct tm r; __time64_t v = *t; _localtime64_s(&r, &v); return fill_tm(&r); }
extern "C" SYSV bionic_tm* sh_gmtime(const int64_t* t) { struct tm r; __time64_t v = *t; _gmtime64_s(&r, &v); return fill_tm(&r); }
extern "C" SYSV size_t sh_strftime(char* b, size_t m, const char* f, const bionic_tm* tm) { struct tm r; memcpy(&r, tm->v, sizeof(int) * 9); return strftime(b, m, f, &r); }
extern "C" SYSV size_t sh_strftime_l(char* b, size_t m, const char* f, const bionic_tm* tm, void*) { return sh_strftime(b, m, f, tm); }

// ------------------------------------------------------------------ files
static uint8_t g_sF[3 * 152];
static bool is_std(void* f, int* which) {
    uint8_t* p = (uint8_t*)f;
    if (p >= g_sF && p < g_sF + sizeof g_sF) { *which = (int)((p - g_sF) / 152); return true; }
    return false;
}
static void std_write(int which, const char* s, size_t n) {
    std::string t(s, n); while (!t.empty() && (t.back() == '\n' || t.back() == '\r')) t.pop_back();
    if (!t.empty()) slog("[%s] %s", which == 2 ? "stderr" : "stdout", t.c_str());
}
// Virtual read-only files: a byte range of the user's own APK (an OBB stored
// uncompressed inside it). Nothing is extracted or written to disk.
struct VSrc { std::string apk; uint64_t off, len; };
static std::unordered_map<std::string, VSrc> g_vsrc;
struct VFile { HANDLE h; uint64_t off, len, pos;
#ifdef G141
    struct VComp* c = nullptr;   // G14.1: made of pieces
#endif
};
#ifdef G141
#include "g141_assets.hpp"
struct VComp { std::vector<VPiece> p; uint64_t len = 0; std::mutex mx; };
static std::unordered_map<std::string, VComp*> g_vcomp;   // filled before the game starts; only read afterwards
void vobb_register_pieces(const char* vpath, std::vector<VPiece>&& p) {
    auto* c = new VComp; c->p = std::move(p); if (!c->p.empty()) c->len = c->p.back().at + c->p.back().len;
    g_vcomp[vpath] = c;
}
static uint64_t vcomp_read(VComp* c, uint64_t pos, uint8_t* b, uint64_t want) {   // bytes [pos, pos+want) are inside the file
    auto it = std::upper_bound(c->p.begin(), c->p.end(), pos, [](uint64_t v, const VPiece& x) { return v < x.at; }); --it;
    uint64_t done = 0;
    for (; done < want && it != c->p.end(); ++it) {
        VPiece& p = *it; const uint64_t in = pos + done - p.at, n = std::min(want - done, p.len - in);
        if (!p.note.empty() && !p.noted) { std::lock_guard<std::mutex> lk(c->mx); if (!p.noted) { p.noted = true; slog("G14.1 the game reads %s", p.note.c_str()); } }
        if (!p.h) memcpy(b + done, p.mem.data() + in, (size_t)n);
        else for (uint64_t k = 0; k < n;) {   // explicit offset: several readers share the handle
            OVERLAPPED o{}; const uint64_t at = p.off + in + k; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32);
            DWORD got = 0; if (!ReadFile(p.h, b + done + k, (DWORD)std::min<uint64_t>(n - k, 1u << 30), &got, &o) || !got) return done + k;
            k += got;
        }
        done += n;
    }
    return done;
}
#endif
static std::mutex g_vf_mx;
static std::unordered_map<void*, VFile*> g_vfiles;
static std::atomic<long long> g_vread_bytes{0};
void vobb_register(const char* vpath, const char* apk, uint64_t off, uint64_t len) { g_vsrc[vpath] = VSrc{apk, off, len}; }
long long vobb_bytes_read() { return g_vread_bytes.load(); }
static VFile* vf(void* f) { std::lock_guard<std::mutex> lk(g_vf_mx); auto it = g_vfiles.find(f); return it == g_vfiles.end() ? nullptr : it->second; }
extern "C" SYSV FILE* sh_fopen(const char* path, const char* mode) {
    auto it = g_vsrc.find(path);
    if (it != g_vsrc.end()) {
        if (strchr(mode, 'w') || strchr(mode, 'a') || strchr(mode, '+')) { slog("fopen(%s, %s): write refused (read-only APK range)", path, mode); t_errno = 30; return nullptr; }
#ifdef G141
        if (auto c = g_vcomp.find(path); c != g_vcomp.end()) {
            auto* v = new VFile{INVALID_HANDLE_VALUE, 0, c->second->len, 0, c->second};
            { std::lock_guard<std::mutex> lk(g_vf_mx); g_vfiles[v] = v; }
            slog("fopen(%s, %s) -> virtual file with mods, %llu bytes", path, mode, (unsigned long long)v->len);
            return (FILE*)v;
        }
#endif
        HANDLE h = CreateFileA(it->second.apk.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) { slog("fopen(%s): cannot open APK %s", path, it->second.apk.c_str()); t_errno = 2; return nullptr; }
        auto* v = new VFile{h, it->second.off, it->second.len, 0};
        { std::lock_guard<std::mutex> lk(g_vf_mx); g_vfiles[v] = v; }
        slog("fopen(%s, %s) -> APK range %s @%llu +%llu", path, mode, it->second.apk.c_str(), (unsigned long long)v->off, (unsigned long long)v->len);
        return (FILE*)v;
    }
    std::string m = mode; if (m.find('b') == std::string::npos) m += 'b';
#ifdef G121
    if (strchr(mode, 'w')) {
        extern bool g121_on_fopen_write(const char* path_c);
        if (!g121_on_fopen_write(path)) {
            slog("fopen(%s, %s) -> REFUSED by G12.1 guard", path, mode);
            t_errno = 5;
            return nullptr;
        }
    }
#endif
    FILE* f = fopen(path, m.c_str());
    slog("fopen(%s, %s) -> %s", path, mode, f ? "ok" : "FAIL");
    if (!f) set_errno_from_crt();
    return f;
}
extern "C" SYSV FILE* sh_fdopen(int fd, const char* mode) { std::string m = mode; if (m.find('b') == std::string::npos) m += 'b'; return _fdopen(fd, m.c_str()); }
extern "C" SYSV int sh_fclose(void* f) {
    int w; if (is_std(f, &w)) return 0;
    if (VFile* v = vf(f)) { if (v->h != INVALID_HANDLE_VALUE) CloseHandle(v->h); { std::lock_guard<std::mutex> lk(g_vf_mx); g_vfiles.erase(f); } delete v; return 0; }
    return fclose((FILE*)f);
}
extern "C" SYSV size_t sh_fread(void* b, size_t s, size_t n, void* f) {
    int w; if (is_std(f, &w)) return 0;
    if (VFile* v = vf(f)) {
        uint64_t want = (uint64_t)s * n; if (v->pos >= v->len || !s) return 0;
        if (want > v->len - v->pos) want = v->len - v->pos;
#ifdef G141
        if (v->c) { const uint64_t got = vcomp_read(v->c, v->pos, (uint8_t*)b, want); v->pos += got; g_vread_bytes += (long long)got; return (size_t)(got / s); }
#endif
        LARGE_INTEGER li; li.QuadPart = (LONGLONG)(v->off + v->pos); SetFilePointerEx(v->h, li, nullptr, FILE_BEGIN);
        uint64_t done = 0;
        while (done < want) { DWORD got = 0; DWORD chunk = (DWORD)std::min<uint64_t>(want - done, 1u << 30); if (!ReadFile(v->h, (uint8_t*)b + done, chunk, &got, nullptr) || !got) break; done += got; }
        v->pos += done; g_vread_bytes += (long long)done;
        return (size_t)(done / s);
    }
    return fread(b, s, n, (FILE*)f);
}
extern "C" SYSV size_t sh_fwrite(const void* b, size_t s, size_t n, void* f) { int w; if (is_std(f, &w)) { std_write(w, (const char*)b, s * n); return n; } if (vf(f)) return 0; return fwrite(b, s, n, (FILE*)f); }
extern "C" SYSV int sh_fseek(void* f, long long o, int wh) {
    int w; if (is_std(f, &w)) return -1;
    if (VFile* v = vf(f)) {
        long long np = wh == 0 ? o : wh == 1 ? (long long)v->pos + o : (long long)v->len + o;
        if (np < 0) { t_errno = 22; return -1; }
        v->pos = (uint64_t)np; return 0;
    }
    return _fseeki64((FILE*)f, o, wh);
}
extern "C" SYSV int sh_fseeko(void* f, long long o, int wh) { return sh_fseek(f, o, wh); }
extern "C" SYSV long long sh_ftell(void* f) { int w; if (is_std(f, &w)) return -1; if (VFile* v = vf(f)) return (long long)v->pos; return _ftelli64((FILE*)f); }
extern "C" SYSV long long sh_ftello(void* f) { return sh_ftell(f); }
extern "C" SYSV int sh_fflush(void* f) { int w; if (!f || is_std(f, &w) || vf(f)) return 0; return fflush((FILE*)f); }
extern "C" SYSV int sh_ferror(void* f) { int w; if (is_std(f, &w) || vf(f)) return 0; return ferror((FILE*)f); }
extern "C" SYSV void sh_clearerr(void* f) { int w; if (!is_std(f, &w) && !vf(f)) clearerr((FILE*)f); }
extern "C" SYSV void sh_rewind(void* f) { int w; if (is_std(f, &w)) return; if (VFile* v = vf(f)) { v->pos = 0; return; } rewind((FILE*)f); }
extern "C" SYSV int sh_fputc(int c, void* f) { int w; if (is_std(f, &w)) { char ch = (char)c; std_write(w, &ch, 1); return c; } return fputc(c, (FILE*)f); }
extern "C" SYSV int sh_fputs(const char* s, void* f) { int w; if (is_std(f, &w)) { std_write(w, s, strlen(s)); return 0; } return fputs(s, (FILE*)f); }
extern "C" SYSV int sh_puts(const char* s) { std_write(1, s, strlen(s)); return 0; }
extern "C" SYSV int sh_putchar(int c) { return c; }
extern "C" SYSV int sh_remove(const char* p) { slog("remove(%s)", p); return remove(p); }
extern "C" SYSV int sh_rename(const char* a, const char* b) { slog("rename(%s, %s)", a, b); return rename(a, b); }
static int lin_to_win_flags(int f) {
    int w = _O_BINARY;
    if ((f & 3) == 1) w |= _O_WRONLY; else if ((f & 3) == 2) w |= _O_RDWR; else w |= _O_RDONLY;
    if (f & 0100) w |= _O_CREAT; if (f & 0200) w |= _O_EXCL; if (f & 01000) w |= _O_TRUNC; if (f & 02000) w |= _O_APPEND;
    return w;
}
static int do_open(const char* p, int flags, int mode) {
    int fd = _open(p, lin_to_win_flags(flags), mode ? _S_IREAD | _S_IWRITE : 0);
    slog("open(%s, 0%o) -> %d", p, flags, fd);
    if (fd < 0) set_errno_from_crt();
    return fd;
}
extern "C" SYSV int sh___open_2(const char* p, int flags) { return do_open(p, flags, 0); }
extern "C" SYSV long long sh_read(int fd, void* b, size_t n) { int r = _read(fd, b, (unsigned)n); if (r < 0) set_errno_from_crt(); return r; }
extern "C" SYSV long long sh___read_chk(int fd, void* b, size_t n, size_t) { return sh_read(fd, b, n); }
extern "C" SYSV long long sh_write(int fd, const void* b, size_t n) { if (fd == 1 || fd == 2) { std_write(fd, (const char*)b, n); return (long long)n; } int r = _write(fd, b, (unsigned)n); if (r < 0) set_errno_from_crt(); return r; }
extern "C" SYSV int sh_close(int fd) { return _close(fd); }
extern "C" SYSV int sh_pipe(int fds[2]) { int r = _pipe(fds, 65536, _O_BINARY); slog("pipe() -> %d [%d,%d]", r, fds[0], fds[1]); return r; }
struct bionic_stat { uint64_t dev, ino, nlink; uint32_t mode, uid, gid, pad; uint64_t rdev; int64_t size, blksize, blocks; int64_t at, atn, mt, mtn, ct, ctn; int64_t unused[3]; };
extern "C" SYSV int sh_stat(const char* p, bionic_stat* st) {
    auto vit = g_vsrc.find(p);
    if (vit != g_vsrc.end()) {
        memset(st, 0, sizeof *st); st->mode = 0100444; st->nlink = 1; st->size = (int64_t)vit->second.len; st->blksize = 4096;
#ifdef G141
        if (auto c = g_vcomp.find(p); c != g_vcomp.end()) st->size = (int64_t)c->second->len;
#endif
        slog("stat(%s) -> APK range, %llu bytes", p, (unsigned long long)vit->second.len); return 0;
    }
    struct _stat64 s; int r = _stat64(p, &s);
    slog("stat(%s) -> %d", p, r);
    if (r) { set_errno_from_crt(); return -1; }
    memset(st, 0, sizeof *st);
    st->mode = s.st_mode; st->nlink = 1; st->size = s.st_size; st->blksize = 4096; st->blocks = (s.st_size + 511) / 512;
    st->at = s.st_atime; st->mt = s.st_mtime; st->ct = s.st_ctime;
    return 0;
}
extern "C" SYSV int sh_access(const char* p, int m) { if (g_vsrc.count(p)) { slog("access(%s) -> 0 (APK range)", p); return (m & 2) ? -1 : 0; } int r = _access(p, m & 6); slog("access(%s, %d) -> %d", p, m, r); if (r) set_errno_from_crt(); return r; }
extern "C" SYSV int sh_mkdir(const char* p, int) { int r = _mkdir(p); slog("mkdir(%s) -> %d", p, r); if (r) set_errno_from_crt(); return r; }
extern "C" SYSV char* sh_realpath(const char* p, char* out) {
    char tmp[4096]; if (!_fullpath(tmp, p, sizeof tmp)) return nullptr;
    slog("realpath(%s) -> %s", p, tmp);
    if (out) { strcpy(out, tmp); return out; }
    return my_strdup(tmp);
}
struct bionic_dirent { uint64_t ino; int64_t off; uint16_t reclen; uint8_t type; char name[256]; };
struct MyDir { HANDLE h; WIN32_FIND_DATAA fd; bool first; bionic_dirent de; };
extern "C" SYSV void* sh_opendir(const char* p) {
    auto* d = new MyDir; std::string pat = std::string(p) + "\\*";
    d->h = FindFirstFileA(pat.c_str(), &d->fd); d->first = true;
    slog("opendir(%s) -> %s", p, d->h == INVALID_HANDLE_VALUE ? "FAIL" : "ok");
    if (d->h == INVALID_HANDLE_VALUE) { delete d; t_errno = 2; return nullptr; }
    return d;
}
extern "C" SYSV bionic_dirent* sh_readdir(void* dp) {
    auto* d = (MyDir*)dp;
    if (!d->first && !FindNextFileA(d->h, &d->fd)) return nullptr;
    d->first = false;
    memset(&d->de, 0, sizeof d->de);
    d->de.type = (d->fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 4 : 8;
    d->de.reclen = sizeof d->de;
    strncpy(d->de.name, d->fd.cFileName, 255);
    return &d->de;
}
extern "C" SYSV int sh_closedir(void* dp) { auto* d = (MyDir*)dp; FindClose(d->h); delete d; return 0; }
extern "C" SYSV int sh_flock(int, int) { return 0; }
// inotify: a descriptor that never reports events (a pipe nobody writes). Firebase asserts if inotify_init fails.
extern "C" SYSV int sh_inotify_init() { int fds[2]; if (_pipe(fds, 4096, _O_BINARY)) { t_errno = 24; return -1; } slog("inotify_init -> fd %d (never reports events)", fds[0]); return fds[0]; }
extern "C" SYSV int sh_inotify_add_watch(int fd, const char* p, unsigned m) { slog("inotify_add_watch(%d, %s, 0x%x) -> 1 (no events will be delivered)", fd, p ? p : "", m); return 1; }
extern "C" SYSV int sh_select(int, void*, void*, void*, void*) { TR(); return 0; }

// ---------------------------------------------------- network (disabled)
extern "C" SYSV int sh_socket(int, int, int) { TR(); slog("socket(): network disabled in the spike"); t_errno = 13; return -1; }
extern "C" SYSV int sh_neg1() { t_errno = 13; return -1; }
extern "C" SYSV int sh_getaddrinfo(const char* h, const char*, const void*, void** res) { TR(); slog("getaddrinfo(%s): network disabled", h ? h : ""); if (res) *res = nullptr; return 4; }
extern "C" SYSV void sh_freeaddrinfo(void*) {}
extern "C" SYSV const char* sh_inet_ntop(int, const void*, char*, unsigned) { return nullptr; }
extern "C" SYSV int sh_inet_pton(int, const char*, void*) { return 0; }

// --------------------------------------------------------- printf (SysV)
static std::string fmt1v(const char* spec, ...) {
    va_list ap; va_start(ap, spec);
    va_list ap2; va_copy(ap2, ap);
    int n = vsnprintf(nullptr, 0, spec, ap);
    std::string r; r.resize(n > 0 ? n : 0);
    if (n > 0) vsnprintf(&r[0], n + 1, spec, ap2);
    va_end(ap2); va_end(ap);
    return r;
}
std::string sysv_format(const char* fmt, sysv_va* va) {
#define fmt1(S, ...) fmt1v(std::string(S).c_str(), __VA_ARGS__)
    std::string out;
    for (const char* p = fmt; *p; ++p) {
        if (*p != '%') { out += *p; continue; }
        ++p;
        if (*p == '%') { out += '%'; continue; }
        std::string s = "%";
        while (*p && strchr("-+ #0'", *p)) { if (*p != '\'') s += *p; ++p; }
        if (*p == '*') { int w = (int)va_gp(va); s += std::to_string(w); ++p; }
        else while (*p >= '0' && *p <= '9') s += *p++;
        if (*p == '.') {
            ++p;
            if (*p == '*') { int pr = (int)va_gp(va); if (pr >= 0) s += "." + std::to_string(pr); ++p; }
            else { s += '.'; while (*p >= '0' && *p <= '9') s += *p++; }
        }
        int len = 0; // 1 hh 2 h 3 l 4 ll 5 L 6 z/j/t
        if (*p == 'h') { ++p; len = 2; if (*p == 'h') { ++p; len = 1; } }
        else if (*p == 'l') { ++p; len = 3; if (*p == 'l') { ++p; len = 4; } }
        else if (*p == 'L') { ++p; len = 5; }
        else if (*p == 'q') { ++p; len = 4; }
        else if (*p == 'z' || *p == 'j' || *p == 't') { ++p; len = 6; }
        char c = *p;
        if (!c) break;
        switch (c) {
        case 'd': case 'i': {
            uint64_t raw = va_gp(va);
            if (len == 3 || len == 4 || len == 6) out += fmt1(s + "lld", (long long)raw);
            else if (len == 1) out += fmt1(s + "d", (int)(signed char)raw);
            else if (len == 2) out += fmt1(s + "d", (int)(short)raw);
            else out += fmt1(s + "d", (int)raw);
            break; }
        case 'u': case 'o': case 'x': case 'X': {
            uint64_t raw = va_gp(va);
            std::string cs(1, c);
            if (len == 3 || len == 4 || len == 6) out += fmt1(s + "ll" + cs, (unsigned long long)raw);
            else if (len == 1) out += fmt1(s + cs, (unsigned)(unsigned char)raw);
            else if (len == 2) out += fmt1(s + cs, (unsigned)(unsigned short)raw);
            else out += fmt1(s + cs, (unsigned)raw);
            break; }
        case 'c': out += fmt1(s + "c", (int)(char)va_gp(va)); break;
        case 's': {
            uint64_t raw = va_gp(va);
            if (!raw) { out += fmt1(s + "s", "(null)"); break; }
            if (len == 3) { std::string n = narrow4((const wchar4*)raw); out += fmt1(s + "s", n.c_str()); }
            else out += fmt1(s + "s", (const char*)raw);
            break; }
        case 'p': out += fmt1("0x%llx", (unsigned long long)va_gp(va)); break;
        case 'f': case 'F': case 'e': case 'E': case 'g': case 'G': case 'a': case 'A': {
            double d;
            if (len == 5) {  // long double: passed in memory, 16-byte aligned
                uintptr_t a = (uintptr_t)va->overflow_arg_area; a = (a + 15) & ~(uintptr_t)15;
                long double ld; memcpy(&ld, (void*)a, 10); d = (double)ld; va->overflow_arg_area = (uint8_t*)(a + 16);
            } else d = va_fp(va);
            out += fmt1(s + std::string(1, c), d);
            break; }
        case 'n': { int* ip = (int*)va_gp(va); if (ip) *ip = (int)out.size(); break; }
        case 'm': out += strerror(t_errno); break;
        default: out += '%'; out += c; break;
        }
    }
    return out;
}
static int put_out(char* b, size_t n, const std::string& s) {
    if (b && n) { size_t k = s.size() < n - 1 ? s.size() : n - 1; memcpy(b, s.data(), k); b[k] = 0; }
    return (int)s.size();
}
// v* functions: the library passes its own System V va_list
extern "C" SYSV int sh_vsnprintf(char* b, size_t n, const char* f, sysv_va* va) { return put_out(b, n, sysv_format(f, va)); }
extern "C" SYSV int sh___vsnprintf_chk(char* b, size_t n, int, size_t, const char* f, sysv_va* va) { return put_out(b, n, sysv_format(f, va)); }
extern "C" SYSV int sh___vsprintf_chk(char* b, int, size_t sl, const char* f, sysv_va* va) { return put_out(b, sl, sysv_format(f, va)); }
extern "C" SYSV int sh_vprintf(const char* f, sysv_va* va) { std::string s = sysv_format(f, va); std_write(1, s.data(), s.size()); return (int)s.size(); }
extern "C" SYSV int sh_vfprintf(void* fp, const char* f, sysv_va* va) {
    std::string s = sysv_format(f, va); int w;
    if (is_std(fp, &w)) std_write(w, s.data(), s.size()); else fwrite(s.data(), 1, s.size(), (FILE*)fp);
    return (int)s.size();
}
extern "C" SYSV int sh_vasprintf(char** out, const char* f, sysv_va* va) { std::string s = sysv_format(f, va); *out = my_strdup(s.c_str()); return (int)s.size(); }
static int scan_call(const char* str, const std::string& f, std::vector<void*>& p) {
    p.resize(16, nullptr);
    return sscanf(str, f.c_str(), p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]);
}
static int sysv_vsscanf(const char* str, const char* fmt, sysv_va* va) {
    std::string f; std::vector<void*> ptrs;
    for (const char* p = fmt; *p; ++p) {
        if (*p != '%') { f += *p; continue; }
        f += *p++;
        if (*p == '%') { f += '%'; continue; }
        bool suppress = false;
        if (*p == '*') { suppress = true; f += *p++; }
        while (*p >= '0' && *p <= '9') f += *p++;
        if (*p == 'h') { f += *p++; if (*p == 'h') f += *p++; }
        else if (*p == 'l') { ++p; if (*p == 'l') ++p; if (strchr("diuoxXn", *p)) f += "ll"; else f += "l"; }
        else if (*p == 'z' || *p == 'j' || *p == 't' || *p == 'q') { ++p; f += "ll"; }
        else if (*p == 'L') { f += *p++; }
        if (*p == '[') { while (*p && *p != ']') f += *p++; if (*p) f += *p; }
        else if (*p) f += *p;
        if (!*p) break;
        if (!suppress) ptrs.push_back((void*)va_gp(va));
    }
    if (ptrs.size() > 16) { slog("vsscanf: more than 16 conversions"); return -1; }
    return scan_call(str, f, ptrs);
}
extern "C" SYSV int sh_vsscanf(const char* s, const char* f, sysv_va* va) { return sysv_vsscanf(s, f, va); }
extern "C" SYSV int sh___android_log_vprint(int prio, const char* tag, const char* f, sysv_va* va) {
    std::string s = sysv_format(f, va);
    slog("[alog %d/%s] %s", prio, tag ? tag : "", s.c_str());
    return (int)s.size();
}
extern "C" SYSV int sh___android_log_write(int prio, const char* tag, const char* t) { slog("[alog %d/%s] %s", prio, tag ? tag : "", t ? t : ""); return 0; }
extern "C" SYSV void sh_openlog(const char*, int, int) {}
extern "C" SYSV void sh_closelog() {}

// handlers behind the variadic assembly stubs: (gp regs, va_list after fixed args)
extern "C" SYSV long long vh_printf(uint64_t* gp, sysv_va* va) { std::string s = sysv_format((const char*)gp[0], va); std_write(1, s.data(), s.size()); return (long long)s.size(); }
extern "C" SYSV long long vh_fprintf(uint64_t* gp, sysv_va* va) { return sh_vfprintf((void*)gp[0], (const char*)gp[1], va); }
extern "C" SYSV long long vh_snprintf(uint64_t* gp, sysv_va* va) { return put_out((char*)gp[0], (size_t)gp[1], sysv_format((const char*)gp[2], va)); }
extern "C" SYSV long long vh_sscanf(uint64_t* gp, sysv_va* va) { return sysv_vsscanf((const char*)gp[0], (const char*)gp[1], va); }
extern "C" SYSV long long vh_swprintf(uint64_t* gp, sysv_va* va) {
    wchar4* out = (wchar4*)gp[0]; size_t n = (size_t)gp[1];
    std::string f = narrow4((const wchar4*)gp[2]); std::string s = sysv_format(f.c_str(), va);
    if (n == 0) return -1;
    size_t k = s.size() < n - 1 ? s.size() : n - 1;
    for (size_t i = 0; i < k; ++i) out[i] = (unsigned char)s[i];
    out[k] = 0;
    return s.size() < n ? (long long)s.size() : -1;
}
extern "C" SYSV long long vh_syslog(uint64_t* gp, sysv_va* va) { std::string s = sysv_format((const char*)gp[1], va); slog("[syslog %d] %s", (int)gp[0], s.c_str()); return 0; }
extern "C" SYSV long long vh_open(uint64_t* gp, sysv_va* va) { int flags = (int)gp[1]; int mode = (flags & 0100) ? (int)va_gp(va) : 0; return do_open((const char*)gp[0], flags, mode); }
extern "C" SYSV long long vh_ioctl(uint64_t* gp, sysv_va*) { slog("ioctl(%d, 0x%llx): unsupported", (int)gp[0], (unsigned long long)gp[1]); t_errno = 25; return -1; }
extern "C" SYSV long long vh_syscall(uint64_t* gp, sysv_va*) {
    long long n = (long long)gp[0];
    if (n == 186) return GetCurrentThreadId();   // gettid
    slog("syscall(%lld): unsupported", n); t_errno = 38; return -1;
}
extern "C" SYSV long long vh_prctl(uint64_t* gp, sysv_va*) { slog("prctl(%d)", (int)gp[0]); return 0; }
extern "C" SYSV long long vh_android_log_print(uint64_t* gp, sysv_va* va) {
    std::string s = sysv_format((const char*)gp[2], va);
    slog("[alog %d/%s] %s", (int)gp[0], gp[1] ? (const char*)gp[1] : "", s.c_str());
    return (long long)s.size();
}
extern "C" SYSV long long vs_printf(); extern "C" SYSV long long vs_fprintf(); extern "C" SYSV long long vs_snprintf();
extern "C" SYSV long long vs_sscanf(); extern "C" SYSV long long vs_swprintf(); extern "C" SYSV long long vs_syslog();
extern "C" SYSV long long vs_open(); extern "C" SYSV long long vs_ioctl(); extern "C" SYSV long long vs_syscall();
extern "C" SYSV long long vs_prctl(); extern "C" SYSV long long vs_android_log_print();
extern "C" SYSV long long vs_setjmp(); extern "C" SYSV long long vs_longjmp();

// ------------------------------------------------------ dynamic loading
struct dl_phdr_info64 { uint64_t addr; const char* name; const void* phdr; uint16_t phnum; uint64_t adds, subs; size_t tls_modid; void* tls_data; };
extern "C" SYSV int sh_dl_iterate_phdr(int (SYSV* cb)(dl_phdr_info64*, size_t, void*), void* data) {
    TR();
    dl_phdr_info64 info{}; info.addr = (uint64_t)g_image.base; info.name = "liborigingame.so";
    info.phdr = g_image.phdr; info.phnum = g_image.phnum; info.adds = 1;
    return cb(&info, sizeof info, data);
}
extern "C" SYSV void* sh_dlopen(const char* n, int) { slog("dlopen(%s) -> NULL (not provided)", n ? n : "(self)"); return nullptr; }
extern "C" SYSV void* sh_dlsym(void*, const char* n) { slog("dlsym(%s) -> NULL", n); return nullptr; }
extern "C" SYSV int sh_dlclose(void*) { return 0; }

// --------------------------------------------------------------- OpenSL
static char g_sl_dummy[5][16];
static const void* SL_IID_ENGINE_v = g_sl_dummy[0];
static const void* SL_IID_PLAY_v = g_sl_dummy[1];
static const void* SL_IID_VOLUME_v = g_sl_dummy[2];
static const void* SL_IID_PITCH_v = g_sl_dummy[3];
static const void* SL_IID_ABQ_v = g_sl_dummy[4];
// Silent OpenSL ES (G3): objects and interfaces succeed, buffers are accepted and dropped.
// Needed because SoundEngineOpenSL does not check slCreateEngine's result. No audio output.
typedef unsigned SLres;
struct SlItf; struct SlObj;
struct SlItf { const void* vtbl; SlObj* owner; };
struct SlObj { int kind; SlItf obj, eng, play, bq, vol, pitch; unsigned play_state = 1; int pitch_v = 1000; short vol_v = 0; unsigned mute = 0; };
static std::atomic<long long> g_sl_enqueued{0}, g_sl_objects{0};
static SlObj* sl_of(void* self) { return ((SlItf*)self)->owner; }
extern "C" SYSV SLres sl_ok() { return 0; }
extern "C" SYSV SLres sl_obj_realize(void*, unsigned) { return 0; }
extern "C" SYSV SLres sl_obj_getstate(void*, unsigned* s) { if (s) *s = 2; return 0; }   // REALIZED
extern "C" SYSV SLres sl_obj_getitf(void* self, const void* iid, void** out) {
    SlObj* o = sl_of(self); SlItf* r = nullptr;
    if (iid == SL_IID_ENGINE_v && o->kind == 0) r = &o->eng;
    else if (o->kind == 2 && iid == SL_IID_PLAY_v) r = &o->play;
    else if (o->kind == 2 && iid == SL_IID_ABQ_v) r = &o->bq;
    else if (o->kind == 2 && iid == SL_IID_VOLUME_v) r = &o->vol;
    else if (o->kind == 2 && iid == SL_IID_PITCH_v) r = &o->pitch;
    if (out) *out = r ? (void*)r : nullptr;
    if (!r) { slog("OpenSL GetInterface(kind %d, unknown iid %p) -> unsupported", o->kind, iid); return 0x0C; }
    return 0;
}
extern "C" SYSV void sl_obj_destroy(void* self) { (void)self; }   // leaked on purpose: the spike never reuses them
static void* g_sl_obj_vt[10] = {(void*)sl_obj_realize, (void*)sl_obj_realize, (void*)sl_obj_getstate, (void*)sl_obj_getitf,
                                (void*)sl_ok, (void*)sl_ok, (void*)sl_obj_destroy, (void*)sl_ok, (void*)sl_ok, (void*)sl_ok};
static SlObj* sl_new(int kind);
extern "C" SYSV SLres sl_eng_player(void*, void** out, const void*, const void*, unsigned, const void*, const void*) {
    SlObj* o = sl_new(2); if (out) *out = &o->obj; return 0;
}
extern "C" SYSV SLres sl_eng_mix(void*, void** out, unsigned, const void*, const void*) { SlObj* o = sl_new(1); if (out) *out = &o->obj; return 0; }
extern "C" SYSV SLres sl_unsupported() { return 0x0C; }
static void* g_sl_eng_vt[15] = {(void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_eng_player, (void*)sl_unsupported, (void*)sl_unsupported,
                                (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_eng_mix, (void*)sl_unsupported, (void*)sl_unsupported,
                                (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported, (void*)sl_unsupported};
extern "C" SYSV SLres sl_play_set(void* s, unsigned st) { sl_of(s)->play_state = st; return 0; }
extern "C" SYSV SLres sl_play_get(void* s, unsigned* st) { if (st) *st = sl_of(s)->play_state; return 0; }
extern "C" SYSV SLres sl_get_u32_zero(void*, unsigned* v) { if (v) *v = 0; return 0; }
static void* g_sl_play_vt[12] = {(void*)sl_play_set, (void*)sl_play_get, (void*)sl_get_u32_zero, (void*)sl_get_u32_zero, (void*)sl_ok, (void*)sl_ok,
                                 (void*)sl_get_u32_zero, (void*)sl_ok, (void*)sl_ok, (void*)sl_get_u32_zero, (void*)sl_ok, (void*)sl_get_u32_zero};
extern "C" SYSV SLres sl_bq_enqueue(void*, const void*, unsigned) { g_sl_enqueued++; return 0; }
extern "C" SYSV SLres sl_bq_state(void*, unsigned* st) { if (st) { st[0] = 0; st[1] = 0; } return 0; }   // queue always empty
static void* g_sl_bq_vt[4] = {(void*)sl_bq_enqueue, (void*)sl_ok, (void*)sl_bq_state, (void*)sl_ok};
extern "C" SYSV SLres sl_vol_set(void* s, short v) { sl_of(s)->vol_v = v; return 0; }
extern "C" SYSV SLres sl_vol_get(void* s, short* v) { if (v) *v = sl_of(s)->vol_v; return 0; }
extern "C" SYSV SLres sl_vol_max(void*, short* v) { if (v) *v = 0; return 0; }
extern "C" SYSV SLres sl_vol_setmute(void* s, unsigned m) { sl_of(s)->mute = m; return 0; }
extern "C" SYSV SLres sl_vol_getmute(void* s, unsigned* m) { if (m) *m = sl_of(s)->mute; return 0; }
extern "C" SYSV SLres sl_vol_getpos(void*, short* v) { if (v) *v = 0; return 0; }
static void* g_sl_vol_vt[9] = {(void*)sl_vol_set, (void*)sl_vol_get, (void*)sl_vol_max, (void*)sl_vol_setmute, (void*)sl_vol_getmute,
                               (void*)sl_ok, (void*)sl_vol_getmute, (void*)sl_ok, (void*)sl_vol_getpos};
extern "C" SYSV SLres sl_pitch_set(void* s, int p) { sl_of(s)->pitch_v = p; return 0; }
extern "C" SYSV SLres sl_pitch_get(void* s, int* p) { if (p) *p = sl_of(s)->pitch_v; return 0; }
extern "C" SYSV SLres sl_pitch_caps(void*, int* mn, int* mx) { if (mn) *mn = 500; if (mx) *mx = 2000; return 0; }
static void* g_sl_pitch_vt[3] = {(void*)sl_pitch_set, (void*)sl_pitch_get, (void*)sl_pitch_caps};
static SlObj* sl_new(int kind) {
    SlObj* o = new SlObj; o->kind = kind;
    o->obj = {g_sl_obj_vt, o}; o->eng = {g_sl_eng_vt, o}; o->play = {g_sl_play_vt, o}; o->bq = {g_sl_bq_vt, o};
    o->vol = {g_sl_vol_vt, o}; o->pitch = {g_sl_pitch_vt, o};
    long long n = ++g_sl_objects; if (n <= 4 || n % 50 == 0) slog("OpenSL (silent): object kind %d created (#%lld)", kind, n);
    return o;
}
long long sl_enqueued_buffers() { return g_sl_enqueued.load(); }
extern "C" SYSV unsigned sh_slCreateEngine(void** eng, unsigned, const void*, unsigned, const void*, const void*) {
    slog("slCreateEngine -> silent engine (no audio output in the spike)");
    SlObj* o = sl_new(0); if (eng) *eng = &o->obj; return 0;
}

// -------------------------------------------------------------------- JNI
enum JKind { J_CLASS, J_METHOD, J_FIELD, J_STRING, J_OBJECT };
struct JObj { JKind kind; std::string name, sig, cls, s; };
static std::mutex g_jmx;
static JObj* jnew(JKind k, std::string n = "", std::string sig = "", std::string cls = "") {
    std::lock_guard<std::mutex> lk(g_jmx); return new JObj{k, n, sig, cls, ""};
}
static void* g_jni_table[240];
static void* g_vm_table[8];
struct FnHolder { void** functions; };
static FnHolder g_env = {g_jni_table};
static FnHolder g_vm = {g_vm_table};
static JObj* g_activity_obj = nullptr;
void* jni_env() { return &g_env; }
void* jni_make_vm() { return &g_vm; }
void* jni_activity_object() { if (!g_activity_obj) g_activity_obj = jnew(J_OBJECT, "activity"); return g_activity_obj; }

static const char* jtype_names[10] = {"Object", "Boolean", "Byte", "Char", "Short", "Int", "Long", "Float", "Double", "Void"};
static std::string jni_name(int i) {
    static const std::unordered_map<int, const char*> fixed = {
        {4, "GetVersion"}, {5, "DefineClass"}, {6, "FindClass"}, {7, "FromReflectedMethod"}, {8, "FromReflectedField"},
        {9, "ToReflectedMethod"}, {10, "GetSuperclass"}, {11, "IsAssignableFrom"}, {12, "ToReflectedField"}, {13, "Throw"},
        {14, "ThrowNew"}, {15, "ExceptionOccurred"}, {16, "ExceptionDescribe"}, {17, "ExceptionClear"}, {18, "FatalError"},
        {19, "PushLocalFrame"}, {20, "PopLocalFrame"}, {21, "NewGlobalRef"}, {22, "DeleteGlobalRef"}, {23, "DeleteLocalRef"},
        {24, "IsSameObject"}, {25, "NewLocalRef"}, {26, "EnsureLocalCapacity"}, {27, "AllocObject"}, {28, "NewObject"},
        {29, "NewObjectV"}, {30, "NewObjectA"}, {31, "GetObjectClass"}, {32, "IsInstanceOf"}, {33, "GetMethodID"},
        {94, "GetFieldID"}, {113, "GetStaticMethodID"}, {144, "GetStaticFieldID"}, {163, "NewString"}, {164, "GetStringLength"},
        {165, "GetStringChars"}, {166, "ReleaseStringChars"}, {167, "NewStringUTF"}, {168, "GetStringUTFLength"},
        {169, "GetStringUTFChars"}, {170, "ReleaseStringUTFChars"}, {171, "GetArrayLength"}, {172, "NewObjectArray"},
        {173, "GetObjectArrayElement"}, {174, "SetObjectArrayElement"}, {215, "RegisterNatives"}, {216, "UnregisterNatives"},
        {217, "MonitorEnter"}, {218, "MonitorExit"}, {219, "GetJavaVM"}, {220, "GetStringRegion"}, {221, "GetStringUTFRegion"},
        {222, "GetPrimitiveArrayCritical"}, {223, "ReleasePrimitiveArrayCritical"}, {226, "NewWeakGlobalRef"},
        {227, "DeleteWeakGlobalRef"}, {228, "ExceptionCheck"}, {229, "NewDirectByteBuffer"}, {230, "GetDirectBufferAddress"},
        {231, "GetDirectBufferCapacity"}, {232, "GetObjectRefType"}};
    auto it = fixed.find(i); if (it != fixed.end()) return it->second;
    static const char* forms[3] = {"", "V", "A"};
    if (i >= 34 && i <= 63) return std::string("Call") + jtype_names[(i - 34) / 3] + "Method" + forms[(i - 34) % 3];
    if (i >= 64 && i <= 93) return std::string("CallNonvirtual") + jtype_names[(i - 64) / 3] + "Method" + forms[(i - 64) % 3];
    if (i >= 114 && i <= 143) return std::string("CallStatic") + jtype_names[(i - 114) / 3] + "Method" + forms[(i - 114) % 3];
    if (i >= 95 && i <= 103) return std::string("Get") + jtype_names[i - 95] + "Field";
    if (i >= 104 && i <= 112) return std::string("Set") + jtype_names[i - 104] + "Field";
    if (i >= 145 && i <= 153) return std::string("GetStatic") + jtype_names[i - 145] + "Field";
    if (i >= 154 && i <= 162) return std::string("SetStatic") + jtype_names[i - 154] + "Field";
    return "JNI#" + std::to_string(i);
}
extern "C" SYSV uint64_t jni_default(uint32_t idx) { slog("JNI %s (index %u): default stub, returns 0", jni_name(idx).c_str(), idx); return 0; }
extern "C" SYSV int j_GetVersion(void*) { return 0x00010006; }
extern "C" SYSV void* j_FindClass(void*, const char* n) { slog("JNI FindClass(%s)", n); return jnew(J_CLASS, n); }
extern "C" SYSV void* j_zero_obj(void*) { return nullptr; }
extern "C" SYSV void j_nop(void*) {}
extern "C" SYSV int j_zero_int(void*) { return 0; }
extern "C" SYSV void* j_ref_same(void*, void* o) { return o; }
extern "C" SYSV void j_ref_delete(void*, void*) {}
extern "C" SYSV void* j_PopLocalFrame(void*, void* r) { return r; }
extern "C" SYSV void* j_GetObjectClass(void*, JObj* o) { return jnew(J_CLASS, o ? ("class-of:" + o->name) : "class-of:null"); }
extern "C" SYSV void* j_GetMethodID(void*, JObj* c, const char* n, const char* s) {
    std::string cls = c ? c->name : "?";
    slog("JNI GetMethodID %s.%s %s", cls.c_str(), n, s);
    return jnew(J_METHOD, n, s, cls);
}
extern "C" SYSV void* j_GetFieldID(void*, JObj* c, const char* n, const char* s) { slog("JNI GetFieldID %s.%s %s", c ? c->name.c_str() : "?", n, s); return jnew(J_FIELD, n, s, c ? c->name : ""); }
extern "C" SYSV void* j_NewStringUTF(void*, const char* s) { JObj* o = jnew(J_STRING, "string"); o->s = s ? s : ""; return o; }
extern "C" SYSV const char* j_GetStringUTFChars(void*, JObj* o, uint8_t* isCopy) { if (isCopy) *isCopy = 0; return (o && o->kind == J_STRING) ? o->s.c_str() : ""; }
extern "C" SYSV int j_GetStringUTFLength(void*, JObj* o) { return (o && o->kind == J_STRING) ? (int)o->s.size() : 0; }
extern "C" SYSV void j_ReleaseStringUTFChars(void*, void*, const char*) {}
extern "C" SYSV void j_GetStringUTFRegion(void*, JObj* o, int st, int len, char* buf) { std::string s = (o && o->kind == J_STRING) ? o->s : ""; memcpy(buf, s.data() + st, len); buf[len] = 0; }
extern "C" SYSV int j_GetJavaVM(void*, void** vm) { *vm = &g_vm; return 0; }
extern "C" SYSV int j_RegisterNatives(void*, JObj* c, void*, int n) { slog("JNI RegisterNatives(%s, %d)", c ? c->name.c_str() : "?", n); return 0; }
extern "C" SYSV void* j_NewObject(void*, JObj* c, JObj* m) { slog("JNI NewObject %s via %s", c ? c->name.c_str() : "?", m ? m->name.c_str() : "?"); return jnew(J_OBJECT, c ? "new:" + c->name : "new"); }
extern "C" SYSV int j_GetObjectRefType(void*, void*) { return 1; }
// Method calls: one handler per return type, used for the instance and static
// forms (variadic, V and A all have env, obj/class, methodID first).
static std::string mname(JObj* m) { return m ? (m->cls + "." + m->name + " " + m->sig) : std::string("(null method)"); }
static std::string java_string_for(JObj* m) {
    std::string n = m ? m->name : "";
    // Package identity from the owner's package metadata (docs/01_source_file_manifest.md:3).
    if (n == "getAppVersion") return "1.04.10";
    if (n == "getAppId") return "com.foursakenmedia.noblemen";
    if (n == "getAppName") return "Noblemen: 1896";
    // OBB locations: virtual read-only ranges of the user's own APK (see vobb_register).
    if (n == "getMainObb") return "/vobb/main.obb";
    if (n == "getPatchObb") return "/vobb/patch.obb";
    std::string lower = n; std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.find("path") != std::string::npos || lower.find("dir") != std::string::npos || lower.find("location") != std::string::npos)
        return g_run_dir;
    return "";
}
extern "C" SYSV void* j_CallObject(void*, void*, JObj* m) {
    if (m && m->sig.size() && m->sig.substr(m->sig.find(')') + 1) == "Ljava/lang/String;") {
        JObj* o = jnew(J_STRING, "string"); o->s = java_string_for(m);
        slog("JNI call %s -> \"%s\"", mname(m).c_str(), o->s.c_str());
        return o;
    }
    slog("JNI call %s -> dummy object", mname(m).c_str());
    return jnew(J_OBJECT, m ? "ret:" + m->name : "ret");
}
extern "C" SYSV uint8_t j_CallBoolean(void*, void*, JObj* m) { slog("JNI call %s -> false", mname(m).c_str()); return 0; }
extern "C" SYSV int j_CallInt(void*, void*, JObj* m) { slog("JNI call %s -> 0", mname(m).c_str()); return 0; }
extern "C" SYSV long long j_CallLong(void*, void*, JObj* m) { slog("JNI call %s -> 0", mname(m).c_str()); return 0; }
extern "C" SYSV float j_CallFloat(void*, void*, JObj* m) {
    float v = (m && m->name == "getDiagonalInches") ? 5.0f : 0.0f;
    slog("JNI call %s -> %g", mname(m).c_str(), v); return v;
}
extern "C" SYSV double j_CallDouble(void*, void*, JObj* m) { slog("JNI call %s -> 0", mname(m).c_str()); return 0; }
uint64_t (*g_find_sym)(const char*) = nullptr;
// Native Win32 text-input dialog for OriginNativeActivity.showKeyboard(title, message, hint, existing, maxNumChars, handle).
// In --no-dialog / --audio-null mode, keeps the non-blocking stub (Enter=OK, Esc=Cancel) so automated tests never hang.
static std::mutex g_kb_mx;
static bool g_kb_open = false;
static bool g_kb_suppress_dialog = false;
static std::string g_kb_existing;
static int g_kb_handle = 0;
void shims_set_suppress_input_dialog(bool on) { g_kb_suppress_dialog = on; }
HWND platform_hwnd();

static std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
static std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
struct KbDlgState {
    HWND edit = nullptr;
    int done = 0;   // 0=open, 1=OK, 2=Cancel
    std::wstring result;
};
static LRESULT CALLBACK kb_dlg_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    KbDlgState* st = (KbDlgState*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW* cs = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return 0;
    }
    case WM_COMMAND:
        if (!st) break;
        if (LOWORD(wp) == IDOK) {
            int len = GetWindowTextLengthW(st->edit);
            std::wstring buf(len + 1, L'\0');
            GetWindowTextW(st->edit, &buf[0], len + 1);
            buf.resize(len);
            st->result = buf;
            st->done = 1;
            return 0;
        }
        if (LOWORD(wp) == IDCANCEL) {
            st->result.clear();
            st->done = 2;
            return 0;
        }
        break;
    case WM_CLOSE:
        if (st) { st->result.clear(); st->done = 2; }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
static bool show_win32_text_dialog(const std::string& title, const std::string& message, const std::string& existing, int max_chars, std::string& out_text) {
    static bool s_reg = false;
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    if (!s_reg) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = kb_dlg_proc;
        wc.hInstance = hinst;
        wc.lpszClassName = L"NoblePortTextDlg";
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        RegisterClassW(&wc);
        s_reg = true;
    }
    HWND owner = platform_hwnd();
    const int dw = 380, dh = message.empty() ? 140 : 165;
    int px = CW_USEDEFAULT, py = CW_USEDEFAULT;
    if (owner && IsWindow(owner)) {
        RECT r{}; GetWindowRect(owner, &r);
        px = r.left + ((r.right - r.left) - dw) / 2;
        py = r.top + ((r.bottom - r.top) - dh) / 2;
    }
    KbDlgState st;
    std::wstring wtitle = utf8_to_wide(title.empty() ? "Noble Port" : title);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"NoblePortTextDlg", wtitle.c_str(),
                               WS_POPUP | WS_CAPTION | WS_SYSMENU, px, py, dw, dh, owner, nullptr, hinst, &st);
    if (!dlg) return false;
    HFONT font = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    int y = 14;
    if (!message.empty()) {
        std::wstring wmsg = utf8_to_wide(message);
        HWND lbl = CreateWindowExW(0, L"STATIC", wmsg.c_str(), WS_CHILD | WS_VISIBLE, 16, y, dw - 40, 22, dlg, nullptr, hinst, nullptr);
        if (font) SendMessageW(lbl, WM_SETFONT, (WPARAM)font, TRUE);
        y += 26;
    }
    std::wstring wex = utf8_to_wide(existing);
    st.edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", wex.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                              16, y, dw - 40, 28, dlg, (HMENU)101, hinst, nullptr);
    if (font) SendMessageW(st.edit, WM_SETFONT, (WPARAM)font, TRUE);
    if (max_chars > 0) SendMessageW(st.edit, EM_LIMITTEXT, (WPARAM)max_chars, 0);
    y += 40;
    HWND okb = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                               dw - 200, y, 82, 28, dlg, (HMENU)IDOK, hinst, nullptr);
    HWND ccb = CreateWindowExW(0, L"BUTTON", L"Cancelar", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                               dw - 108, y, 82, 28, dlg, (HMENU)IDCANCEL, hinst, nullptr);
    if (font) { SendMessageW(okb, WM_SETFONT, (WPARAM)font, TRUE); SendMessageW(ccb, WM_SETFONT, (WPARAM)font, TRUE); }
    if (owner && IsWindow(owner)) EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOW);
    UpdateWindow(dlg);
    SetFocus(st.edit);
    SendMessageW(st.edit, EM_SETSEL, 0, -1);
    MSG m;
    while (!st.done && GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN) {
            if (m.wParam == VK_RETURN) { SendMessageW(dlg, WM_COMMAND, IDOK, 0); continue; }
            if (m.wParam == VK_ESCAPE) { SendMessageW(dlg, WM_COMMAND, IDCANCEL, 0); continue; }
        }
        if (!IsDialogMessageW(dlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (owner && IsWindow(owner)) { EnableWindow(owner, TRUE); SetForegroundWindow(owner); }
    DestroyWindow(dlg);
    if (font) DeleteObject(font);
    if (st.done == 1) { out_text = wide_to_utf8(st.result); return true; }
    out_text.clear();
    return false;
}

#ifdef G122C
bool java_keyboard_open() { std::lock_guard<std::mutex> lk(g_kb_mx); return g_kb_open; }
#endif
bool java_keyboard_key(int vk) {
    std::string text; int handle;
    {
        std::lock_guard<std::mutex> lk(g_kb_mx);
        if (!g_kb_open || (vk != 0x0D && vk != 0x1B)) return false;
        g_kb_open = false; text = vk == 0x0D ? g_kb_existing : std::string(); handle = g_kb_handle;
    }
    uint64_t f = g_find_sym ? g_find_sym("Java_com_foursakenmedia_OriginJNIFunctions_originReceiveInputText") : 0;
    slog("  fake Java: text dialog %s -> originReceiveInputText(\"%s\", %d)", vk == 0x0D ? "OK" : "Cancel", text.c_str(), handle);
    if (f) ((SYSV void (*)(void*, void*, void*, int))f)(jni_env(), jni_activity_object(), j_NewStringUTF(nullptr, text.c_str()), handle);
    return true;
}
static const char* jstr(uint64_t o) { JObj* j = (JObj*)o; return (j && j->kind == J_STRING) ? j->s.c_str() : ""; }
static void void_call_args(void* env, JObj* m, const uint64_t* a) {
    if (m && m->name == "showKeyboard") {
        std::string title = jstr(a[0]), msg = jstr(a[1]), hint = jstr(a[2]), existing = jstr(a[3]);
        int max_chars = (int)a[4], handle = (int)a[5];
        if (g_kb_suppress_dialog) {
            std::lock_guard<std::mutex> lk(g_kb_mx);
            g_kb_open = true; g_kb_existing = existing; g_kb_handle = handle;
            slog("  fake Java: text dialog shown title=\"%s\" message=\"%s\" hint=\"%s\" existing=\"%s\" max=%d handle=%d (suppressed; Enter=OK, Esc=Cancel)",
                 title.c_str(), msg.c_str(), hint.c_str(), existing.c_str(), max_chars, handle);
        } else {
            slog("  Win32 text dialog opened title=\"%s\" existing=\"%s\" max=%d handle=%d",
                 title.c_str(), existing.c_str(), max_chars, handle);
            std::string out_text;
            bool ok = show_win32_text_dialog(title, msg, existing, max_chars, out_text);
            uint64_t f = g_find_sym ? g_find_sym("Java_com_foursakenmedia_OriginJNIFunctions_originReceiveInputText") : 0;
            slog("  Win32 text dialog %s -> originReceiveInputText(\"%s\", %d)", ok ? "OK" : "Cancel", out_text.c_str(), handle);
            if (f) ((SYSV void (*)(void*, void*, void*, int))f)(jni_env(), jni_activity_object(), j_NewStringUTF(nullptr, out_text.c_str()), handle);
        }
    }
    (void)env;
}
extern "C" SYSV void j_CallVoid(void* env, void*, JObj* m);
extern "C" SYSV void j_CallVoidVar(void* env, void* o, JObj* m, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5) {
    uint64_t a[6] = {a0, a1, a2, a3, a4, a5}; j_CallVoid(env, o, m); void_call_args(env, m, a);
}
extern "C" SYSV void j_CallVoidV(void* env, void* o, JObj* m, sysv_va* va) {
    uint64_t a[6] = {0}; if (m && m->name == "showKeyboard") for (int i = 0; i < 6; ++i) a[i] = va_gp(va);
    j_CallVoid(env, o, m); void_call_args(env, m, a);
}
extern "C" SYSV void j_CallVoidA(void* env, void* o, JObj* m, const uint64_t* jv) {
    uint64_t a[6] = {0}; if (m && m->name == "showKeyboard" && jv) for (int i = 0; i < 6; ++i) a[i] = jv[i];
    j_CallVoid(env, o, m); void_call_args(env, m, a);
}
extern "C" SYSV void j_CallVoid(void* env, void*, JObj* m) {
    slog("JNI call %s (void)", mname(m).c_str());
    if (m && m->name == "doBootUpOrientationSelection" && g_find_sym) {
        // Mirrors OriginNativeActivity.doBootUpOrientationSelection() in base.apk (smali):
        // allowed = 6 (AppVars: landscape yes, portrait no); pref = loadOrientationPreference() = -1 on first boot;
        // then calls back the native originGetBootUpOrientationAppPreference(pref, allowed).
        uint64_t f = g_find_sym("Java_com_foursakenmedia_OriginJNIFunctions_originGetBootUpOrientationAppPreference");
        slog("  fake Java: calling native originGetBootUpOrientationAppPreference(-1, 6)");
        int r = ((SYSV int (*)(void*, void*, int, int))f)(env, jni_activity_object(), -1, 6);
        slog("  fake Java: native returned %d (Java would pass it to setAllowedOrientations)", r);
    }
#ifdef G92
    if (m && m->name == "requestProducts" && g_find_sym) {
        // G9.2 (option A): mirrors the Java billing plugin without the Google Play billing service
        // (FMBilling$1.onBillingServiceDisconnected / the error branch of FMBilling$4.onSkuDetailsResponse in base.apk):
        // no product is reported and originOnRequestedProductsInfoChanged(false) is sent once, from another thread, like
        // the billing callback. The native side only queues a store event under its ThreadLock (IStore 0xb44070).
        uint64_t f = g_find_sym("Java_com_foursakenmedia_OriginJNIFunctions_originOnRequestedProductsInfoChanged");
        static std::atomic<int> s_req{0}; int n = ++s_req;
        if (!f) slog("  fake Java G9.2: originOnRequestedProductsInfoChanged not found -> no answer (as before)");
        else {
            void* act = jni_activity_object();
            HANDLE h = CreateThread(nullptr, 0, [](LPVOID p) -> DWORD {
                auto* a = (uint64_t*)p; Sleep(50);
                slog("  fake Java G9.2: products request #%d -> no billing service -> originOnRequestedProductsInfoChanged(false)", (int)a[2]);
                ((SYSV void (*)(void*, void*, uint8_t))a[0])(jni_env(), (void*)a[1], 0);
                delete[] a; return 0; }, new uint64_t[3]{f, (uint64_t)act, (uint64_t)n}, 0, nullptr);
            if (h) CloseHandle(h);
        }
    }
#endif
}
extern "C" SYSV void* j_GetStaticObjectField(void*, JObj*, JObj* f) { slog("JNI GetStatic/ObjectField %s -> dummy", f ? f->name.c_str() : "?"); return jnew(J_OBJECT, f ? "field:" + f->name : "field"); }
// JavaVM
extern "C" SYSV int vm_zero(void*) { return 0; }
extern "C" SYSV int vm_GetEnv(void*, void** env, int ver) { slog("JavaVM GetEnv(0x%x)", ver); *env = &g_env; return 0; }
extern "C" SYSV int vm_Attach(void*, void** env, void*) { slog("JavaVM AttachCurrentThread"); *env = &g_env; return 0; }

static void jni_init() {
    for (int i = 0; i < 240; ++i) g_jni_table[i] = make_thunk((uint32_t)i, (void*)&jni_default);
    auto S = [](int i, void* f) { g_jni_table[i] = f; };
    S(4, (void*)&j_GetVersion); S(6, (void*)&j_FindClass);
    S(15, (void*)&j_zero_obj); S(16, (void*)&j_nop); S(17, (void*)&j_nop);
    S(19, (void*)&j_zero_int); S(20, (void*)&j_PopLocalFrame);
    S(21, (void*)&j_ref_same); S(22, (void*)&j_ref_delete); S(23, (void*)&j_ref_delete); S(25, (void*)&j_ref_same);
    S(26, (void*)&j_zero_int); S(28, (void*)&j_NewObject); S(29, (void*)&j_NewObject); S(30, (void*)&j_NewObject);
    S(31, (void*)&j_GetObjectClass); S(33, (void*)&j_GetMethodID); S(94, (void*)&j_GetFieldID); S(113, (void*)&j_GetMethodID);
    S(144, (void*)&j_GetFieldID); S(95, (void*)&j_GetStaticObjectField); S(145, (void*)&j_GetStaticObjectField);
    S(167, (void*)&j_NewStringUTF); S(168, (void*)&j_GetStringUTFLength); S(169, (void*)&j_GetStringUTFChars);
    S(170, (void*)&j_ReleaseStringUTFChars); S(221, (void*)&j_GetStringUTFRegion); S(164, (void*)&j_GetStringUTFLength);
    S(215, (void*)&j_RegisterNatives); S(219, (void*)&j_GetJavaVM); S(217, (void*)&j_zero_int); S(218, (void*)&j_zero_int);
    S(226, (void*)&j_ref_same); S(227, (void*)&j_ref_delete); S(228, (void*)&j_zero_int); S(232, (void*)&j_GetObjectRefType);
    void* calls[10] = {(void*)&j_CallObject, (void*)&j_CallBoolean, (void*)&j_CallInt, (void*)&j_CallInt, (void*)&j_CallInt,
                       (void*)&j_CallInt, (void*)&j_CallLong, (void*)&j_CallFloat, (void*)&j_CallDouble, (void*)&j_CallVoid};
    for (int t = 0; t < 10; ++t)
        for (int f = 0; f < 3; ++f) { S(34 + t * 3 + f, calls[t]); S(114 + t * 3 + f, calls[t]); }
    // void calls with argument access (instance 61-63, static 141-143: ..., V, A)
    S(61, (void*)&j_CallVoidVar); S(62, (void*)&j_CallVoidV); S(63, (void*)&j_CallVoidA);
    S(141, (void*)&j_CallVoidVar); S(142, (void*)&j_CallVoidV); S(143, (void*)&j_CallVoidA);
    for (int i = 0; i < 8; ++i) g_vm_table[i] = (void*)&vm_zero;
    g_vm_table[4] = (void*)&vm_Attach; g_vm_table[6] = (void*)&vm_GetEnv; g_vm_table[7] = (void*)&vm_Attach;
}

// -------------------------------------------------------- NDK (minimal)
struct MyAsset { FILE* f; long long size; };
extern "C" SYSV void* sh_AAssetManager_open(void*, const char* name, int mode) {
    std::string p = g_run_dir + "/assets/" + name;
    FILE* f = fopen(p.c_str(), "rb");
    slog("AAssetManager_open(%s, %d) -> %s", name, mode, f ? "ok" : "NULL (asset not provided)");
    if (!f) return nullptr;
    auto* a = new MyAsset{f, 0}; _fseeki64(f, 0, SEEK_END); a->size = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    return a;
}
extern "C" SYSV int sh_AAsset_read(MyAsset* a, void* b, size_t n) { return (int)fread(b, 1, n, a->f); }
extern "C" SYSV long long sh_AAsset_seek(MyAsset* a, long long o, int wh) { _fseeki64(a->f, o, wh); return _ftelli64(a->f); }
extern "C" SYSV long long sh_AAsset_getLength(MyAsset* a) { return a->size; }
extern "C" SYSV long long sh_AAsset_getRemainingLength(MyAsset* a) { return a->size - _ftelli64(a->f); }
extern "C" SYSV void sh_AAsset_close(MyAsset* a) { fclose(a->f); delete a; }
extern "C" SYSV void* sh_AConfiguration_new() { TR(); return sh_calloc(1, 256); }
extern "C" SYSV void sh_AConfiguration_fromAssetManager(void*, void*) { TR(); }
extern "C" SYSV void sh_AConfiguration_getLanguage(void*, char* o) { o[0] = 'e'; o[1] = 'n'; }
extern "C" SYSV void sh_AConfiguration_getCountry(void*, char* o) { o[0] = 'U'; o[1] = 'S'; }
struct LooperFd { int fd, ident, events; int (SYSV* cb)(int, int, void*); void* data; };
struct Looper { std::vector<LooperFd> fds; std::mutex mx; };
void looper_add(void* lp, int fd, int ident, void* cb, void* data) {
    Looper* l = (Looper*)lp; if (!l) return;
    std::lock_guard<std::mutex> lk(l->mx);
    l->fds.push_back({fd, ident, 1, (int (SYSV*)(int, int, void*))cb, data});
}
static thread_local Looper* t_looper = nullptr;
extern "C" SYSV void* sh_ALooper_prepare(int) { TR(); if (!t_looper) t_looper = new Looper; return t_looper; }
extern "C" SYSV void* sh_ALooper_forThread() { if (!t_looper) { t_looper = new Looper; slog("ALooper_forThread: created the looper this thread would have on Android"); } return t_looper; }
extern "C" SYSV void sh_ALooper_acquire(void*) {}
extern "C" SYSV int sh_ALooper_addFd(Looper* l, int fd, int ident, int ev, int (SYSV* cb)(int, int, void*), void* data) {
    slog("ALooper_addFd(fd=%d, ident=%d, looper=%p)", fd, ident, (void*)l); if (!l) l = t_looper ? t_looper : (t_looper = new Looper);
    { std::lock_guard<std::mutex> lk(l->mx); l->fds.push_back({fd, ident, ev, cb, data}); } return 1;
}
static std::atomic<long long> g_poll_count{0};
extern "C" SYSV int sh_ALooper_pollAll(int timeout, int* outFd, int* outEv, void** outData) {
    long long c = g_poll_count.fetch_add(1);
    if (c == 0) slog("first-call ALooper_pollAll(timeout=%d)", timeout);
    Looper* l = t_looper;
    DWORD start = GetTickCount();
    for (;;) {
        std::vector<LooperFd> snap; if (l) { std::lock_guard<std::mutex> lk(l->mx); snap = l->fds; }
        for (auto& e : snap) {
            HANDLE h = (HANDLE)_get_osfhandle(e.fd); DWORD avail = 0;
            if (h != INVALID_HANDLE_VALUE && PeekNamedPipe(h, nullptr, 0, nullptr, &avail, nullptr) && avail) {
                if (e.cb) { e.cb(e.fd, 1, e.data); continue; }
                if (outFd) *outFd = e.fd; if (outEv) *outEv = 1; if (outData) *outData = e.data;
                return e.ident;
            }
        }
        if (timeout == 0) return -3;
        if (timeout > 0 && (int)(GetTickCount() - start) >= timeout) return -3;
        Sleep(2);
    }
}
static char g_sensor_mgr[64], g_sensor_queue[64];
extern "C" SYSV void* sh_ASensorManager_getInstance() { TR(); return g_sensor_mgr; }
extern "C" SYSV void* sh_ASensorManager_getDefaultSensor(void*, int type) { slog("ASensorManager_getDefaultSensor(%d) -> NULL", type); return nullptr; }
extern "C" SYSV void* sh_ASensorManager_createEventQueue(void*, void*, int, void*, void*) { TR(); return g_sensor_queue; }
extern "C" SYSV int sh_ASensor_zero(void*, void*) { return 0; }
extern "C" SYSV long long sh_ASensorEventQueue_getEvents(void*, void*, size_t) { return 0; }

// --------------------------------------------------------------- registry
void register_shims(std::unordered_map<std::string, void*>& m) {
    jni_init();
#define R(n) m[#n] = (void*)&sh_##n
#define RA(n, f) m[n] = (void*)&f
    R(malloc); R(free); R(calloc); R(realloc); R(posix_memalign); R(munmap);
    R(memchr); R(memcmp); R(memcpy); R(memmove); R(memset); R(strcat); R(strchr); R(strcmp); R(strcpy); R(strlen);
    R(strncmp); R(strncpy); R(strpbrk); R(strrchr); R(strstr); R(strtok_r); R(strlcpy); R(strerror); R(strerror_r);
    R(strcoll_l); R(strxfrm_l); R(__memcpy_chk); R(__memmove_chk); R(__strcpy_chk); R(__strncpy_chk); R(__strncat_chk);
    R(__strlcpy_chk); R(__strlen_chk); R(__strchr_chk); R(__umask_chk);
    R(isalnum); R(isalpha); R(toupper); R(isdigit_l); R(islower_l); R(isupper_l); R(isxdigit_l); R(tolower_l); R(toupper_l);
    R(iswalpha_l); R(iswblank_l); R(iswcntrl_l); R(iswdigit_l); R(iswlower_l); R(iswprint_l); R(iswpunct_l); R(iswspace_l);
    R(iswupper_l); R(iswxdigit_l); R(towlower_l); R(towupper_l); R(towupper);
    R(atof); R(atoi); R(strtod); R(strtof); R(strtold); R(strtold_l); R(strtol); R(strtoll); R(strtoll_l); R(strtoul);
    R(strtoull); R(strtoull_l);
    R(wcslen); R(wmemchr); R(wmemcmp); R(wmemcpy); R(wmemmove); R(wmemset); R(wcscoll_l); R(wcsxfrm_l); R(wcstod); R(wcstof);
    R(wcstold); R(wcstol); R(wcstoll); R(wcstoul); R(wcstoull); R(__ctype_get_mb_cur_max); R(mbrtowc); R(mbrlen); R(mbtowc);
    R(mbsnrtowcs); R(mbsrtowcs); R(wcrtomb); R(wcsnrtombs); R(btowc); R(wctob);
    R(newlocale); R(uselocale); R(freelocale); R(localeconv); R(setlocale);
    R(sin); R(cos); R(tan); R(asin); R(acos); R(atan); R(atan2); R(exp); R(exp2); R(log); R(pow); R(ceil); R(round); R(ldexp);
    R(sincos); R(sinf); R(cosf); R(tanf); R(asinf); R(acosf); R(atanf); R(atan2f); R(exp2f); R(log10f); R(powf); R(roundf);
    R(cbrtf); R(sincosf);
    R(qsort); R(srand); R(rand); R(__cxa_atexit); R(__cxa_finalize); R(__stack_chk_fail); R(abort); R(exit);
    R(android_set_abort_message); R(getenv); R(sysconf); R(sched_yield); R(__errno);
    R(pthread_mutex_init); R(pthread_mutex_destroy); R(pthread_mutex_lock); R(pthread_mutex_trylock); R(pthread_mutex_unlock);
    R(pthread_mutexattr_init); R(pthread_mutexattr_destroy); R(pthread_mutexattr_settype); R(pthread_cond_init);
    R(pthread_cond_destroy); R(pthread_cond_signal); R(pthread_cond_broadcast); R(pthread_cond_wait); R(pthread_cond_timedwait);
    R(pthread_rwlock_rdlock); R(pthread_rwlock_wrlock); R(pthread_rwlock_unlock); R(pthread_once); R(pthread_key_create);
    R(pthread_key_delete); R(pthread_getspecific); R(pthread_setspecific); R(pthread_create); R(pthread_join); R(pthread_detach);
    R(pthread_self); R(pthread_equal); R(pthread_attr_init); R(pthread_attr_setdetachstate); R(pthread_setname_np);
    R(sem_init); R(sem_destroy); R(sem_post); R(sem_wait);
    R(clock_gettime); R(gettimeofday); R(nanosleep); R(usleep); R(time); R(localtime); R(gmtime); R(strftime); R(strftime_l);
    R(fopen); R(fdopen); R(fclose); R(fread); R(fwrite); R(fseek); R(fseeko); R(ftell); R(ftello); R(fflush); R(ferror);
    R(clearerr); R(rewind); R(fputc); R(fputs); R(puts); R(putchar); R(remove); R(rename); R(__open_2); R(read); R(__read_chk);
    R(write); R(close); R(pipe); R(stat); R(access); R(mkdir); R(realpath); R(opendir); R(readdir); R(closedir); R(flock);
    R(inotify_init); R(inotify_add_watch); R(select);
    R(socket); R(getaddrinfo); R(freeaddrinfo); R(inet_ntop); R(inet_pton);
    RA("connect", sh_neg1); RA("bind", sh_neg1); RA("send", sh_neg1); RA("recv", sh_neg1); RA("sendto", sh_neg1);
    RA("recvfrom", sh_neg1); RA("getsockname", sh_neg1); RA("setsockopt", sh_neg1);
    R(vsnprintf); R(__vsnprintf_chk); R(__vsprintf_chk); R(vprintf); R(vfprintf); R(vasprintf); R(vsscanf);
    R(__android_log_vprint); R(__android_log_write); R(openlog); R(closelog);
    RA("printf", vs_printf); RA("fprintf", vs_fprintf); RA("snprintf", vs_snprintf); RA("sscanf", vs_sscanf);
    RA("swprintf", vs_swprintf); RA("syslog", vs_syslog); RA("open", vs_open); RA("ioctl", vs_ioctl);
    RA("syscall", vs_syscall); RA("prctl", vs_prctl); RA("__android_log_print", vs_android_log_print);
    RA("setjmp", vs_setjmp); RA("longjmp", vs_longjmp);
    R(dl_iterate_phdr); R(dlopen); R(dlsym); R(dlclose);
    m["__sF"] = g_sF;
#ifdef G103A
    { extern void g103a_register_opensl(std::unordered_map<std::string, void*>&); g103a_register_opensl(m); }
#else
    R(slCreateEngine);
    m["SL_IID_ENGINE"] = &SL_IID_ENGINE_v; m["SL_IID_PLAY"] = &SL_IID_PLAY_v; m["SL_IID_VOLUME"] = &SL_IID_VOLUME_v;
    m["SL_IID_PITCH"] = &SL_IID_PITCH_v; m["SL_IID_ANDROIDSIMPLEBUFFERQUEUE"] = &SL_IID_ABQ_v;
#endif
    R(AAssetManager_open); R(AAsset_read); R(AAsset_seek); R(AAsset_getLength); R(AAsset_getRemainingLength); R(AAsset_close);
    R(AConfiguration_new); R(AConfiguration_fromAssetManager); R(AConfiguration_getLanguage); R(AConfiguration_getCountry);
    R(ALooper_prepare); R(ALooper_forThread); R(ALooper_acquire); R(ALooper_addFd); R(ALooper_pollAll);
    /* AInputQueue_*: registered by platform_init */
    R(ASensorManager_getInstance); R(ASensorManager_getDefaultSensor); R(ASensorManager_createEventQueue);
    RA("ASensorEventQueue_enableSensor", sh_ASensor_zero); RA("ASensorEventQueue_disableSensor", sh_ASensor_zero);
    RA("ASensorEventQueue_setEventRate", sh_ASensor_zero); R(ASensorEventQueue_getEvents);
#undef R
#undef RA
}
