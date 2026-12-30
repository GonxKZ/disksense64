# BLAKE3

- Version: 1.8.9
- Origin: <https://github.com/BLAKE3-team/BLAKE3>, commit `3d2992d47ca48a023da9f20dd458d1dadc3ab895`
- License: CC0-1.0, in [LICENSE_CC0](LICENSE_CC0). It can also be used under Apache-2.0, in [LICENSE_A2](LICENSE_A2),
  with the LLVM exception or without it, in [LICENSE_A2LLVM](LICENSE_A2LLVM). By Jack O'Connor, Jean-Philippe
  Aumasson, Samuel Neves and Zooko Wilcox-O'Hearn
- Used by: both programs, to tell the files with the same content

The code comes from the `c` folder and the licences from the root, all without changes. [SHA256SUMS](SHA256SUMS) has the
SHA-256 of each file, and the test `blake3_copy` checks them.

Two things are left out:

- The assembly. It does the same as the files with `sse2`, `sse41`, `avx2` and `avx512` in their name, somewhat faster,
  but the sanitizers cannot see what it reads. Up to 1.8.8 it read past the end of the content.
- The code for ARM, because nothing here builds it. There BLAKE3 works with its portable code.
