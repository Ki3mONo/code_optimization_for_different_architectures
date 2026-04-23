#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

inline bool is_printable_ascii(unsigned char ch) {
    return ch >= 32 && ch <= 126;
}

std::string normalize_text_v5(std::string text) {
    if (text.empty()) {
        return text;
    }

    char* const start = text.data();
    char* const input_end = start + text.size();

    const char* read = start;
    char* write = start;
    bool previous_was_space = false;

    while (read < input_end) {
        unsigned char ch = static_cast<unsigned char>(*read++);

        if (std::isspace(ch)) {
            if (write != start && !previous_was_space) {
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

    if (write != start && *(write - 1) == ' ') {
        --write;
    }

    const std::size_t normalized_len = static_cast<std::size_t>(write - start);
    if (normalized_len == 0) {
        text.resize(0);
        return text;
    }

    char* r = start;
    char* const r_end = start + normalized_len;
    char* w = start;
    const char* prev_word = nullptr;
    std::size_t prev_len = 0;

    while (r < r_end) {
        char* d_start = r;
        while (r < r_end && (*r == ' ' || *r == ',')) {
            ++r;
        }
        const std::size_t d_len = static_cast<std::size_t>(r - d_start);

        if (r >= r_end) {
            break;
        }

        char* word_start = r;
        while (r < r_end && *r != ' ' && *r != ',') {
            ++r;
        }
        const std::size_t word_len = static_cast<std::size_t>(r - word_start);

        const bool is_dup =
            prev_word != nullptr &&
            d_len == 1 &&
            *d_start == ' ' &&
            prev_len == word_len &&
            std::memcmp(prev_word, word_start, word_len) == 0;

        if (is_dup) {
            continue;
        }

        if (d_len > 0 && w != d_start) {
            std::memmove(w, d_start, d_len);
        }
        w += d_len;

        const char* new_word = w;
        if (word_len > 0 && w != word_start) {
            std::memcpy(w, word_start, word_len);
        }
        w += word_len;

        prev_word = new_word;
        prev_len = word_len;
    }

    text.resize(static_cast<std::size_t>(w - start));
    return text;
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out5" + input.substr(dot)
        : input + "_out5";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v5(std::move(text));
    outFile.close();

    return 0;
}
