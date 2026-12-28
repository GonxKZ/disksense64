#include <doctest/doctest.h>

#include <cstdint>

// The header does not say that these are C functions
extern "C" {
#include "libs/phash/phash.h"
}

TEST_CASE("the distance is the number of bits that differ") {
    CHECK(phash_hamming_distance(0, 0) == 0);
    CHECK(phash_hamming_distance(0b1011, 0b0010) == 2);
    CHECK(phash_hamming_distance(0, UINT64_MAX) == 64);
}

TEST_CASE("two hashes are similar up to the threshold, included") {
    CHECK(phash_is_similar(0b111, 0, 3) == 1);
    CHECK(phash_is_similar(0b111, 0, 2) == 0);
}

TEST_CASE("an image without data or size is an error") {
    const uint8_t pixel = 128;
    uint64_t hash = 0;

    CHECK(phash_image(nullptr, 1, 1, &hash) != 0);
    CHECK(phash_image(&pixel, 0, 1, &hash) != 0);
    CHECK(phash_image(&pixel, 1, -1, &hash) != 0);
    CHECK(phash_image(&pixel, 1, 1, nullptr) != 0);
}
