// Internal benchmarker — uruchamia każdą wersję normalize_text_vN kilka razy
// na wcześniej wczytanym buforze, mierząc sam czas przetwarzania (bez I/O).
//
// Użycie: ./bench_internal <plik> <wersja 1..7> <liczba_uruchomien>
//
// Wypisuje CSV: version,size,run,time_ms

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <immintrin.h>

// ------ wspólne pomocnicze ------
namespace {
inline bool is_printable_ascii(unsigned char ch) { return ch >= 32 && ch <= 126; }
}

// ==================== V1 ====================
namespace v1 {
std::string remove_adjacent_duplicate_words(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    std::string prev_word;
    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t ds = i;
        while (i < text.size() && (text[i] == ' ' || text[i] == ',')) ++i;
        std::string delims = text.substr(ds, i - ds);
        if (i >= text.size()) break;
        std::size_t ws = i;
        while (i < text.size() && text[i] != ' ' && text[i] != ',') ++i;
        std::string word = text.substr(ws, i - ws);
        if (delims == " " && word == prev_word) continue;
        result += delims;
        result += word;
        prev_word = std::move(word);
    }
    return result;
}
std::string normalize(const std::string& input) {
    std::string text = input;
    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c){
        return !is_printable_ascii(c) && !std::isspace(c);
    }), text.end());
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) -> char {
        if (std::isspace(c)) return ' ';
        return static_cast<char>(std::tolower(c));
    });
    std::replace_if(text.begin(), text.end(), [](unsigned char c){ return std::ispunct(c); }, ',');
    text.erase(std::unique(text.begin(), text.end(), [](char a, char b){ return a==' '&&b==' '; }), text.end());
    if (!text.empty() && text.front()==' ') text.erase(text.begin());
    if (!text.empty() && text.back()==' ') text.pop_back();
    return remove_adjacent_duplicate_words(text);
}
}

// ==================== V2 ====================
namespace v2 {
inline bool same(const std::string& s, std::size_t as, std::size_t al, std::size_t bs, std::size_t bl) {
    if (al != bl) return false;
    for (std::size_t i = 0; i < al; ++i) if (s[as+i] != s[bs+i]) return false;
    return true;
}
std::string normalize(const std::string& input) {
    std::string normalized;
    normalized.reserve(input.size());
    bool prev_space = false;
    for (unsigned char ch : input) {
        if (std::isspace(ch)) {
            if (!normalized.empty() && !prev_space) {
                normalized.push_back(' ');
                prev_space = true;
            }
            continue;
        }
        if (!is_printable_ascii(ch)) continue;
        char o = static_cast<char>(std::tolower(ch));
        if (std::ispunct(static_cast<unsigned char>(o))) o = ',';
        normalized.push_back(o);
        prev_space = false;
    }
    if (!normalized.empty() && normalized.front()==' ') normalized.erase(normalized.begin());
    if (!normalized.empty() && normalized.back()==' ') normalized.pop_back();

    std::string result;
    result.reserve(normalized.size());
    std::size_t pws = std::string::npos, pwl = 0;
    std::size_t i = 0;
    while (i < normalized.size()) {
        std::size_t ds = i;
        while (i < normalized.size() && (normalized[i]==' '||normalized[i]==',')) ++i;
        std::size_t dl = i - ds;
        if (i >= normalized.size()) break;
        std::size_t ws = i;
        while (i < normalized.size() && normalized[i]!=' ' && normalized[i]!=',') ++i;
        std::size_t wl = i - ws;
        const bool dup = pws != std::string::npos && dl == 1 && normalized[ds]==' '
                         && same(normalized, pws, pwl, ws, wl);
        if (dup) continue;
        result.append(normalized, ds, dl);
        result.append(normalized, ws, wl);
        pws = ws; pwl = wl;
    }
    return result;
}
}

// ==================== V3 ====================
namespace v3 {
inline bool eq(const std::string& s, std::size_t as, std::size_t al, std::size_t bs, std::size_t bl) {
    if (al!=bl) return false;
    for (std::size_t i=0;i<al;++i) if (s[as+i]!=s[bs+i]) return false;
    return true;
}
std::string normalize(std::string text) {
    if (text.empty()) return text;
    std::size_t w = 0;
    bool ps = false;
    for (std::size_t r = 0; r < text.size(); ++r) {
        unsigned char ch = (unsigned char)text[r];
        if (std::isspace(ch)) {
            if (w > 0 && !ps) { text[w++]=' '; ps=true; }
            continue;
        }
        if (!is_printable_ascii(ch)) continue;
        char o = (char)std::tolower(ch);
        if (std::ispunct((unsigned char)o)) o = ',';
        text[w++] = o; ps = false;
    }
    if (w>0 && text[w-1]==' ') --w;
    text.resize(w);
    if (text.empty()) return text;
    std::size_t r = 0; w = 0;
    std::size_t pws = std::string::npos, pwl = 0;
    while (r < text.size()) {
        std::size_t ds = r;
        while (r<text.size() && (text[r]==' '||text[r]==',')) ++r;
        std::size_t dl = r - ds;
        if (r >= text.size()) break;
        std::size_t ws = r;
        while (r<text.size() && text[r]!=' '&&text[r]!=',') ++r;
        std::size_t wl = r - ws;
        const bool dup = pws!=std::string::npos && dl==1 && text[ds]==' ' && eq(text, pws, pwl, ws, wl);
        if (dup) continue;
        for (std::size_t i=0;i<dl;++i) text[w++] = text[ds+i];
        std::size_t nws = w;
        for (std::size_t i=0;i<wl;++i) text[w++] = text[ws+i];
        pws = nws; pwl = wl;
    }
    text.resize(w);
    return text;
}
}

// ==================== V4 ====================
namespace v4 {
std::string dedup(const std::string& n) {
    std::string r; r.reserve(n.size());
    std::string prev;
    auto it = n.begin();
    while (it != n.end()) {
        auto db = it;
        while (it!=n.end() && (*it==' '||*it==',')) ++it;
        if (it==n.end()) break;
        auto wb = it;
        while (it!=n.end() && *it!=' ' && *it!=',') ++it;
        std::string d(db, wb);
        std::string cw(wb, it);
        if (!prev.empty() && d==" " && cw==prev) continue;
        r += d; r += cw; prev = cw;
    }
    return r;
}
std::string normalize(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) -> char {
        if (std::isspace(ch)) return ' ';
        if (ch<32||ch>126) return '\0';
        char o = (char)std::tolower(ch);
        if (std::ispunct((unsigned char)o)) return ',';
        return o;
    });
    text.erase(std::remove(text.begin(), text.end(), '\0'), text.end());
    text.erase(std::unique(text.begin(), text.end(), [](char a, char b){ return a==' '&&b==' '; }), text.end());
    if (!text.empty() && text.front()==' ') text.erase(text.begin());
    if (!text.empty() && text.back()==' ') text.pop_back();
    return dedup(text);
}
}

// ==================== V5 ====================
namespace v5 {
std::string normalize(std::string text) {
    if (text.empty()) return text;
    char* const s = text.data();
    char* const e = s + text.size();
    const char* r = s; char* w = s;
    bool ps = false;
    while (r < e) {
        unsigned char ch = (unsigned char)*r++;
        if (std::isspace(ch)) {
            if (w != s && !ps) { *w++=' '; ps=true; }
            continue;
        }
        if (!is_printable_ascii(ch)) continue;
        char o = (char)std::tolower(ch);
        if (std::ispunct((unsigned char)o)) o=',';
        *w++ = o; ps = false;
    }
    if (w != s && *(w-1)==' ') --w;
    std::size_t nl = (std::size_t)(w - s);
    if (nl == 0) { text.resize(0); return text; }
    char* rr = s; char* const re = s + nl; char* ww = s;
    const char* pw = nullptr; std::size_t pl = 0;
    while (rr < re) {
        char* ds = rr;
        while (rr<re && (*rr==' '||*rr==',')) ++rr;
        std::size_t dl = (std::size_t)(rr - ds);
        if (rr >= re) break;
        char* wst = rr;
        while (rr<re && *rr!=' '&&*rr!=',') ++rr;
        std::size_t wl = (std::size_t)(rr - wst);
        const bool dup = pw && dl==1 && *ds==' ' && pl==wl && std::memcmp(pw, wst, wl)==0;
        if (dup) continue;
        if (dl>0 && ww!=ds) std::memmove(ww, ds, dl);
        ww += dl;
        const char* nw = ww;
        if (wl>0 && ww!=wst) std::memcpy(ww, wst, wl);
        ww += wl;
        pw = nw; pl = wl;
    }
    text.resize((std::size_t)(ww - s));
    return text;
}
}

// ==================== V6 ====================
namespace v6 {
char* normalize_chunk(char* const cs, const char* const ce) {
    const char* r = cs; char* w = cs;
    bool ps = false;
    while (r < ce) {
        unsigned char ch = (unsigned char)*r++;
        if (std::isspace(ch)) {
            if (!ps) { *w++=' '; ps=true; }
            continue;
        }
        if (!is_printable_ascii(ch)) continue;
        char o = (char)std::tolower(ch);
        if (std::ispunct((unsigned char)o)) o=',';
        *w++ = o; ps = false;
    }
    return w;
}
std::string normalize(std::string text) {
    if (text.empty()) return text;
    unsigned int hw = std::thread::hardware_concurrency();
    if (hw == 0) hw = 4;
    std::size_t tc = std::min<std::size_t>(hw, std::max<std::size_t>(1, text.size()/(1<<20)));
    if (tc == 0) tc = 1;
    char* const s = text.data();
    char* const e = s + text.size();
    std::vector<char*> borders(tc+1);
    borders[0] = s; borders[tc] = e;
    for (std::size_t t=1; t<tc; ++t) {
        char* b = s + (text.size()*t)/tc;
        while (b < e) {
            unsigned char c = (unsigned char)*b;
            if (std::isspace(c)||std::ispunct(c)||!is_printable_ascii(c)) break;
            ++b;
        }
        borders[t] = b;
    }
    std::vector<char*> ne(tc);
    if (tc == 1) {
        ne[0] = normalize_chunk(borders[0], borders[1]);
    } else {
        std::vector<std::thread> th; th.reserve(tc);
        for (std::size_t t=0;t<tc;++t) {
            th.emplace_back([t, &borders, &ne](){ ne[t] = normalize_chunk(borders[t], borders[t+1]); });
        }
        for (auto& x:th) x.join();
    }
    char* head = ne[0];
    for (std::size_t t=1;t<tc;++t) {
        std::size_t len = (std::size_t)(ne[t] - borders[t]);
        if (len > 0) { std::memmove(head, borders[t], len); head += len; }
    }
    std::size_t ml = (std::size_t)(head - s);

    char* r = s; char* const re = s + ml; char* w = s;
    bool ps = true;
    while (r < re) {
        char c = *r++;
        if (c == ' ') { if (!ps) { *w++=' '; ps=true; } }
        else { *w++ = c; ps = false; }
    }
    if (w > s && *(w-1)==' ') --w;
    std::size_t nl = (std::size_t)(w - s);
    if (nl == 0) { text.resize(0); return text; }

    char* rr = s; char* const rre = s + nl; char* ww = s;
    const char* pw = nullptr; std::size_t pl = 0;
    while (rr < rre) {
        char* ds = rr;
        while (rr<rre && (*rr==' '||*rr==',')) ++rr;
        std::size_t dl = (std::size_t)(rr - ds);
        if (rr >= rre) break;
        char* wst = rr;
        while (rr<rre && *rr!=' '&&*rr!=',') ++rr;
        std::size_t wl = (std::size_t)(rr - wst);
        const bool dup = pw && dl==1 && *ds==' ' && pl==wl && std::memcmp(pw, wst, wl)==0;
        if (dup) continue;
        if (dl>0 && ww!=ds) std::memmove(ww, ds, dl);
        ww += dl;
        const char* nw = ww;
        if (wl>0 && ww!=wst) std::memcpy(ww, wst, wl);
        ww += wl;
        pw = nw; pl = wl;
    }
    text.resize((std::size_t)(ww - s));
    return text;
}
}

// ==================== V7 ====================
namespace v7 {
inline __m256i in_range(__m256i v, unsigned char lo, unsigned char hi) {
    __m256i vlo=_mm256_set1_epi8((char)lo), vhi=_mm256_set1_epi8((char)hi);
    __m256i gl=_mm256_cmpeq_epi8(v, _mm256_max_epu8(v, vlo));
    __m256i lh=_mm256_cmpeq_epi8(v, _mm256_min_epu8(v, vhi));
    return _mm256_and_si256(gl, lh);
}
__attribute__((target("avx2"))) std::string normalize(const std::string& input) {
    if (input.empty()) return {};
    std::size_t n = input.size();
    std::unique_ptr<char[]> buf(new char[n]);
    const char* src = input.data();
    char* dst = buf.get();
    const __m256i v_sp=_mm256_set1_epi8(' '), v_cm=_mm256_set1_epi8(','),
                  v_20=_mm256_set1_epi8(0x20), v_tb=_mm256_set1_epi8('\t'),
                  v_lf=_mm256_set1_epi8('\n'), v_cr=_mm256_set1_epi8('\r'),
                  v_vt=_mm256_set1_epi8(0x0B), v_ff=_mm256_set1_epi8(0x0C);
    std::size_t i=0, ve = n & ~std::size_t(31);
    for (; i<ve; i+=32) {
        __m256i v = _mm256_loadu_si256((const __m256i*)(src+i));
        __m256i ws = _mm256_cmpeq_epi8(v, v_sp);
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_tb));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_lf));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_cr));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_vt));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_ff));
        __m256i pr = in_range(v, 32, 126);
        __m256i up = in_range(v, 'A', 'Z');
        __m256i vl = _mm256_or_si256(v, _mm256_and_si256(up, v_20));
        __m256i vw = _mm256_blendv_epi8(vl, v_sp, ws);
        __m256i pu = in_range(vw, 0x21, 0x2F);
        pu = _mm256_or_si256(pu, in_range(vw, 0x3A, 0x40));
        pu = _mm256_or_si256(pu, in_range(vw, 0x5B, 0x60));
        pu = _mm256_or_si256(pu, in_range(vw, 0x7B, 0x7E));
        __m256i vp = _mm256_blendv_epi8(vw, v_cm, pu);
        __m256i valid = _mm256_or_si256(ws, pr);
        __m256i vf = _mm256_and_si256(vp, valid);
        _mm256_storeu_si256((__m256i*)(dst+i), vf);
    }
    for (; i<n; ++i) {
        unsigned char ch = (unsigned char)src[i];
        char c;
        if (std::isspace(ch)) c = ' ';
        else if (ch<32||ch>126) c = 0;
        else { c = (char)std::tolower(ch); if (std::ispunct((unsigned char)c)) c=','; }
        dst[i] = c;
    }
    char* rd = buf.get(); char* red = buf.get()+n; char* wr = buf.get();
    bool ps = true;
    while (rd<red) {
        char c = *rd++;
        if (c==0) continue;
        if (c==' ') { if (!ps) { *wr++=' '; ps=true; } }
        else { *wr++=c; ps=false; }
    }
    if (wr>buf.get() && *(wr-1)==' ') --wr;
    std::size_t nl = (std::size_t)(wr-buf.get());
    if (nl == 0) return {};
    char* rr = buf.get(); char* rre = buf.get()+nl; char* ww = buf.get();
    const char* pw = nullptr; std::size_t pl = 0;
    while (rr<rre) {
        char* ds = rr;
        while (rr<rre && (*rr==' '||*rr==',')) ++rr;
        std::size_t dl = (std::size_t)(rr-ds);
        if (rr>=rre) break;
        char* wst = rr;
        while (rr<rre && *rr!=' '&&*rr!=',') ++rr;
        std::size_t wl = (std::size_t)(rr-wst);
        const bool dup = pw && dl==1 && *ds==' ' && pl==wl && std::memcmp(pw,wst,wl)==0;
        if (dup) continue;
        if (dl>0 && ww!=ds) std::memmove(ww, ds, dl);
        ww += dl;
        const char* nw = ww;
        std::memcpy(ww, wst, wl);
        ww += wl;
        pw = nw; pl = wl;
    }
    return std::string(buf.get(), (std::size_t)(ww-buf.get()));
}
}

// ==================== main ====================
int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: %s <file> <version 1..7> <runs>\n", argv[0]);
        return 1;
    }
    const std::string path = argv[1];
    const int version = std::atoi(argv[2]);
    const int runs = std::atoi(argv[3]);

    std::ifstream f(path);
    std::ostringstream buf;
    buf << f.rdbuf();
    std::string text = buf.str();
    f.close();

    // size label z nazwy pliku
    std::string label = path;
    auto slash = label.find_last_of('/');
    if (slash != std::string::npos) label = label.substr(slash+1);

    for (int r = 1; r <= runs; ++r) {
        auto t0 = std::chrono::steady_clock::now();
        std::string out;
        switch (version) {
            case 1: out = v1::normalize(text); break;
            case 2: out = v2::normalize(text); break;
            case 3: out = v3::normalize(text); break;
            case 4: out = v4::normalize(text); break;
            case 5: out = v5::normalize(text); break;
            case 6: out = v6::normalize(text); break;
            case 7: out = v7::normalize(text); break;
            default: std::fprintf(stderr, "bad version\n"); return 2;
        }
        auto t1 = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
        // CSV: version,size,run,time_ms,out_len
        std::printf("%d,%s,%d,%.3f,%zu\n", version, label.c_str(), r, ms, out.size());
    }
    return 0;
}
