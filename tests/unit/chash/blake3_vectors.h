#ifndef TESTS_UNIT_CHASH_BLAKE3_VECTORS_H
#define TESTS_UNIT_CHASH_BLAKE3_VECTORS_H

#include <cstdint>
#include <string>
#include <vector>

// The results are longer than the 32 bytes of a hash: BLAKE3 can give as many as it is asked for.
struct Blake3Vector {
    std::string input;
    std::string hash;
    std::string keyedHash;
    std::string derivedHash;
};

// The key and the context that the vectors were made with
inline constexpr char BLAKE3_VECTORS_KEY[] = "whats the Elvish word for friend";
inline constexpr char BLAKE3_VECTORS_CONTEXT[] = "BLAKE3 2019-12-27 16:29:52 test vectors context";

std::vector<Blake3Vector> readBlake3Vectors();

std::string toHex(const std::vector<uint8_t>& bytes);

#endif // TESTS_UNIT_CHASH_BLAKE3_VECTORS_H
