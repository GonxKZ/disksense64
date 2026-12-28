#include <doctest/doctest.h>

#include <algorithm>

#include "libs/chash/blake3.h"
#include "tests/unit/chash/blake3_vectors.h"

static std::string hash(const std::string& input, size_t bytes, size_t piece) {
    BLAKE3_HASH_STATE state;
    blake3_hash_init(&state);
    for (size_t done = 0; done < input.size(); done += piece)
        blake3_hash_update(&state, input.data() + done, std::min(piece, input.size() - done));
    std::vector<uint8_t> result(bytes);
    blake3_hash_finalize(&state, result.data(), result.size());
    return toHex(result);
}

static std::string keyedHash(const std::string& input, size_t bytes) {
    BLAKE3_HASH_STATE state;
    blake3_hash_init_keyed(&state, reinterpret_cast<const uint8_t*>(BLAKE3_VECTORS_KEY));
    blake3_hash_update(&state, input.data(), input.size());
    std::vector<uint8_t> result(bytes);
    blake3_hash_finalize_xof(&state, result.data(), result.size());
    return toHex(result);
}

TEST_CASE("the results are the ones of the official vectors") {
    const auto vectors = readBlake3Vectors();
    REQUIRE(vectors.size() == 35);

    for (const auto& vector : vectors) {
        CAPTURE(vector.input.size());
        const size_t bytes = vector.hash.size() / 2;
        CHECK(hash(vector.input, bytes, vector.input.size() + 1) == vector.hash);
        CHECK(hash(vector.input, BLAKE3_OUT_LEN, vector.input.size() + 1) == vector.hash.substr(0, 64));
        CHECK(keyedHash(vector.input, bytes) == vector.keyedHash);
    }
}

TEST_CASE("it does not matter in how many pieces the content comes") {
    for (const auto& vector : readBlake3Vectors()) {
        for (const size_t piece : {size_t{1}, size_t{63}, size_t{1024}, size_t{65536}}) {
            CAPTURE(vector.input.size());
            CAPTURE(piece);
            CHECK(hash(vector.input, BLAKE3_OUT_LEN, piece) == vector.hash.substr(0, 64));
        }
    }
}

TEST_CASE("zeros at the end change the result") {
    const std::string text = "abc";
    CHECK(hash(text, BLAKE3_OUT_LEN, 64) == "6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85");
    CHECK(hash(text + '\0', BLAKE3_OUT_LEN, 64) != hash(text, BLAKE3_OUT_LEN, 64));
    CHECK(hash(text + '\0' + '\0', BLAKE3_OUT_LEN, 64) != hash(text + '\0', BLAKE3_OUT_LEN, 64));
}
