#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

inline bool is_printable_ascii(unsigned char ch) {
    return ch >= 32 && ch <= 126;
}

char* normalize_chunk_inplace(char* const chunk_start, const char* const chunk_end) {
    const char* read = chunk_start;
    char* write = chunk_start;
    bool previous_was_space = false;

    while (read < chunk_end) {
        unsigned char ch = static_cast<unsigned char>(*read++);

        if (std::isspace(ch)) {
            if (!previous_was_space) {
                *write++ = ' ';
                previous_was_space = true;
            }
            continue;
        }

        if (!is_printable_ascii(ch)) {
            continue;
        }

        char out = static_cast<char>(std::tolower(ch));
        if (std::ispunct(static_cast<unsigned char>(out))) {
            out = ',';
        }
        *write++ = out;
        previous_was_space = false;
    }
    return write;
}

std::string normalize_text_v6(std::string text) {
    if (text.empty()) {
        return text;
    }

    unsigned int hw = std::thread::hardware_concurrency();
    if (hw == 0) hw = 4;

    std::size_t thread_count = std::min<std::size_t>(
        static_cast<std::size_t>(hw),
        std::max<std::size_t>(1, text.size() / (1 << 20)));
    if (thread_count == 0) thread_count = 1;

    char* const start = text.data();
    char* const end_ptr = start + text.size();

    std::vector<char*> borders(thread_count + 1);
    borders[0] = start;
    borders[thread_count] = end_ptr;
    for (std::size_t t = 1; t < thread_count; ++t) {
        char* b = start + (text.size() * t) / thread_count;
        while (b < end_ptr) {
            unsigned char c = static_cast<unsigned char>(*b);
            if (std::isspace(c) || std::ispunct(c) || !is_printable_ascii(c)) {
                break;
            }
            ++b;
        }
        borders[t] = b;
    }

    std::vector<char*> new_ends(thread_count);

    if (thread_count == 1) {
        new_ends[0] = normalize_chunk_inplace(borders[0], borders[1]);
    } else {
        std::vector<std::thread> threads;
        threads.reserve(thread_count);
        for (std::size_t t = 0; t < thread_count; ++t) {
            threads.emplace_back([t, &borders, &new_ends]() {
                new_ends[t] = normalize_chunk_inplace(borders[t], borders[t + 1]);
            });
        }
        for (auto& th : threads) {
            th.join();
        }
    }

    char* head = new_ends[0];
    for (std::size_t t = 1; t < thread_count; ++t) {
        std::size_t len = static_cast<std::size_t>(new_ends[t] - borders[t]);
        if (len > 0) {
            std::memmove(head, borders[t], len);
            head += len;
        }
    }
    const std::size_t merged_len = static_cast<std::size_t>(head - start);

    char* r = start;
    char* const r_end = start + merged_len;
    char* w = start;
    bool prev_space = true;

    while (r < r_end) {
        char c = *r++;
        if (c == ' ') {
            if (!prev_space) {
                *w++ = ' ';
                prev_space = true;
            }
        } else {
            *w++ = c;
            prev_space = false;
        }
    }
    if (w > start && *(w - 1) == ' ') --w;
    const std::size_t norm_len = static_cast<std::size_t>(w - start);
    if (norm_len == 0) {
        text.resize(0);
        return text;
    }

    char* rd = start;
    char* const rd_end = start + norm_len;
    char* wd = start;
    const char* prev_word = nullptr;
    std::size_t prev_len = 0;

    while (rd < rd_end) {
        char* d_start = rd;
        while (rd < rd_end && (*rd == ' ' || *rd == ',')) ++rd;
        const std::size_t d_len = static_cast<std::size_t>(rd - d_start);

        if (rd >= rd_end) break;

        char* word_start = rd;
        while (rd < rd_end && *rd != ' ' && *rd != ',') ++rd;
        const std::size_t word_len = static_cast<std::size_t>(rd - word_start);

        const bool dup =
            prev_word != nullptr &&
            d_len == 1 &&
            *d_start == ' ' &&
            prev_len == word_len &&
            std::memcmp(prev_word, word_start, word_len) == 0;

        if (dup) continue;

        if (d_len > 0 && wd != d_start) {
            std::memmove(wd, d_start, d_len);
        }
        wd += d_len;
        const char* new_word = wd;
        if (word_len > 0 && wd != word_start) {
            std::memcpy(wd, word_start, word_len);
        }
        wd += word_len;
        prev_word = new_word;
        prev_len = word_len;
    }

    text.resize(static_cast<std::size_t>(wd - start));
    return text;
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out6" + input.substr(dot)
        : input + "_out6";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v6(std::move(text));
    outFile.close();

    return 0;
}
