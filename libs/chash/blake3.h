#ifndef LIBS_CHASH_BLAKE3_H
#define LIBS_CHASH_BLAKE3_H

// The hash that tells if two files have the same content. The work is done by the official BLAKE3, which also defines
// BLAKE3_OUT_LEN and BLAKE3_KEY_LEN.

#include <stddef.h>
#include <stdint.h>

#include "third_party/blake3/blake3.h"

// Ensure proper C linkage
#ifdef __cplusplus
extern "C" {
#endif

typedef blake3_hasher BLAKE3_HASH_STATE;

void blake3_hash_init(BLAKE3_HASH_STATE* state);
void blake3_hash_update(BLAKE3_HASH_STATE* state, const void* input, size_t input_len);

// The first BLAKE3_OUT_LEN bytes are the hash. BLAKE3 can give as many as it is asked for.
void blake3_hash_finalize(const BLAKE3_HASH_STATE* state, uint8_t* out, size_t out_len);

// Keyed hashing
void blake3_hash_init_keyed(BLAKE3_HASH_STATE* state, const uint8_t key[BLAKE3_KEY_LEN]);

// Extended output
void blake3_hash_finalize_xof(const BLAKE3_HASH_STATE* state, uint8_t* out, size_t out_len);

#ifdef __cplusplus
}
#endif

#endif // LIBS_CHASH_BLAKE3_H
