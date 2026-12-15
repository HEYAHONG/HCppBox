# Falcon clean implementation

This directory contains an adapted Falcon implementation covering
Falcon-512 and Falcon-1024.

- Source: Falcon reference implementation (Falcon 2021-12-03) integer
  floating-point emulation (FPEMU), via PQClean `crypto_sign/falcon-512/clean`
  (https://github.com/PQClean/PQClean)
- Algorithm: NTRU lattice key generation, FFT/Fast Fourier sampling, Gaussian
  sampler and compressed signature encoding from the Falcon specification
- SHAKE256/PRNG: SHAKE256 uses the shared `hkeccak` sponge; random seeds come
  from `hgetrandom`
- Changes: symbols renamed to `hfalcon_*`; trimmed to runtime Falcon-512/1024
  key generation/signing/verification with compressed signatures; removed
  expanded-key/tree signing, CT/padded signature formats and an unused
  constant-time hash-to-point variant; added failure-path clearing in the
  public wrapper.

The upstream code is distributed under the MIT license (see the license
headers in each source file).
