#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>

#include <immintrin.h>

inline __m256i in_range_epu8(__m256i v, unsigned char lo, unsigned char hi) {
    __m256i vlo = _mm256_set1_epi8(static_cast<char>(lo));
    __m256i vhi = _mm256_set1_epi8(static_cast<char>(hi));
    __m256i ge_lo = _mm256_cmpeq_epi8(v, _mm256_max_epu8(v, vlo));
    __m256i le_hi = _mm256_cmpeq_epi8(v, _mm256_min_epu8(v, vhi));
    return _mm256_and_si256(ge_lo, le_hi);
}

std::string normalize_text_v7(const std::string& input) {
    if (input.empty()) {
        return {};
    }

    const std::size_t n = input.size();
    std::unique_ptr<char[]> buffer(new char[n]);

    const char* src = input.data();
    char* dst = buffer.get();

    const __m256i v_space = _mm256_set1_epi8(' ');
    const __m256i v_comma = _mm256_set1_epi8(',');
    const __m256i v_0x20  = _mm256_set1_epi8(0x20);
    const __m256i v_tab   = _mm256_set1_epi8('\t');
    const __m256i v_lf    = _mm256_set1_epi8('\n');
    const __m256i v_cr    = _mm256_set1_epi8('\r');
    const __m256i v_vt    = _mm256_set1_epi8(0x0B);
    const __m256i v_ff    = _mm256_set1_epi8(0x0C);

    std::size_t i = 0;
    const std::size_t vec_end = n & ~std::size_t(31);

    for (; i < vec_end; i += 32) {
        __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(src + i));

        __m256i ws = _mm256_cmpeq_epi8(v, v_space);
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_tab));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_lf));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_cr));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_vt));
        ws = _mm256_or_si256(ws, _mm256_cmpeq_epi8(v, v_ff));

        __m256i printable = in_range_epu8(v, 32, 126);

        __m256i upper = in_range_epu8(v, 'A', 'Z');
        __m256i v_lower = _mm256_or_si256(v, _mm256_and_si256(upper, v_0x20));

        __m256i v_ws = _mm256_blendv_epi8(v_lower, v_space, ws);

        __m256i punct = in_range_epu8(v_ws, 0x21, 0x2F);
        punct = _mm256_or_si256(punct, in_range_epu8(v_ws, 0x3A, 0x40));
        punct = _mm256_or_si256(punct, in_range_epu8(v_ws, 0x5B, 0x60));
        punct = _mm256_or_si256(punct, in_range_epu8(v_ws, 0x7B, 0x7E));
        __m256i v_punct = _mm256_blendv_epi8(v_ws, v_comma, punct);

        __m256i valid = _mm256_or_si256(ws, printable);
        __m256i v_final = _mm256_and_si256(v_punct, valid);

        _mm256_storeu_si256(reinterpret_cast<__m256i*>(dst + i), v_final);
    }

    for (; i < n; ++i) {
        unsigned char ch = static_cast<unsigned char>(src[i]);
        char c;
        if (std::isspace(ch)) {
            c = ' ';
        } else if (ch < 32 || ch > 126) {
            c = 0;
        } else {
            c = static_cast<char>(std::tolower(ch));
            if (std::ispunct(static_cast<unsigned char>(c))) {
                c = ',';
            }
        }
        dst[i] = c;
    }

    char* read = buffer.get();
    char* read_end = buffer.get() + n;
    char* write = buffer.get();
    bool prev_space = true;
    while (read < read_end) {
        char c = *read++;
        if (c == 0) {
            continue;
        }
        if (c == ' ') {
            if (!prev_space) {
                *write++ = ' ';
                prev_space = true;
            }
        } else {
            *write++ = c;
            prev_space = false;
        }
    }
    if (write > buffer.get() && *(write - 1) == ' ') {
        --write;
    }
    const std::size_t norm_len = static_cast<std::size_t>(write - buffer.get());
    if (norm_len == 0) {
        return {};
    }

    char* rd = buffer.get();
    char* rd_end = buffer.get() + norm_len;
    char* wd = buffer.get();
    char* prev_word_start = nullptr;
    std::size_t prev_word_len = 0;

    while (rd < rd_end) {
        char* delim_start = rd;
        while (rd < rd_end && (*rd == ' ' || *rd == ',')) {
            ++rd;
        }
        std::size_t delim_len = static_cast<std::size_t>(rd - delim_start);

        if (rd >= rd_end) {
            break;
        }

        char* word_start = rd;
        while (rd < rd_end && *rd != ' ' && *rd != ',') {
            ++rd;
        }
        std::size_t word_len = static_cast<std::size_t>(rd - word_start);

        const bool dup =
            prev_word_start != nullptr &&
            delim_len == 1 &&
            *delim_start == ' ' &&
            prev_word_len == word_len &&
            std::memcmp(prev_word_start, word_start, word_len) == 0;

        if (dup) {
            continue;
        }

        if (delim_len > 0) {
            std::memmove(wd, delim_start, delim_len);
            wd += delim_len;
        }
        char* new_word_start = wd;
        std::memmove(wd, word_start, word_len);
        wd += word_len;
        prev_word_start = new_word_start;
        prev_word_len = word_len;
    }

    return std::string(buffer.get(), static_cast<std::size_t>(wd - buffer.get()));
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out7" + input.substr(dot)
        : input + "_out7";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v7(text);
    outFile.close();

    return 0;
}
