// G14.1 - virtual patch.obb. The game looks for every resource first in patch.obb and then in main.obb
// (OriginReadFile::getNewFileHandle, only read in G14.0). The loader already serves both files, so it can give the game a
// patch.obb that also has the files of the mods: no address of the game is used here. Nothing of the game is written to disk.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include "shims.hpp"
#include "g141_assets.hpp"

namespace {

typedef std::vector<uint8_t> Bytes;
const uint64_t kMaxFile = 256ull << 20, kMaxTotal = 1ull << 30;

uint16_t r16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
uint32_t r32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t b32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
void w16(Bytes& b, uint32_t v) { b.push_back((uint8_t)v); b.push_back((uint8_t)(v >> 8)); }
void w32(Bytes& b, uint32_t v) { w16(b, v & 0xffff); w16(b, v >> 16); }
void wtag(Bytes& b, const char* t) { while (*t) b.push_back((uint8_t)*t++); }
bool ends(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && !s.compare(s.size() - n, n, e); }
std::string file_of(const std::string& p) { return p.substr(p.find_last_of('/') + 1); }
std::string lower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
std::vector<std::string> split(const std::string& s, const char* seps) {
    std::vector<std::string> v; size_t i = 0;
    while (i <= s.size()) {
        size_t e = s.find_first_of(seps, i); if (e == std::string::npos) e = s.size();
        std::string t = trim(s.substr(i, e - i)); if (!t.empty()) v.push_back(t);
        i = e + 1;
    }
    return v;
}
bool has(const std::vector<std::string>& v, const std::string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }
uint32_t crc32(const uint8_t* p, size_t n, uint32_t c = 0) {
    static uint32_t t[256]; static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) { uint32_t x = i; for (int k = 0; k < 8; ++k) x = x & 1 ? 0xEDB88320u ^ (x >> 1) : x >> 1; t[i] = x; }
        ready = true;
    }
    c = ~c; while (n--) c = t[(c ^ *p++) & 255] ^ (c >> 8); return ~c;
}

// ------------------------------------------------------------------ raw deflate (RFC 1951), bounds checked
struct Inflate {
    const uint8_t* in; size_t n, pos = 0; uint64_t hold = 0; int cnt = 0; Bytes out; size_t max; bool bad = false;
    Inflate(const uint8_t* p, size_t len, size_t limit) : in(p), n(len), max(limit) { out.reserve(limit); }
    uint32_t bits(int k) {
        while (cnt < k) { if (pos >= n) { bad = true; return 0; } hold |= (uint64_t)in[pos++] << cnt; cnt += 8; }
        uint32_t v = (uint32_t)(hold & ((1ull << k) - 1)); hold >>= k; cnt -= k; return v;
    }
    struct Huff { uint16_t fast[1024], count[16], sym[320]; };   // fast: code length << 12 | symbol, for codes of up to 10 bits
    static bool make(Huff& h, const uint8_t* len, int num) {
        memset(&h, 0, sizeof h);
        for (int i = 0; i < num; ++i) h.count[len[i]]++;
        h.count[0] = 0;
        int left = 1; for (int i = 1; i < 16; ++i) { left = (left << 1) - h.count[i]; if (left < 0) return false; }
        uint16_t off[16] = {0}; for (int i = 1; i < 15; ++i) off[i + 1] = off[i] + h.count[i];
        for (int i = 0; i < num; ++i) if (len[i]) h.sym[off[len[i]]++] = (uint16_t)i;
        int code = 0, idx = 0;
        for (int l = 1; l <= 10; ++l) {
            for (int k = 0; k < h.count[l]; ++k, ++code, ++idx) {
                int rev = 0; for (int b = 0; b < l; ++b) if (code >> b & 1) rev |= 1 << (l - 1 - b);
                for (int j = rev; j < 1024; j += 1 << l) h.fast[j] = (uint16_t)(l << 12 | h.sym[idx]);
            }
            code <<= 1;
        }
        return true;
    }
    int decode(const Huff& h) {
        while (cnt < 15 && pos < n) { hold |= (uint64_t)in[pos++] << cnt; cnt += 8; }
        uint16_t f = h.fast[hold & 1023];
        if (f && (f >> 12) <= cnt) { int l = f >> 12; hold >>= l; cnt -= l; return f & 4095; }
        int code = 0, first = 0, index = 0; uint64_t b = hold;
        for (int l = 1; l < 16 && l <= cnt; ++l) {
            code |= (int)(b & 1); b >>= 1; int c = h.count[l];
            if (code - c < first) { hold >>= l; cnt -= l; return h.sym[index + (code - first)]; }
            index += c; first = (first + c) << 1; code <<= 1;
        }
        bad = true; return -1;
    }
    bool codes(const Huff& L, const Huff& D) {
        static const uint16_t lb[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static const uint8_t le[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static const uint16_t db[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const uint8_t de[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        for (;;) {
            int s = decode(L); if (bad || s < 0) return false;
            if (s < 256) { if (out.size() >= max) return false; out.push_back((uint8_t)s); continue; }
            if (s == 256) return true;
            s -= 257; if (s >= 29) return false;
            uint32_t l = lb[s] + bits(le[s]); int d = decode(D); if (bad || d < 0 || d >= 30) return false;
            uint32_t dist = db[d] + bits(de[d]); if (bad || dist > out.size() || out.size() + l > max) return false;
            size_t from = out.size() - dist; for (uint32_t k = 0; k < l; ++k) out.push_back(out[from + k]);
        }
    }
    bool run() {
        int last;
        do {
            last = (int)bits(1); int type = (int)bits(2); if (bad || type == 3) return false;
            if (type == 0) {
                int drop = cnt & 7; hold >>= drop; cnt -= drop;
                uint32_t len = bits(16), nl = bits(16); if (bad || len != (~nl & 0xffff)) return false;
                while (len && cnt) { out.push_back((uint8_t)bits(8)); --len; }
                if (len > n - pos || out.size() + len > max) return false;
                out.insert(out.end(), in + pos, in + pos + len); pos += len; continue;
            }
            Huff L, D; uint8_t len[320] = {0};
            if (type == 1) {
                for (int i = 0; i < 288; ++i) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
                make(L, len, 288); for (int i = 0; i < 30; ++i) len[i] = 5; make(D, len, 30);
            } else {
                static const uint8_t ord[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                int nl = (int)bits(5) + 257, nd = (int)bits(5) + 1, nc = (int)bits(4) + 4; if (bad || nl > 286 || nd > 30) return false;
                for (int i = 0; i < nc; ++i) len[ord[i]] = (uint8_t)bits(3);
                Huff C; if (!make(C, len, 19)) return false; memset(len, 0, sizeof len);
                for (int i = 0; i < nl + nd;) {
                    int s = decode(C); if (bad) return false;
                    if (s < 16) { len[i++] = (uint8_t)s; continue; }
                    int v = 0, rep;
                    if (s == 16) { if (!i) return false; v = len[i - 1]; rep = 3 + (int)bits(2); }
                    else if (s == 17) rep = 3 + (int)bits(3); else rep = 11 + (int)bits(7);
                    if (i + rep > nl + nd) return false;
                    while (rep--) len[i++] = (uint8_t)v;
                }
                if (!len[256] || !make(L, len, nl) || !make(D, len + nl, nd)) return false;
            }
            if (!codes(L, D)) return false;
        } while (!last);
        return !bad;
    }
};

// ------------------------------------------------------------------ the OBBs of the user (a ZIP inside the APK), read only
struct Entry { int obb; uint16_t method; uint32_t crc, csize, usize; uint64_t at; };   // at = local header, absolute in the APK
struct Obb { HANDLE h = INVALID_HANDLE_VALUE; std::vector<std::string> names; };
Obb g_obb[2];                          // 0 main, 1 patch
std::map<std::string, Entry> g_orig;   // what the game opens without mods: patch.obb wins over main.obb
std::map<std::string, std::string> g_lower;                              // lower case -> real name (hint)
std::map<std::pair<uint32_t, uint32_t>, std::string> g_by_crc;           // (crc, size) -> name of the game

bool rd(HANDLE h, uint64_t at, void* b, size_t n) {
    while (n) {
        OVERLAPPED o{}; o.Offset = (DWORD)at; o.OffsetHigh = (DWORD)(at >> 32);
        DWORD got = 0, c = (DWORD)std::min<size_t>(n, 1u << 30);
        if (!ReadFile(h, b, c, &got, &o) || !got) return false;
        b = (uint8_t*)b + got; at += got; n -= got;
    }
    return true;
}
bool open_obb(int k, const char* apk, uint64_t off, uint64_t len) {
    Obb& o = g_obb[k]; o.h = CreateFileA(apk, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (o.h == INVALID_HANDLE_VALUE || len < 22) return false;
    Bytes t((size_t)std::min<uint64_t>(len, 65557)); if (!rd(o.h, off + len - t.size(), t.data(), t.size())) return false;
    size_t e = t.size() - 21; bool ok = false;
    while (e-- > 0) if (r32(&t[e]) == 0x06054b50) { ok = true; break; }
    if (!ok) return false;
    const uint32_t num = r16(&t[e + 10]), cs = r32(&t[e + 12]), co = r32(&t[e + 16]);
    if ((uint64_t)co + cs > len) return false;
    Bytes c(cs); if (!rd(o.h, off + co, c.data(), cs)) return false;
    size_t p = 0;
    for (uint32_t i = 0; i < num; ++i) {
        if (p + 46 > cs || r32(&c[p]) != 0x02014b50) return false;
        const uint32_t nl = r16(&c[p + 28]), skip = 46 + nl + r16(&c[p + 30]) + r16(&c[p + 32]); if (p + skip > cs) return false;
        std::string name((char*)&c[p + 46], nl);
        g_orig[name] = Entry{k, r16(&c[p + 10]), r32(&c[p + 16]), r32(&c[p + 20]), r32(&c[p + 24]), off + r32(&c[p + 42])};
        o.names.push_back(name); p += skip;
    }
    return true;
}
bool data_at(const Entry& x, uint64_t& at) {
    uint8_t l[30]; if (!rd(g_obb[x.obb].h, x.at, l, 30) || r32(l) != 0x04034b50) return false;
    at = x.at + 30 + r16(l + 26) + r16(l + 28); return true;
}
bool original(const std::string& name, Bytes& out) {
    auto it = g_orig.find(name); if (it == g_orig.end()) return false;
    const Entry& x = it->second; uint64_t at; if (!data_at(x, at)) return false;
    Bytes c(x.csize); if (x.csize && !rd(g_obb[x.obb].h, at, c.data(), c.size())) return false;
    if (x.method == 0) out.swap(c);
    else if (x.method == 8) { Inflate z(c.data(), c.size(), x.usize); if (!z.run()) return false; out.swap(z.out); }
    else return false;
    return out.size() == x.usize && crc32(out.data(), out.size()) == x.crc;
}

// ------------------------------------------------------------------ validation: "" or the reason of the refusal
struct Dim { int w = 0, h = 0, faces = 1; };
std::string check_ktx(const Bytes& d, Dim& m) {
    static const uint8_t id[12] = {0xAB,'K','T','X',' ','1','1',0xBB,'\r','\n',0x1A,'\n'};
    static const uint8_t bl[14][2] = {{4,4},{5,4},{5,5},{6,5},{6,6},{8,5},{8,6},{8,8},{10,5},{10,6},{10,8},{10,10},{12,10},{12,12}};
    if (d.size() < 68 || memcmp(d.data(), id, 12) || r32(&d[12]) != 0x04030201) return "not a KTX 1.1 file";
    const uint32_t f = r32(&d[28]);
    const int i = f >= 0x93B0 && f <= 0x93BD ? (int)(f - 0x93B0) : f >= 0x93D0 && f <= 0x93DD ? (int)(f - 0x93D0) : -1;
    if (i < 0) return "the KTX is not ASTC";
    m.w = (int)r32(&d[36]); m.h = (int)r32(&d[40]); m.faces = (int)r32(&d[52]);
    const uint32_t mips = std::max(1u, r32(&d[56]));
    if (m.w < 1 || m.h < 1 || m.w > 4096 || m.h > 4096 || (m.faces != 1 && m.faces != 6) || mips > 13) return "size, faces or mipmaps out of range";
    uint64_t p = 64ull + r32(&d[60]);
    for (uint32_t l = 0; l < mips; ++l) {
        if (p + 4 > d.size()) return "truncated";
        const uint32_t sz = r32(&d[(size_t)p]); p += 4;
        const int w = std::max(1, m.w >> l), h = std::max(1, m.h >> l);
        const uint64_t want = (uint64_t)((w + bl[i][0] - 1) / bl[i][0]) * ((h + bl[i][1] - 1) / bl[i][1]) * 16;
        if (sz != want && sz != want * m.faces) return "a mipmap has the wrong size";
        p += want * m.faces; if (p > d.size()) return "truncated";
    }
    return "";
}
std::string check_png(const Bytes& d, Dim& m) {
    static const uint8_t sig[8] = {0x89,'P','N','G','\r','\n',0x1A,'\n'};
    if (d.size() < 57 || memcmp(d.data(), sig, 8)) return "not a PNG file";
    size_t p = 8; Bytes z; bool end = false, head = false;
    while (!end) {
        if (p + 12 > d.size()) return "truncated";
        const uint32_t n = b32(&d[p]); if (n > d.size() - p - 12) return "truncated";
        if (crc32(&d[p + 4], n + 4) != b32(&d[p + 8 + n])) return "damaged (checksum of a block)";
        const uint8_t *t = &d[p + 4], *b = t + 4;
        if (!memcmp(t, "IHDR", 4)) {
            if (n != 13 || p != 8) return "bad header";
            const uint32_t w = b32(b), h = b32(b + 4); if (!w || !h || w > 4096 || h > 4096) return "larger than 4096 pixels";
            if (b[8] != 8 || b[9] != 6 || b[12]) return "must be RGBA, 8 bits per channel, not interlaced";
            m.w = (int)w; m.h = (int)h; head = true;
        } else if (!memcmp(t, "IDAT", 4)) z.insert(z.end(), b, b + n);
        else if (!memcmp(t, "IEND", 4)) end = true;
        p += 12 + n;
    }
    if (!head || z.size() < 6) return "no image";
    const size_t row = (size_t)m.w * 4 + 1, want = row * m.h;
    Inflate i(z.data() + 2, z.size() - 2, want); if (!i.run() || i.out.size() != want) return "damaged image data";
    for (int y = 0; y < m.h; ++y) if (i.out[y * row] > 4) return "damaged image data";
    return "";
}
std::string check_wav(const Bytes& d, uint32_t& at, uint32_t& n, uint8_t fmt[16]) {
    if (d.size() < 44 || memcmp(&d[0], "RIFF", 4) || memcmp(&d[8], "WAVE", 4)) return "not a WAV file";
    size_t p = 12; bool f = false; at = n = 0;
    while (p + 8 <= d.size()) {
        const uint32_t s = r32(&d[p + 4]); if (s > d.size() - p - 8) return "truncated";
        if (!memcmp(&d[p], "fmt ", 4)) { if (s < 16) return "bad header"; memcpy(fmt, &d[p + 8], 16); f = true; }
        else if (!memcmp(&d[p], "data", 4)) { at = (uint32_t)p + 8; n = s; break; }
        p += 8ull + s + (s & 1);
    }
    if (!f || !at || !n) return "no sound data";
    const int ch = r16(fmt + 2), bits = r16(fmt + 14); const uint32_t rate = r32(fmt + 4);
    if (r16(fmt) != 1 || (bits != 8 && bits != 16) || ch < 1 || ch > 2 || rate < 8000 || rate > 48000) return "must be PCM, 8 or 16 bits, mono or stereo, 8000 to 48000 Hz";
    if (r16(fmt + 12) != ch * bits / 8) return "the header does not match itself";
    return "";
}
std::string check_ogg(const Bytes& d) {
    size_t p = 0; int pages = 0; bool last = false;
    while (p < d.size()) {
        if (p + 27 > d.size()) return "truncated";
        if (memcmp(&d[p], "OggS", 4) || d[p + 4]) return pages ? "damaged" : "not an OGG file";
        const int s = d[p + 26]; if (p + 27 + s > d.size()) return "truncated";
        size_t n = 0; for (int i = 0; i < s; ++i) n += d[p + 27 + i];
        const size_t b = p + 27 + s; if (b + n > d.size()) return "truncated";
        uint32_t c = 0;
        for (size_t i = p; i < b + n; ++i) {
            c ^= (uint32_t)(i >= p + 22 && i < p + 26 ? 0 : d[i]) << 24;
            for (int k = 0; k < 8; ++k) c = c & 0x80000000u ? c << 1 ^ 0x04C11DB7u : c << 1;
        }
        if (c != r32(&d[p + 22])) return "damaged (checksum of a page)";
        if (!pages++) {
            if (n < 30 || memcmp(&d[b], "\x01vorbis", 7)) return "not Ogg Vorbis";
            const int ch = d[b + 11]; const uint32_t rate = r32(&d[b + 12]);
            if (ch < 1 || ch > 2 || rate < 8000 || rate > 48000) return "must be mono or stereo, 8000 to 48000 Hz";
        }
        last = d[p + 5] & 4; p = b + n;
    }
    return pages < 2 || !last ? "truncated" : "";
}
struct Fmb { uint32_t meshes = 0, poses = 0, frames = 0; std::vector<std::string> dums; };
std::string check_fmb2(const Bytes& d, Fmb& m) {   // layout: docs/PHASE92_FMB2_FORMAT.md
    if (d.size() < 125 || memcmp(d.data(), "fmb2", 5)) return "not an FMB2 file";
    uint64_t at = 93, dat = 0, dum = 0, duml = 0;
    for (int i = 0; i < 10; ++i) {
        const uint8_t* t = &d[13 + i * 8]; const uint32_t n = r32(t + 4);
        if (!memcmp(t, "data", 4)) dat = at;
        if (!memcmp(t, "dums", 4)) { dum = at; duml = n; }
        at += n;
    }
    if (!dat || dat + 24 > d.size()) return "no data block";
    m.meshes = r32(&d[(size_t)dat + 12]); m.poses = r32(&d[(size_t)dat + 16]); m.frames = r32(&d[(size_t)dat + 20]);
    if (!m.meshes || m.meshes > 4096 || at != d.size() + 4ull * m.meshes) return "the blocks do not add up to the file size (truncated?)";
    if (duml >= 4 && dum + duml <= d.size()) {
        uint32_t n = r32(&d[(size_t)dum]); size_t p = (size_t)dum + 4; const size_t e = (size_t)(dum + duml);
        while (n-- && p < e) { size_t q = p; while (q < e && d[q]) ++q; m.dums.push_back(std::string((char*)&d[p], q - p)); p = q + 1; }
    }
    return "";
}
std::string check_xml(const Bytes& d) {
    std::string s((const char*)d.data(), d.size()); if (s.find('\0') != std::string::npos) return "not a text file";
    if (!s.compare(0, 3, "\xEF\xBB\xBF")) s.erase(0, 3);
    if (trim(s).compare(0, 6, "<data>")) return "does not start with <data>";
    std::vector<std::string> st; size_t p = 0;
    while ((p = s.find('<', p)) != std::string::npos) {
        size_t e = s.find('>', p); if (e == std::string::npos) return "a tag is not closed";
        std::string t = s.substr(p + 1, e - p - 1); p = e + 1;
        if (t.empty()) return "empty tag";
        if (t[0] == '?' || t[0] == '!' || t.back() == '/') continue;
        if (t[0] != '/') st.push_back(t);
        else { if (st.empty() || st.back() != t.substr(1)) return "the tags do not match at <" + t.substr(0, 40) + ">"; st.pop_back(); }
    }
    return st.empty() ? "" : "<" + st.back() + "> is not closed";
}

// ------------------------------------------------------------------ shader difference, "nmpatch 1" (docs/MODDING.md)
// Line numbers of the original plus the new lines. It never holds a line taken out of the original.
std::string apply_nmpatch(const std::string& text, std::string& file, std::string& out) {
    std::vector<std::string> L;
    for (size_t i = 0; i < text.size();) {
        size_t e = text.find('\n', i); if (e == std::string::npos) e = text.size();
        std::string l = text.substr(i, e - i); if (!l.empty() && l.back() == '\r') l.pop_back();
        L.push_back(l); i = e + 1;
    }
    if (L.empty() || trim(L[0]) != "nmpatch 1") return "the first line must be 'nmpatch 1'";
    size_t i = 1; std::string base, result;
    for (; i < L.size() && L[i].compare(0, 1, "@"); ++i) {
        std::string l = trim(L[i]); if (l.empty() || l[0] == '#') continue;
        size_t q = l.find('='); if (q == std::string::npos) return "line " + std::to_string(i + 1) + " is not key = value";
        std::string k = trim(l.substr(0, q)), v = trim(l.substr(q + 1));
        if (k == "file") file = v; else if (k == "base_sha256") base = v; else if (k == "result_sha256") result = v; else return "unknown key " + k;
    }
    if (!ends(file, ".vsh") && !ends(file, ".fsh")) return "file = must name a .vsh or .fsh of the game";
    if (base.size() != 64) return "base_sha256 is missing";
    if (!g_orig.count(file)) return file + " does not exist in the game";
    Bytes o; if (!original(file, o)) return file + " could not be read from the game";
    const std::string have = g141_sha256(o.data(), o.size());
    if (_stricmp(have.c_str(), base.c_str())) return "made for another version of " + file + " (base_sha256 " + base + ", this game has " + have + ")";
    std::vector<std::string> S, R;
    { std::string s((char*)o.data(), o.size()); size_t a = 0, e; while ((e = s.find('\n', a)) != std::string::npos) { S.push_back(s.substr(a, e - a)); a = e + 1; } S.push_back(s.substr(a)); }
    const bool cr = !S[0].empty() && S[0].back() == '\r';
    size_t cur = 0;   // lines of the original already handled
    while (i < L.size()) {
        if (trim(L[i]).empty()) { ++i; continue; }
        char op[16] = ""; int a = -1, b = -1; const int n = sscanf(L[i].c_str(), "@ %15s %d %d", op, &a, &b);
        const std::string where = "line " + std::to_string(++i);
        const bool ins = !strcmp(op, "insert"), rep = !strcmp(op, "replace"), del = !strcmp(op, "delete");
        if (!(ins && n == 2) && !((rep || del) && n == 3)) return where + ": expected '@ insert N', '@ replace A B' or '@ delete A B'";
        if (a < (ins ? 0 : 1)) return where + ": line number out of range";
        const size_t from = ins ? (size_t)a : (size_t)a - 1, to = ins ? (size_t)a : (size_t)std::max(b, 0);
        if (to > S.size() || from < cur || to < from || (!ins && to == from)) return where + ": line numbers out of range or out of order";
        R.insert(R.end(), S.begin() + (ptrdiff_t)cur, S.begin() + (ptrdiff_t)from); cur = to;
        int added = 0;
        for (; i < L.size() && !L[i].compare(0, 1, "|"); ++i, ++added) R.push_back(L[i].substr(1) + (cr ? "\r" : ""));
        if (del && added) return where + ": delete takes no lines";
        if (!del && !added) return where + ": the new lines are missing (they start with |)";
    }
    R.insert(R.end(), S.begin() + (ptrdiff_t)cur, S.end());
    out.clear(); for (size_t k = 0; k < R.size(); ++k) { if (k) out += '\n'; out += R[k]; }
    if (!result.empty() && _stricmp(g141_sha256(out.data(), out.size()).c_str(), result.c_str())) return "the result does not match result_sha256";
    return "";
}

// ------------------------------------------------------------------ files of the mods
struct Item {   // bytes given to the game = head + (mem, or a range of the open file)
    std::string mod, name, path, tex; bool png = false;
    Bytes head, mem; HANDLE h = INVALID_HANDLE_VALUE; uint64_t off = 0, n = 0; uint32_t crc = 0;
    void close() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); h = INVALID_HANDLE_VALUE; }
};
std::vector<G141Man> g_man;

const char* const kKtx = ".pvr.astc.ktx";
std::string tex_base(const std::string& n) {   // texture name without size tags (@2x, @4x...) and extension; "" if not a texture
    size_t e = std::string::npos; for (const char* x : {kKtx, ".astc.ktx", ".png"}) if (ends(n, x)) { e = n.size() - strlen(x); break; }
    if (e == std::string::npos) return "";
    std::string b = n.substr(0, e); size_t t = b.find('@'); return t == std::string::npos ? b : b.substr(0, t);
}
std::string tex_tags(const std::string& n) {
    const std::string b = tex_base(n); size_t e = n.rfind(ends(n, kKtx) ? kKtx : ends(n, ".astc.ktx") ? ".astc.ktx" : ".png");
    return n.substr(b.size(), e - b.size());
}
void walk(const std::string& dir, int depth, std::vector<std::string>& out) {
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA((dir + "/*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) return;
    do {
        std::string n = fd.cFileName; if (n == "." || n == "..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { slog("G14.1 %s/%s ignored: links are not followed", dir.c_str(), n.c_str()); continue; }
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 8) walk(dir + "/" + n, depth + 1, out); }
        else if (out.size() < 5000) out.push_back(dir + "/" + n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}
std::string load(const std::string& path, HANDLE& h, Bytes& d) {   // the handle stays open: the file cannot change while the game runs
    h = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return "cannot be opened (Windows error " + std::to_string(GetLastError()) + ")";
    LARGE_INTEGER s{}; GetFileSizeEx(h, &s); std::string why;
    if (!s.QuadPart) why = "empty file"; else if ((uint64_t)s.QuadPart > kMaxFile) why = "larger than 256 MB";
    else { d.resize((size_t)s.QuadPart); if (!rd(h, 0, d.data(), d.size())) why = "cannot be read"; }
    if (!why.empty()) { CloseHandle(h); h = INVALID_HANDLE_VALUE; }
    return why;
}
// A PNG stands for every size variant of its texture. Finds the original it replaces and the name the game has to see.
std::string png_target(const G141Man& m, Item& it, std::string& orig) {
    const std::string given = it.name; it.tex = tex_base(given); std::string best;
    for (auto& e : g_orig) if (ends(e.first, ".ktx") && tex_base(e.first) == it.tex) {
        if (tex_tags(e.first) == tex_tags(given)) orig = e.first;
        best = e.first;   // the names are sorted: @2x comes before @4x
    }
    if (best.empty()) return "the game has no texture with this name";
    if (orig.empty()) orig = best;
    it.name = it.tex + tex_tags(orig) + ".png";
    if (it.name != given) slog("G14.1 %s: %s is served as %s (the game has %s)", m.id.c_str(), given.c_str(), it.name.c_str(), orig.c_str());
    return "";
}
std::string take_asset(const G141Man& m, const std::string& path, Item& it) {   // "" or why it is refused
    const std::string n = file_of(path); it.mod = m.id; it.path = path; it.name = n;
    if (ends(n, ".vsh") || ends(n, ".fsh")) return "whole shaders are not accepted: use a difference (.nmpatch) in shaders/";
    if (ends(n, ".csv")) return "texts are not handled by this version";
    const bool ktx = ends(n, ".ktx"), png = ends(n, ".png"), wav = ends(n, ".wav"), ogg = ends(n, ".ogg"), fmb = ends(n, ".fmb2"), xml = ends(n, ".xml");
    if (!ktx && !png && !wav && !ogg && !fmb && !xml) return "this kind of file is not accepted (png, ktx, wav, ogg, fmb2, xml)";
    const bool is_new = has(m.new_names, n); std::string orig = n, why;
    if (is_new && g_orig.count(n)) return "listed in new =, but the game already has this file";
    if (png && !is_new) { orig.clear(); why = png_target(m, it, orig); if (!why.empty()) return why; }
    else if (!is_new && !g_orig.count(n)) {
        auto f = g_lower.find(lower(n));
        return f != g_lower.end() ? "the game's file is called " + f->second + " (capital letters matter)" : "the game has no file with this name (a new file must be listed in new =)";
    }
    if (ktx) it.tex = tex_base(n);
    it.png = png;
    Bytes d, o; why = load(path, it.h, d); if (!why.empty()) return why;
    it.n = d.size(); std::string info; const uint32_t crc = crc32(d.data(), d.size());
    if (png || ktx) {
        Dim a, b; why = png ? check_png(d, a) : check_ktx(d, a);
        info = std::to_string(a.w) + "x" + std::to_string(a.h);
        if (why.empty() && !is_new && original(orig, o) && check_ktx(o, b).empty()) {
            if (a.faces != b.faces) why = "the game's texture has " + std::to_string(b.faces) + " face(s) and this one has " + std::to_string(a.faces);
            info += " (original " + std::to_string(b.w) + "x" + std::to_string(b.h) + ")";
        }
    } else if (wav) {
        uint32_t at = 0, len = 0; uint8_t f[16] = {0}; why = check_wav(d, at, len, f);
        if (why.empty()) {   // a plain header is given to the game: extra blocks written by sound editors are left out
            Bytes& H = it.head; wtag(H, "RIFF"); w32(H, 36 + len); wtag(H, "WAVEfmt "); w32(H, 16); H.insert(H.end(), f, f + 16); wtag(H, "data"); w32(H, len);
            it.off = at; it.n = len; it.crc = crc32(d.data() + at, len, crc32(H.data(), H.size()));
            info = std::to_string(r32(f + 4)) + " Hz, " + std::to_string(r16(f + 2)) + " ch, " + std::to_string(r16(f + 14)) + " bits";
        }
    } else if (ogg) why = check_ogg(d);
    else if (xml) why = check_xml(d);
    else {
        Fmb a, b; why = check_fmb2(d, a);
        info = std::to_string(a.meshes) + " mesh(es), " + std::to_string(a.poses) + " poses, " + std::to_string(a.frames) + " frames";
        if (why.empty() && !is_new && original(n, o) && check_fmb2(o, b).empty()) {
            for (auto& s : b.dums) if (!has(a.dums, s)) slog("G14.1 WARNING %s: %s has no attachment point '%s'; the original has", m.id.c_str(), n.c_str(), s.c_str());
            if (a.frames < b.frames) slog("G14.1 WARNING %s: %s has %u frames, the original has %u: animations may be missing", m.id.c_str(), n.c_str(), a.frames, b.frames);
        }
    }
    if (!why.empty()) { it.close(); return why; }
    if (it.head.empty()) it.crc = crc;
    auto g = g_by_crc.find({crc, (uint32_t)d.size()});
    if (g != g_by_crc.end()) slog("G14.1 WARNING %s: %s is a file of the game itself (%s): do not distribute this mod", m.id.c_str(), n.c_str(), g->second.c_str());
    slog("G14.1 %s: %s accepted%s%s", m.id.c_str(), it.name.c_str(), info.empty() ? "" : ", ", info.c_str());
    return "";
}

struct Count { int used = 0, refused = 0, lost = 0; };
std::map<std::string, Item> g_act;      // what the game will see, by name
std::map<std::string, Count> g_count;
int g_conflicts = 0;

void beats(const Item& w, Item& l) {    // w replaces l
    if (w.mod == l.mod) slog("G14.1 WARNING %s: %s and %s are the same texture; the last one is used", w.mod.c_str(), l.name.c_str(), w.name.c_str());
    else {
        ++g_conflicts; ++g_count[l.mod].lost;
        slog("G14.1 CONFLICT %s: %s wins over %s (later in the load order)%s", w.name.c_str(), w.mod.c_str(), l.mod.c_str(), w.name == l.name ? "" : ("; it replaces " + l.name).c_str());
    }
    l.close();
}
void collect(const G141Man& m) {
    std::vector<Item> got; std::set<std::string> seen, bad; std::vector<std::string> files;
    auto refuse = [&](const std::string& p, const std::string& why) {
        ++g_count[m.id].refused; bad.insert(file_of(p));
        slog("G14.1 REFUSED %s: %s: %s", m.id.c_str(), p.substr(m.dir.size() + 1).c_str(), why.c_str());
    };
    auto folder = [&](const char* sub, bool listed) {
        const std::string d = m.dir + "/" + sub; files.clear();
        if (GetFileAttributesA(d.c_str()) == INVALID_FILE_ATTRIBUTES) return;
        if (!listed) { slog("G14.1 %s: %s/ ignored: type does not list %s", m.id.c_str(), sub, strcmp(sub, "assets") ? "shader" : "assets"); return; }
        walk(d, 0, files); std::sort(files.begin(), files.end());
    };
    folder("assets", m.t_assets);
    for (auto& p : files) {
        if (!seen.insert(file_of(p)).second) { refuse(p, "the same name is already in another folder of this mod"); continue; }
        Item it; std::string why = take_asset(m, p, it); if (!why.empty()) refuse(p, why); else got.push_back(std::move(it));
    }
    folder("shaders", m.t_shader);
    for (auto& p : files) {
        if (!ends(p, ".nmpatch")) { refuse(p, "shaders/ only takes .nmpatch files"); continue; }
        Item it; Bytes d; std::string out, why = load(p, it.h, d); it.close();
        if (why.empty()) why = apply_nmpatch(std::string((char*)d.data(), d.size()), it.name, out);
        if (why.empty() && !seen.insert(it.name).second) why = "this mod already changes " + it.name;
        if (!why.empty()) { refuse(p, why); continue; }
        it.mod = m.id; it.path = p; it.mem.assign(out.begin(), out.end()); it.n = it.mem.size(); it.crc = crc32(it.mem.data(), it.mem.size());
        slog("G14.1 %s: %s accepted, changed by %s", m.id.c_str(), it.name.c_str(), file_of(p).c_str());
        got.push_back(std::move(it));
    }
    std::set<std::string> mine; for (auto& it : got) mine.insert(it.name);
    for (auto& it : got) {
        const bool fm = ends(it.name, ".fmb2"), xm = ends(it.name, ".xml");
        if (fm || xm) {   // a model and its .xml go together
            const std::string pair = it.name.substr(0, it.name.size() - (fm ? 5 : 4)) + (fm ? ".xml" : ".fmb2");
            if (bad.count(pair)) { it.close(); refuse(it.path, "its pair " + pair + " was refused"); continue; }
            auto x = g_act.find(pair); if (x != g_act.end() && !mine.count(pair)) slog("G14.1 WARNING %s: %s will be used with the %s of mod %s", m.id.c_str(), it.name.c_str(), pair.c_str(), x->second.mod.c_str());
        }
        for (auto x = g_act.begin(); x != g_act.end();) {
            const bool same = x->first == it.name, variant = !it.tex.empty() && x->second.tex == it.tex && (x->second.png || it.png);
            if (same || variant) { beats(it, x->second); x = g_act.erase(x); } else ++x;
        }
        const std::string name = it.name; g_act.emplace(name, std::move(it));
    }
}

}  // namespace

// ------------------------------------------------------------------ manifest and load order
bool g141_known_key(const std::string& k) {
    for (const char* x : {"type", "game", "requires", "load_after", "conflicts", "save", "new"}) if (k == x) return true;
    return false;
}
G141Man g141_manifest(const std::string& id, const std::string& dir, const G141Ini& ini) {
    G141Man m; m.id = id; m.dir = dir; std::string mid;
    for (int pass = 0; pass < 2; ++pass) for (auto& e : ini) {
        if (e.first != "mod") continue;
        const std::string& k = e.second.first; const std::string& v = e.second.second;
        if (pass == 0) { if (k == "id") mid = v; else if (k == "name") m.name = v; else if (k == "version") m.version = v; else if (k == "api") m.api = atoi(v.c_str()); continue; }
        if (m.api != 2) continue;   // in a v1 manifest these keys are unknown, as in G8
        if (k == "type") for (auto& t : split(v, "|, ")) { if (t == "assets") m.t_assets = true; else if (t == "shader") m.t_shader = true; else if (t == "code") m.t_code = true; else m.bad_type = t; }
        else if (k == "game") m.game = v; else if (k == "save") m.save = v;
        else if (k == "load_after") m.after = split(v, ", "); else if (k == "conflicts") m.conflicts = split(v, ", "); else if (k == "new") m.new_names = split(v, ",");
        else if (k == "requires") for (auto& r : split(v, ",")) {
            size_t q = r.find(">="); if (q == std::string::npos) m.needs.push_back({r, ""}); else m.needs.push_back({trim(r.substr(0, q)), trim(r.substr(q + 2))});
        }
    }
    m.usable = mid == id && (m.api == 1 || m.api == 2);
    if (m.api == 1) m.t_code = true;
    m.separate = m.t_code || (!m.save.empty() && m.save != "shared");
    return m;
}
static int version_cmp(const std::string& a, const std::string& b) {
    auto x = split(a, "."), y = split(b, ".");
    for (size_t i = 0; i < std::max(x.size(), y.size()); ++i) {
        const int p = i < x.size() ? atoi(x[i].c_str()) : 0, q = i < y.size() ? atoi(y[i].c_str()) : 0; if (p != q) return p < q ? -1 : 1;
    }
    return 0;
}
std::vector<std::string> g141_plan(const std::vector<std::string>& on, const std::vector<G141Man>& man) {
    std::vector<std::string> out, left, order, keep; std::map<std::string, const G141Man*> ok;
    for (auto& m : man) if (m.usable) ok[m.id] = &m;
    for (auto& id : on) if (!ok.count(id)) out.push_back(id);
    auto drop_unmet = [&] {
        for (bool again = true; again;) {
            again = false;
            for (auto it = ok.begin(); it != ok.end() && !again; ++it) for (auto& r : it->second->needs) {
                auto d = ok.find(r.first); std::string why;
                if (d == ok.end()) why = "it requires " + r.first + ", which is not on";
                else if (!r.second.empty() && version_cmp(d->second->version, r.second) < 0) why = "it requires " + r.first + " >= " + r.second + " and this one is '" + d->second->version + "'";
                if (!why.empty()) { slog("G14.1 mods: %s OFF: %s", it->first.c_str(), why.c_str()); ok.erase(it); again = true; break; }
            }
        }
    };
    drop_unmet();
    for (auto& id : on) if (ok.count(id)) left.push_back(id);
    while (!left.empty()) {   // the first one in mods.ini that waits for nobody
        size_t k = 0;
        for (; k < left.size(); ++k) {
            const G141Man& m = *ok[left[k]]; bool wait = false;
            for (auto& r : m.needs) wait = wait || has(left, r.first);
            for (auto& a : m.after) wait = wait || has(left, a);
            if (!wait) break;
        }
        if (k == left.size()) {
            std::string l; for (auto& x : left) { l += (l.empty() ? "" : ", ") + x; ok.erase(x); }
            slog("G14.1 mods: OFF: %s: requires / load_after go round in a circle", l.c_str()); break;
        }
        order.push_back(left[k]); left.erase(left.begin() + (ptrdiff_t)k);
    }
    for (auto& id : order) {
        std::string with; for (auto& p : keep) if (has(ok[id]->conflicts, p) || has(ok[p]->conflicts, id)) with = p;
        if (with.empty()) keep.push_back(id); else { slog("G14.1 mods: %s OFF: it conflicts with %s, which comes first", id.c_str(), with.c_str()); ok.erase(id); }
    }
    drop_unmet();
    std::string l; for (auto& id : keep) if (ok.count(id)) { out.push_back(id); l += (l.empty() ? "" : ", ") + id; }
    slog("G14.1 mods: load order: %s (when two mods bring the same file, the last one wins)", l.empty() ? "(none)" : l.c_str());
    return out;
}
void g141_add(const G141Man& m) { g_man.push_back(m); }
void g141_drop(const std::string& id) { g_man.erase(std::remove_if(g_man.begin(), g_man.end(), [&](const G141Man& m) { return m.id == id; }), g_man.end()); }
std::vector<G141Man>& g141_mods() { return g_man; }
bool g141_separate_profile() { for (auto& m : g_man) if (m.separate) return true; return false; }
void g141_crash_note() {
    if (g_act.empty()) return;
    std::string l; for (auto& m : g_man) l += " " + m.id;
    slog("G14.1 note: mods with files were on:%s. If the crash repeats, turn them off one at a time in mods.ini", l.c_str());
}

// ------------------------------------------------------------------ the virtual patch.obb
static void build(const char* main_apk, uint64_t main_off, uint64_t main_len, const char* patch_apk, uint64_t patch_off, uint64_t patch_len) {
    const ULONGLONG t0 = GetTickCount64(); const char* const keep = "the original patch.obb is used";
    if (!open_obb(0, main_apk, main_off, main_len) || !open_obb(1, patch_apk, patch_off, patch_len)) { slog("G14.1 ERROR: the OBBs of the game could not be indexed; %s", keep); return; }
    for (auto& e : g_orig) { g_lower[lower(e.first)] = e.first; g_by_crc[{e.second.crc, e.second.usize}] = e.first; }
    for (auto& m : g_man) collect(m);
    uint64_t total = 0; for (auto& a : g_act) { ++g_count[a.second.mod].used; total += a.second.head.size() + a.second.n; }
    for (auto& m : g_man) { const Count& c = g_count[m.id]; slog("G14.1 mod %s ('%s' %s): %d file(s) used, %d refused, %d lost to another mod", m.id.c_str(), m.name.c_str(), m.version.c_str(), c.used, c.refused, c.lost); }
    if (g_act.empty()) { slog("G14.1 no file to serve; %s", keep); return; }
    if (total > kMaxTotal) { slog("G14.1 ERROR: the files of the mods have %llu MB and the limit is 1024; %s", (unsigned long long)(total >> 20), keep); g_act.clear(); return; }

    // filelist.txt tells the game which files exist: new names are added, and a PNG takes the place of the .ktx variants of its texture
    std::set<std::string> gone, added; const int served = (int)g_act.size();
    for (auto& a : g_act) {
        if (a.second.png && !a.second.tex.empty()) for (auto& e : g_orig) if (ends(e.first, ".ktx") && tex_base(e.first) == a.second.tex) gone.insert(e.first);
        if (!g_orig.count(a.first)) added.insert(a.first);
    }
    if (!gone.empty() || !added.empty()) {
        Bytes fl; if (!original("filelist.txt", fl)) { slog("G14.1 ERROR: filelist.txt could not be read; %s", keep); g_act.clear(); return; }
        const std::string s((char*)fl.data(), fl.size()); Item it; it.name = "filelist.txt"; std::string o;
        for (auto& l : split(s, "\n")) if (!gone.count(l)) o += l + "\n";
        for (auto& n : added) o += n + "\n";
        it.mem.assign(o.begin(), o.end()); it.n = it.mem.size(); it.crc = crc32(it.mem.data(), it.mem.size()); g_act.emplace(it.name, std::move(it));
    }

    std::vector<VPiece> P; uint64_t at = 0; Bytes cen; uint32_t num = 0;
    auto put = [&](VPiece&& p) { if (!p.len) return; p.at = at; at += p.len; P.push_back(std::move(p)); };
    auto put_mem = [&](Bytes&& b, const std::string& note) { VPiece p; p.len = b.size(); p.mem = std::move(b); p.note = note; put(std::move(p)); };
    auto put_file = [&](HANDLE h, uint64_t off, uint64_t len, const std::string& note) { VPiece p; p.len = len; p.h = h; p.off = off; p.note = note; put(std::move(p)); };
    auto header = [&](const std::string& n, uint16_t method, uint32_t crc, uint32_t cs, uint32_t us) {
        auto common = [&](Bytes& b) { w16(b, 0); w16(b, method); w16(b, 0); w16(b, 0x21); w32(b, crc); w32(b, cs); w32(b, us); w16(b, (uint32_t)n.size()); w16(b, 0); };
        w32(cen, 0x02014b50); w16(cen, 20); w16(cen, 20); common(cen); w16(cen, 0); w16(cen, 0); w16(cen, 0); w32(cen, 0); w32(cen, (uint32_t)at); cen.insert(cen.end(), n.begin(), n.end());
        Bytes b; w32(b, 0x04034b50); w16(b, 20); common(b); b.insert(b.end(), n.begin(), n.end()); ++num; put_mem(std::move(b), "");
    };
    for (auto& n : g_obb[1].names) if (!g_act.count(n)) {   // entries of the original patch.obb, as they are
        const Entry& x = g_orig[n]; uint64_t d; if (!data_at(x, d)) { slog("G14.1 ERROR: patch.obb could not be read; %s", keep); g_act.clear(); return; }
        header(n, x.method, x.crc, x.csize, x.usize); put_file(g_obb[1].h, d, x.csize, "");
    }
    for (auto& a : g_act) {
        Item& it = a.second; const uint32_t n = (uint32_t)(it.head.size() + it.n); header(a.first, 0, it.crc, n, n);
        const std::string note = it.mod.empty() ? "" : a.first + " (mod " + it.mod + ")";
        put_mem(std::move(it.head), ""); if (it.h != INVALID_HANDLE_VALUE) put_file(it.h, it.off, it.n, note); else put_mem(std::move(it.mem), note);
    }
    const uint32_t co = (uint32_t)at, cs = (uint32_t)cen.size(); put_mem(std::move(cen), "");
    Bytes e; w32(e, 0x06054b50); w16(e, 0); w16(e, 0); w16(e, num); w16(e, num); w32(e, cs); w32(e, co); w16(e, 0); put_mem(std::move(e), "");
    vobb_register_pieces("/vobb/patch.obb", std::move(P));
    slog("G14.1 virtual patch.obb: %u entries, %llu bytes, %d file(s) of mods, %d conflict(s), ready in %llu ms. The APKs are not changed", num, (unsigned long long)at, served, g_conflicts, (unsigned long long)(GetTickCount64() - t0));
}
void g141_build(const char* main_apk, uint64_t main_off, uint64_t main_len, const char* patch_apk, uint64_t patch_off, uint64_t patch_len) {
    if (!g_man.empty()) build(main_apk, main_off, main_len, patch_apk, patch_off, patch_len);
}

#ifdef G141_SELFTEST   // the validators on every file of the game: none may be refused
#include <cstdarg>
void slog(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
std::string g141_sha256(const void*, size_t) { return ""; }
void vobb_register_pieces(const char*, std::vector<VPiece>&&) {}
int main(int, char** v) {
    if (!open_obb(0, v[1], 444, 567171878ull) || !open_obb(1, v[2], 444, 35378ull)) { puts("open failed"); return 1; }
    std::map<std::string, std::pair<int, int>> r;
    for (auto& e : g_orig) {
        const std::string& n = e.first; const std::string x = n.substr(n.find_last_of('.')); std::string why; Bytes d; Dim m; Fmb f; uint32_t a, b; uint8_t h[16];
        if (!original(n, d)) why = "INFLATE"; else if (x == ".ktx") why = check_ktx(d, m); else if (x == ".wav") why = check_wav(d, a, b, h);
        else if (x == ".ogg") why = check_ogg(d); else if (x == ".fmb2") why = check_fmb2(d, f); else if (x == ".xml") why = check_xml(d);
        if (why.empty()) ++r[x].first; else if (++r[x].second < 6) printf("%s: %s\n", n.c_str(), why.c_str());
    }
    for (auto& e : r) printf("%-8s ok %d refused %d\n", e.first.c_str(), e.second.first, e.second.second);
}
#endif
