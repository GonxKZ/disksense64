#include <doctest/doctest.h>

#include "tests/unit/chash/blake3_vectors.h"
#include "third_party/blake3/blake3.h"

// blake3_dispatch.c shows these two names when it is built with BLAKE3_TESTING
extern "C" {
extern int g_cpu_features;
int get_cpu_features(void);
}

static std::string finish(const blake3_hasher& hasher, size_t bytes) {
    std::vector<uint8_t> result(bytes);
    blake3_hasher_finalize(&hasher, result.data(), result.size());
    return toHex(result);
}

static void checkVectors() {
    for (const auto& [input, hash, keyedHash, derivedHash] : readBlake3Vectors()) {
        CAPTURE(input.size());
        blake3_hasher hasher;

        blake3_hasher_init(&hasher);
        blake3_hasher_update(&hasher, input.data(), input.size());
        CHECK(finish(hasher, hash.size() / 2) == hash);

        blake3_hasher_init_keyed(&hasher, reinterpret_cast<const uint8_t*>(BLAKE3_VECTORS_KEY));
        blake3_hasher_update(&hasher, input.data(), input.size());
        CHECK(finish(hasher, keyedHash.size() / 2) == keyedHash);

        blake3_hasher_init_derive_key(&hasher, BLAKE3_VECTORS_CONTEXT);
        blake3_hasher_update(&hasher, input.data(), input.size());
        CHECK(finish(hasher, derivedHash.size() / 2) == derivedHash);
    }
}

TEST_CASE("every set of instructions of this processor gives the official results") {
    // The numbers are the ones of enum cpu_feature, in blake3_dispatch.c
    struct Set {
        const char* name;
        int features;
    };
    const int available = get_cpu_features();
    int tested = 0;
    for (const auto& [name, features] :
         {Set{"none", 0}, Set{"SSE2", 1}, Set{"SSE4.1", 1 + 2 + 4}, Set{"AVX2", 1 + 2 + 4 + 8 + 16},
          Set{"AVX-512", 1 + 2 + 4 + 8 + 16 + 32 + 64}}) {
        if ((available & features) != features) {
            MESSAGE("this processor does not have ", name);
            continue;
        }
        CAPTURE(name);
        g_cpu_features = features;
        checkVectors();
        ++tested;
    }
    CHECK(tested >= 2); // every 64-bit x86 has SSE2
}
