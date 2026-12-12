# ML-KEM clean implementation

This directory contains an adapted ML-KEM (FIPS 203) implementation covering
ML-KEM-512, ML-KEM-768 and ML-KEM-1024.

- Source: PQClean `crypto_kem/ml-kem-{512,768,1024}/clean` (https://github.com/PQClean/PQClean)
- Original algorithm: CRYSTALS-Kyber reference implementation (public domain)
- SHA3/SHAKE: adapted from PQClean `common/fips202.c` / TweetFIPS202 (public domain)
- Changes: symbols renamed to `hmlkem<parameter set>_*`; SHAKE state uses
  fixed-size storage instead of heap allocation; randomness comes from
  `hgetrandom`; the three parameter sets share one parameterized source
  (`impl.h` plus `namespace512.h`/`namespace1024.h`).

When adding an internal symbol to the shared sources, also add its rename
mapping to `namespace512.h`/`namespace1024.h` and its `#undef` to
`variant_reset.h`.

The ML-KEM code is compatible with the MIT-licensed project; upstream code is
distributed under CC0/public-domain terms.
