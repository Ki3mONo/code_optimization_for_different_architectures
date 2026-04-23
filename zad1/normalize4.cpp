#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>

std::string remove_consecutive_duplicate_words(const std::string& normalized) {
    std::string result;
    result.reserve(normalized.size());

    std::string previous_word;

    auto it = normalized.begin();
    while (it != normalized.end()) {
        auto delimiters_begin = it;
        while (it != normalized.end() && (*it == ' ' || *it == ',')) {
            ++it;
        }

        if (it == normalized.end()) {
            break;
        }

        auto word_begin = it;
        while (it != normalized.end() && *it != ' ' && *it != ',') {
            ++it;
        }
        auto word_end = it;

        std::string delimiters(delimiters_begin, word_begin);
        std::string current_word(word_begin, word_end);

        const bool duplicate_after_single_space =
            !previous_word.empty() &&
            delimiters == " " &&
            current_word == previous_word;

        if (!duplicate_after_single_space) {
            result += delimiters;
            result += current_word;
            previous_word = current_word;
        }
    }

    return result;
}

std::string normalize_text_v4(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) -> char {
        if (std::isspace(ch)) {
            return ' ';
        }
        if (ch < 32 || ch > 126) {
            return '\0';
        }

        char out = static_cast<char>(std::tolower(ch));
        if (std::ispunct(static_cast<unsigned char>(out))) {
            return ',';
        }
        return out;
    });

    text.erase(std::remove(text.begin(), text.end(), '\0'), text.end());

    text.erase(std::unique(text.begin(), text.end(), [](char a, char b) {
                   return a == ' ' && b == ' ';
               }),
               text.end());

    if (!text.empty() && text.front() == ' ') {
        text.erase(text.begin());
    }
    if (!text.empty() && text.back() == ' ') {
        text.pop_back();
    }

    return remove_consecutive_duplicate_words(text);
}

int main(int argc, char** argv) {
    const std::string input = argv[1];
    auto dot = input.rfind('.');
    const std::string output = (dot != std::string::npos)
        ? input.substr(0, dot) + "_out4" + input.substr(dot)
        : input + "_out4";

    std::ifstream inFile(input);
    std::ostringstream buffer;
    buffer << inFile.rdbuf();
    std::string text = buffer.str();
    inFile.close();

    std::ofstream outFile(output);
    outFile << normalize_text_v4(std::move(text));
    outFile.close();

    return 0;
}
