#include "blake3.h"

void blake3_hash_init(BLAKE3_HASH_STATE* state) { blake3_hasher_init(state); }

void blake3_hash_init_keyed(BLAKE3_HASH_STATE* state, const uint8_t key[BLAKE3_KEY_LEN]) {
    blake3_hasher_init_keyed(state, key);
}

void blake3_hash_update(BLAKE3_HASH_STATE* state, const void* input, size_t input_len) {
    blake3_hasher_update(state, input, input_len);
}

void blake3_hash_finalize(const BLAKE3_HASH_STATE* state, uint8_t* out, size_t out_len) {
    blake3_hasher_finalize(state, out, out_len);
}

void blake3_hash_finalize_xof(const BLAKE3_HASH_STATE* state, uint8_t* out, size_t out_len) {
    blake3_hasher_finalize(state, out, out_len);
}
