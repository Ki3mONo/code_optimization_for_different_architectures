#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>

inline bool is_printable_ascii(unsigned char ch) {
    return ch >= 32 && ch <= 126;
}

inline bool equal_ranges(const std::string& s,
                         std::size_t a_start,
                         std::size_t a_len,
                         std::size_t b_start,
                         std::size_t b_len) {
    if (a_len != b_len) {
        return false;
    }
    for (std::size_t i = 0; i < a_len; ++i) {
        if (s[a_start + i] != s[b_start + i]) {
            return false;
        }
    }
    return true;
}

std::string normalize_text_v3(std::string text) {
    if (text.empty()) {
        return text;
    }

    std::size_t write = 0;
    bool previous_was_space = false;

    for (std::size_t read = 0; read < text.size(); ++read) {
        unsigned char ch = static_cast<unsigned char>(text[read]);

        if (std::isspace(ch)) {
            if (write > 0 && !previous_was_space) {
                text[write++] = ' ';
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

        text[write++] = out;
        previous_was_space = false;
    }

    if (write > 0 && text[write - 1] == ' ') {
        --write;
    }
    text.resize(write);

    if (text.empty()) {
        return text;
    }

    std::size_t read = 0;
    write = 0;
    std::size_t prev_word_start = std::string::npos;
    std::size_t prev_word_len = 0;

    while (read < text.size()) {
        std::size_t delimiters_start = read;
        while (read < text.size() && (text[read] == ' ' || text[read] == ',')) {
            ++read;
        }
        std::size_t delimiters_len = read - delimiters_start;

        if (read >= text.size()) {
            break;
        }

        std::size_t word_start = read;
        while (read < text.size() && text[read] != ' ' && text[read] != ',') {
            ++read;
        }
        std::size_t word_len = read - word_start;

        const bool duplicate_after_single_space =
            prev_word_start != std::string::npos &&
            delimiters_len == 1 &&
            text[delimiters_start] == ' ' &&
            equal_ranges(text, prev_word_start, prev_word_len, word_start, word_len);

        if (duplicate_after_single_space) {
            continue;
        }

        for (std::size_t i = 0; i < delimiters_len; ++i) {
            text[write++] = text[delimiters_start + i];
        }

        std::size_t new_word_start = write;
        for (std::size_t i = 0; i < word_len; ++i) {
            text[write++] = text[word_start + i];
        }

        prev_word_start = new_word_start;
        prev_word_len = word_len;
    }

    text.resize(write);
    return text;
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out3" + input.substr(dot)
        : input + "_out3";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v3(std::move(text));
    outFile.close();

    return 0;
}
