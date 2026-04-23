#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

inline bool is_printable_ascii(unsigned char ch) {
    return ch >= 32 && ch <= 126;
}

std::string remove_adjacent_duplicate_words(const std::string& text) {
    std::string result;
    result.reserve(text.size());
    std::string prev_word;

    std::size_t i = 0;
    while (i < text.size()) {
        std::size_t delims_start = i;
        while (i < text.size() && (text[i] == ' ' || text[i] == ',')) {
            ++i;
        }
        std::string delims = text.substr(delims_start, i - delims_start);

        if (i >= text.size()) {
            break;
        }

        std::size_t word_start = i;
        while (i < text.size() && text[i] != ' ' && text[i] != ',') {
            ++i;
        }
        std::string word = text.substr(word_start, i - word_start);

        const bool duplicate = (delims == " ") && (word == prev_word);
        if (duplicate) {
            continue;
        }

        result += delims;
        result += word;
        prev_word = std::move(word);
    }
    return result;
}

std::string normalize_text_v1(const std::string& input) {
    std::string text = input;

    text.erase(std::remove_if(text.begin(), text.end(), [](unsigned char c) {
        return !is_printable_ascii(c) && !std::isspace(c);
    }), text.end());

    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) -> char {
        if (std::isspace(c)) return ' ';
        return static_cast<char>(std::tolower(c));
    });

    std::replace_if(text.begin(), text.end(), [](unsigned char c) {
        return std::ispunct(c);
    }, ',');

    text.erase(std::unique(text.begin(), text.end(), [](char a, char b) {
        return a == ' ' && b == ' ';
    }), text.end());

    if (!text.empty() && text.front() == ' ') {
        text.erase(text.begin());
    }
    if (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }

    return remove_adjacent_duplicate_words(text);
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out1" + input.substr(dot)
        : input + "_out1";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v1(text);
    outFile.close();

    return 0;
}
