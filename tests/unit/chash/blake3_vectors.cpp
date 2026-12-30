#include "tests/unit/chash/blake3_vectors.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

std::vector<Blake3Vector> readBlake3Vectors() {
    std::ifstream file(BLAKE3_VECTORS_FILE);
    std::vector<Blake3Vector> vectors;
    for (std::string line; std::getline(file, line);) {
        if (line.starts_with('#'))
            continue;
        std::istringstream fields(line);
        size_t length = 0;
        Blake3Vector vector;
        if (!(fields >> length >> vector.hash >> vector.keyedHash >> vector.derivedHash))
            throw std::runtime_error("this is not a vector: " + line);
        for (size_t i = 0; i < length; ++i)
            vector.input.push_back(static_cast<char>(i % 251));
        vectors.push_back(vector);
    }
    return vectors;
}

std::string toHex(const std::vector<uint8_t>& bytes) {
    static constexpr char DIGITS[] = "0123456789abcdef";
    std::string text;
    for (const uint8_t byte : bytes) {
        text += DIGITS[byte >> 4];
        text += DIGITS[byte & 0xF];
    }
    return text;
}
