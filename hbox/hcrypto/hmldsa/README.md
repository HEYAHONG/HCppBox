# ML-DSA implementation

This directory contains a compact ML-DSA (FIPS 204) implementation covering
ML-DSA-44, ML-DSA-65 and ML-DSA-87. The three parameter sets share one
runtime-parameterized implementation.

- Algorithm: FIPS 204, with the NTT and sampling conventions of the
  CRYSTALS-Dilithium reference implementation (public domain).
- SHAKE128/SHAKE256: local incremental Keccak-f[1600] implementation.
- Encodings: FIPS 204 raw byte formats for public key, secret key and
  signature (`pk = rho || t1`, `sk = rho || K || tr || s1 || s2 || t0`,
  `sig = c_tilde || z || h`).
- Randomness: `hgetrandom` for key generation and randomized signing;
  `_derand` entry points accept caller-provided seeds/randomizers.
- External mu: `hmldsa*_mu` computes `mu = SHAKE256(tr || 0x00 || len(ctx) || ctx || M)`
  and `_sign_mu`/`_verify_mu` consume it directly (FIPS 204 external-mu interface).
- HashML-DSA pre-hash: `hmldsa*_prehash_sign`/`_prehash_sign_derand`/`_prehash_verify`
  implement FIPS 204 Algorithms 4/5 with `M' = 0x01 || len(ctx) || ctx || DER(OID) || PH(M)`
  for the approved SHA-2, SHA-3 and SHAKE pre-hash functions.
- Workspaces holding secret or intermediate values are cleared before being
  released.

The code is written for this project and is MIT licensed. The zeta table is a
mathematical constant also used by the public-domain Dilithium reference
implementation.
