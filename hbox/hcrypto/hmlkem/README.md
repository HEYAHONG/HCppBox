# ML-KEM-768 clean implementation

This directory contains an adapted ML-KEM-768 (FIPS 203) implementation.

- Source: PQClean `crypto_kem/ml-kem-768/clean` (https://github.com/PQClean/PQClean)
- Original algorithm: CRYSTALS-Kyber reference implementation (public domain)
- SHA3/SHAKE: adapted from PQClean `common/fips202.c` / TweetFIPS202 (public domain)
- Changes: symbols renamed to `hmlkem768_*`; SHAKE state uses fixed-size storage
  instead of heap allocation; randomness comes from `hgetrandom`.

The ML-KEM code is compatible with the MIT-licensed project; upstream code is
distributed under CC0/public-domain terms.
