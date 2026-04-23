#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>

inline bool is_printable_ascii(unsigned char ch) {
    return ch >= 32 && ch <= 126;
}

inline bool same_word_range(const std::string& s,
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

std::string normalize_text_v2(const std::string& input) {
    std::string normalized;
    normalized.reserve(input.size());

    bool previous_was_space = false;

    for (unsigned char ch : input) {
        if (std::isspace(ch)) {
            if (!normalized.empty() && !previous_was_space) {
                normalized.push_back(' ');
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

        normalized.push_back(out);
        previous_was_space = false;
    }

    if (!normalized.empty() && normalized.front() == ' ') {
        normalized.erase(normalized.begin());
    }
    if (!normalized.empty() && normalized.back() == ' ') {
        normalized.pop_back();
    }

    std::string result;
    result.reserve(normalized.size());

    std::size_t prev_word_start = std::string::npos;
    std::size_t prev_word_len = 0;

    std::size_t i = 0;
    while (i < normalized.size()) {
        std::size_t delimiters_start = i;
        while (i < normalized.size() && (normalized[i] == ' ' || normalized[i] == ',')) {
            ++i;
        }
        std::size_t delimiters_len = i - delimiters_start;

        if (i >= normalized.size()) {
            break;
        }

        std::size_t word_start = i;
        while (i < normalized.size() && normalized[i] != ' ' && normalized[i] != ',') {
            ++i;
        }
        std::size_t word_len = i - word_start;

        const bool duplicate_after_single_space =
            prev_word_start != std::string::npos &&
            delimiters_len == 1 &&
            normalized[delimiters_start] == ' ' &&
            same_word_range(normalized, prev_word_start, prev_word_len, word_start, word_len);

        if (duplicate_after_single_space) {
            continue;
        }

        result.append(normalized, delimiters_start, delimiters_len);
        result.append(normalized, word_start, word_len);
        prev_word_start = word_start;
        prev_word_len = word_len;
    }

    return result;
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out2" + input.substr(dot)
        : input + "_out2";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v2(text);
    outFile.close();

    return 0;
}
