# SLH-DSA implementation

This directory contains a compact SLH-DSA (FIPS 205) implementation covering
all twelve standard parameter sets: SHA2 and SHAKE variants of 128s/128f,
192s/192f and 256s/256f. All parameter sets share one runtime-parameterized
implementation.

- Algorithms: FIPS 205 WOTS+, FORS, XMSS and hypertree.
- Hash functions: hcrypto SHA-256/SHA-512/SHAKE256 (`hsha`), with
  MGF1 and HMAC built on the same primitives.
- Encodings: FIPS 205 raw byte formats for public key, secret key and
  signature. The secret key is `SK.seed || SK.prf || PK.seed || PK.root`,
  the key generation seed is `SK.seed || SK.prf || PK.seed`.
- Addresses: both the 32-byte SHAKE format and the 22-byte compressed SHA2
  format are supported.
- Randomness: `hgetrandom` for key generation and randomized signing;
  `_sign_derand` accepts a caller-provided `opt_rand` (passing `PK.seed`
  selects the FIPS 205 deterministic variant).
- Context: `_sign_ctx`/`_sign_ctx_derand`/`_verify_ctx` encode the message as
  `M' = 0x00 || len(ctx) || ctx || M` with `len(ctx) ≤ 255`; the original
  entries are equivalent to the context variants with an empty context.
- Workspaces holding secret or intermediate values are cleared before being
  released.

The code is written for this project and is MIT licensed.
