/* Serpent block cipher. Core adapted from LibTomCrypt (Unlicense). */
#include "hserpent.h"
#include "hblockmode.h"
#include "hsecurezero.h"
#include "string.h"

typedef uint32_t hserpent_u32;
#define HSERPENT_ROL32(x,n) (((x) << (n)) | ((x) >> (32-(n))))
#define HSERPENT_ROR32(x,n) (((x) >> (n)) | ((x) << (32-(n))))
#define HSERPENT_LOAD32L(dst,src) do { \
    (dst)=((uint32_t)(src)[0])|((uint32_t)(src)[1]<<8)|((uint32_t)(src)[2]<<16)|((uint32_t)(src)[3]<<24); \
} while(0)
#define HSERPENT_STORE32L(src,dst) do { \
    (dst)[0]=(uint8_t)(src); \
    (dst)[1]=(uint8_t)((src)>>8); \
    (dst)[2]=(uint8_t)((src)>>16); \
    (dst)[3]=(uint8_t)((src)>>24); \
} while(0)

/* linear transformation */
#define HSERPENT_LT(i,a,b,c,d,e)  {                                 \
                            a = HSERPENT_ROL32(a, 13);                \
                            c = HSERPENT_ROL32(c, 3);                 \
                            d = HSERPENT_ROL32(d ^ c ^ (a << 3), 7);  \
                            b = HSERPENT_ROL32(b ^ a ^ c, 1);         \
                            a = HSERPENT_ROL32(a ^ b ^ d, 5);         \
                            c = HSERPENT_ROL32(c ^ d ^ (b << 7), 22); \
                          }

/* inverse linear transformation */
#define HSERPENT_ILT(i,a,b,c,d,e) {                                 \
                            c = HSERPENT_ROR32(c, 22);                \
                            a = HSERPENT_ROR32(a, 5);                 \
                            c ^= d ^ (b << 7);              \
                            a ^= b ^ d;                     \
                            b = HSERPENT_ROR32(b, 1);                 \
                            d = HSERPENT_ROR32(d, 7) ^ c ^ (a << 3);  \
                            b ^= a ^ c;                     \
                            c = HSERPENT_ROR32(c, 3);                 \
                            a = HSERPENT_ROR32(a, 13);                \
                          }

/* order of output from S-box functions */
#define HSERPENT_BEFORE_S0(f) f(0,a,b,c,d,e)
#define HSERPENT_AFTER_S0(f)  f(1,b,e,c,a,d)
#define HSERPENT_AFTER_S1(f)  f(2,c,b,a,e,d)
#define HSERPENT_AFTER_S2(f)  f(3,a,e,b,d,c)
#define HSERPENT_AFTER_S3(f)  f(4,e,b,d,c,a)
#define HSERPENT_AFTER_S4(f)  f(5,b,a,e,c,d)
#define HSERPENT_AFTER_S5(f)  f(6,a,c,b,e,d)
#define HSERPENT_AFTER_S6(f)  f(7,a,c,d,b,e)
#define HSERPENT_AFTER_S7(f)  f(8,d,e,b,a,c)

/* order of output from inverse S-box functions */
#define HSERPENT_BEFORE_I7(f) f(8,a,b,c,d,e)
#define HSERPENT_AFTER_I7(f)  f(7,d,a,b,e,c)
#define HSERPENT_AFTER_I6(f)  f(6,a,b,c,e,d)
#define HSERPENT_AFTER_I5(f)  f(5,b,d,e,c,a)
#define HSERPENT_AFTER_I4(f)  f(4,b,c,e,a,d)
#define HSERPENT_AFTER_I3(f)  f(3,a,b,e,c,d)
#define HSERPENT_AFTER_I2(f)  f(2,b,d,e,c,a)
#define HSERPENT_AFTER_I1(f)  f(1,a,b,c,e,d)
#define HSERPENT_AFTER_I0(f)  f(0,a,d,b,e,c)

/* The instruction sequences for the S-box functions
 * come from Dag Arne Osvik's paper "Speeding up Serpent".
 */

#define HSERPENT_S0(i, r0, r1, r2, r3, r4) { \
   r3 ^= r0;   \
   r4 = r1;    \
   r1 &= r3;   \
   r4 ^= r2;   \
   r1 ^= r0;   \
   r0 |= r3;   \
   r0 ^= r4;   \
   r4 ^= r3;   \
   r3 ^= r2;   \
   r2 |= r1;   \
   r2 ^= r4;   \
   r4 = ~r4;   \
   r4 |= r1;   \
   r1 ^= r3;   \
   r1 ^= r4;   \
   r3 |= r0;   \
   r1 ^= r3;   \
   r4 ^= r3;   \
}

#define HSERPENT_I0(i, r0, r1, r2, r3, r4) { \
   r2 = ~r2;   \
   r4 = r1;    \
   r1 |= r0;   \
   r4 = ~r4;   \
   r1 ^= r2;   \
   r2 |= r4;   \
   r1 ^= r3;   \
   r0 ^= r4;   \
   r2 ^= r0;   \
   r0 &= r3;   \
   r4 ^= r0;   \
   r0 |= r1;   \
   r0 ^= r2;   \
   r3 ^= r4;   \
   r2 ^= r1;   \
   r3 ^= r0;   \
   r3 ^= r1;   \
   r2 &= r3;   \
   r4 ^= r2;   \
}

#define HSERPENT_S1(i, r0, r1, r2, r3, r4) { \
   r0 = ~r0;   \
   r2 = ~r2;   \
   r4 = r0;    \
   r0 &= r1;   \
   r2 ^= r0;   \
   r0 |= r3;   \
   r3 ^= r2;   \
   r1 ^= r0;   \
   r0 ^= r4;   \
   r4 |= r1;   \
   r1 ^= r3;   \
   r2 |= r0;   \
   r2 &= r4;   \
   r0 ^= r1;   \
   r1 &= r2;   \
   r1 ^= r0;   \
   r0 &= r2;   \
   r0 ^= r4;   \
}

#define HSERPENT_I1(i, r0, r1, r2, r3, r4) { \
   r4 = r1;    \
   r1 ^= r3;   \
   r3 &= r1;   \
   r4 ^= r2;   \
   r3 ^= r0;   \
   r0 |= r1;   \
   r2 ^= r3;   \
   r0 ^= r4;   \
   r0 |= r2;   \
   r1 ^= r3;   \
   r0 ^= r1;   \
   r1 |= r3;   \
   r1 ^= r0;   \
   r4 = ~r4;   \
   r4 ^= r1;   \
   r1 |= r0;   \
   r1 ^= r0;   \
   r1 |= r4;   \
   r3 ^= r1;   \
}

#define HSERPENT_S2(i, r0, r1, r2, r3, r4) { \
   r4 = r0;    \
   r0 &= r2;   \
   r0 ^= r3;   \
   r2 ^= r1;   \
   r2 ^= r0;   \
   r3 |= r4;   \
   r3 ^= r1;   \
   r4 ^= r2;   \
   r1 = r3;    \
   r3 |= r4;   \
   r3 ^= r0;   \
   r0 &= r1;   \
   r4 ^= r0;   \
   r1 ^= r3;   \
   r1 ^= r4;   \
   r4 = ~r4;   \
}

#define HSERPENT_I2(i, r0, r1, r2, r3, r4) { \
   r2 ^= r3;   \
   r3 ^= r0;   \
   r4 = r3;    \
   r3 &= r2;   \
   r3 ^= r1;   \
   r1 |= r2;   \
   r1 ^= r4;   \
   r4 &= r3;   \
   r2 ^= r3;   \
   r4 &= r0;   \
   r4 ^= r2;   \
   r2 &= r1;   \
   r2 |= r0;   \
   r3 = ~r3;   \
   r2 ^= r3;   \
   r0 ^= r3;   \
   r0 &= r1;   \
   r3 ^= r4;   \
   r3 ^= r0;   \
}

#define HSERPENT_S3(i, r0, r1, r2, r3, r4) { \
   r4 = r0;    \
   r0 |= r3;   \
   r3 ^= r1;   \
   r1 &= r4;   \
   r4 ^= r2;   \
   r2 ^= r3;   \
   r3 &= r0;   \
   r4 |= r1;   \
   r3 ^= r4;   \
   r0 ^= r1;   \
   r4 &= r0;   \
   r1 ^= r3;   \
   r4 ^= r2;   \
   r1 |= r0;   \
   r1 ^= r2;   \
   r0 ^= r3;   \
   r2 = r1;    \
   r1 |= r3;   \
   r1 ^= r0;   \
}

#define HSERPENT_I3(i, r0, r1, r2, r3, r4) { \
   r4 = r2;    \
   r2 ^= r1;   \
   r1 &= r2;   \
   r1 ^= r0;   \
   r0 &= r4;   \
   r4 ^= r3;   \
   r3 |= r1;   \
   r3 ^= r2;   \
   r0 ^= r4;   \
   r2 ^= r0;   \
   r0 |= r3;   \
   r0 ^= r1;   \
   r4 ^= r2;   \
   r2 &= r3;   \
   r1 |= r3;   \
   r1 ^= r2;   \
   r4 ^= r0;   \
   r2 ^= r4;   \
}

#define HSERPENT_S4(i, r0, r1, r2, r3, r4) { \
   r1 ^= r3;   \
   r3 = ~r3;   \
   r2 ^= r3;   \
   r3 ^= r0;   \
   r4 = r1;    \
   r1 &= r3;   \
   r1 ^= r2;   \
   r4 ^= r3;   \
   r0 ^= r4;   \
   r2 &= r4;   \
   r2 ^= r0;   \
   r0 &= r1;   \
   r3 ^= r0;   \
   r4 |= r1;   \
   r4 ^= r0;   \
   r0 |= r3;   \
   r0 ^= r2;   \
   r2 &= r3;   \
   r0 = ~r0;   \
   r4 ^= r2;   \
}

#define HSERPENT_I4(i, r0, r1, r2, r3, r4) { \
   r4 = r2;    \
   r2 &= r3;   \
   r2 ^= r1;   \
   r1 |= r3;   \
   r1 &= r0;   \
   r4 ^= r2;   \
   r4 ^= r1;   \
   r1 &= r2;   \
   r0 = ~r0;   \
   r3 ^= r4;   \
   r1 ^= r3;   \
   r3 &= r0;   \
   r3 ^= r2;   \
   r0 ^= r1;   \
   r2 &= r0;   \
   r3 ^= r0;   \
   r2 ^= r4;   \
   r2 |= r3;   \
   r3 ^= r0;   \
   r2 ^= r1;   \
}

#define HSERPENT_S5(i, r0, r1, r2, r3, r4) { \
   r0 ^= r1;   \
   r1 ^= r3;   \
   r3 = ~r3;   \
   r4 = r1;    \
   r1 &= r0;   \
   r2 ^= r3;   \
   r1 ^= r2;   \
   r2 |= r4;   \
   r4 ^= r3;   \
   r3 &= r1;   \
   r3 ^= r0;   \
   r4 ^= r1;   \
   r4 ^= r2;   \
   r2 ^= r0;   \
   r0 &= r3;   \
   r2 = ~r2;   \
   r0 ^= r4;   \
   r4 |= r3;   \
   r2 ^= r4;   \
}

#define HSERPENT_I5(i, r0, r1, r2, r3, r4) { \
   r1 = ~r1;   \
   r4 = r3;    \
   r2 ^= r1;   \
   r3 |= r0;   \
   r3 ^= r2;   \
   r2 |= r1;   \
   r2 &= r0;   \
   r4 ^= r3;   \
   r2 ^= r4;   \
   r4 |= r0;   \
   r4 ^= r1;   \
   r1 &= r2;   \
   r1 ^= r3;   \
   r4 ^= r2;   \
   r3 &= r4;   \
   r4 ^= r1;   \
   r3 ^= r0;   \
   r3 ^= r4;   \
   r4 = ~r4;   \
}

#define HSERPENT_S6(i, r0, r1, r2, r3, r4) { \
   r2 = ~r2;   \
   r4 = r3;    \
   r3 &= r0;   \
   r0 ^= r4;   \
   r3 ^= r2;   \
   r2 |= r4;   \
   r1 ^= r3;   \
   r2 ^= r0;   \
   r0 |= r1;   \
   r2 ^= r1;   \
   r4 ^= r0;   \
   r0 |= r3;   \
   r0 ^= r2;   \
   r4 ^= r3;   \
   r4 ^= r0;   \
   r3 = ~r3;   \
   r2 &= r4;   \
   r2 ^= r3;   \
}

#define HSERPENT_I6(i, r0, r1, r2, r3, r4) { \
   r0 ^= r2;   \
   r4 = r2;    \
   r2 &= r0;   \
   r4 ^= r3;   \
   r2 = ~r2;   \
   r3 ^= r1;   \
   r2 ^= r3;   \
   r4 |= r0;   \
   r0 ^= r2;   \
   r3 ^= r4;   \
   r4 ^= r1;   \
   r1 &= r3;   \
   r1 ^= r0;   \
   r0 ^= r3;   \
   r0 |= r2;   \
   r3 ^= r1;   \
   r4 ^= r0;   \
}

#define HSERPENT_S7(i, r0, r1, r2, r3, r4) { \
   r4 = r2;    \
   r2 &= r1;   \
   r2 ^= r3;   \
   r3 &= r1;   \
   r4 ^= r2;   \
   r2 ^= r1;   \
   r1 ^= r0;   \
   r0 |= r4;   \
   r0 ^= r2;   \
   r3 ^= r1;   \
   r2 ^= r3;   \
   r3 &= r0;   \
   r3 ^= r4;   \
   r4 ^= r2;   \
   r2 &= r0;   \
   r4 = ~r4;   \
   r2 ^= r4;   \
   r4 &= r0;   \
   r1 ^= r3;   \
   r4 ^= r1;   \
}

#define HSERPENT_I7(i, r0, r1, r2, r3, r4) { \
   r4 = r2;    \
   r2 ^= r0;   \
   r0 &= r3;   \
   r2 = ~r2;   \
   r4 |= r3;   \
   r3 ^= r1;   \
   r1 |= r0;   \
   r0 ^= r2;   \
   r2 &= r4;   \
   r1 ^= r2;   \
   r2 ^= r0;   \
   r0 |= r2;   \
   r3 &= r4;   \
   r0 ^= r3;   \
   r4 ^= r1;   \
   r3 ^= r4;   \
   r4 |= r0;   \
   r3 ^= r2;   \
   r4 ^= r2;   \
}

/* key xor */
#define HSERPENT_KX(r, a, b, c, d, e) { \
   a ^= k[4 * r + 0];   \
   b ^= k[4 * r + 1];   \
   c ^= k[4 * r + 2];   \
   d ^= k[4 * r + 3];   \
}

#define HSERPENT_LK(r, a, b, c, d, e) { \
   a = k[k_offset + (8-r)*4 + 0];  \
   b = k[k_offset + (8-r)*4 + 1];  \
   c = k[k_offset + (8-r)*4 + 2];  \
   d = k[k_offset + (8-r)*4 + 3];  \
}

#define HSERPENT_SK(r, a, b, c, d, e) { \
   k[k_offset + (8-r)*4 + 4] = a;  \
   k[k_offset + (8-r)*4 + 5] = b;  \
   k[k_offset + (8-r)*4 + 6] = c;  \
   k[k_offset + (8-r)*4 + 7] = d;  \
}

static void hserpent_setup_key(const unsigned char *key, int keylen, hserpent_u32 *k)
{
   int i;
   hserpent_u32 t;
   hserpent_u32 k0[8] = { 0 }; /* zero-initialize */
   hserpent_u32 a, b, c, d, e;

   for (i = 0; i < 8 && i < keylen/4; ++i) {
      HSERPENT_LOAD32L(k0[i], key + i * 4);
   }
   if (keylen < 32) {
      k0[keylen/4] |= (hserpent_u32)1 << ((keylen%4)*8);
    }

   t = k0[7];
   for (i = 0; i < 8; ++i) {
      k[i] = k0[i] = t = HSERPENT_ROL32(k0[i] ^ k0[(i+3)%8] ^ k0[(i+5)%8] ^ t ^ 0x9e3779b9 ^ i, 11);
   }
   for (i = 8; i < 4*(33); ++i) {
      k[i] = t = HSERPENT_ROL32(k[i-8] ^ k[i-5] ^ k[i-3] ^ t ^ 0x9e3779b9 ^ i, 11);
   }
   int k_offset = -20;

   for (i = 0; i < 4; i++) {
      HSERPENT_AFTER_S2(HSERPENT_LK);  HSERPENT_AFTER_S2(HSERPENT_S3);  HSERPENT_AFTER_S3(HSERPENT_SK);
      HSERPENT_AFTER_S1(HSERPENT_LK);  HSERPENT_AFTER_S1(HSERPENT_S2);  HSERPENT_AFTER_S2(HSERPENT_SK);
      HSERPENT_AFTER_S0(HSERPENT_LK);  HSERPENT_AFTER_S0(HSERPENT_S1);  HSERPENT_AFTER_S1(HSERPENT_SK);
      HSERPENT_BEFORE_S0(HSERPENT_LK); HSERPENT_BEFORE_S0(HSERPENT_S0); HSERPENT_AFTER_S0(HSERPENT_SK);
      k_offset += 8*4;
      HSERPENT_AFTER_S6(HSERPENT_LK); HSERPENT_AFTER_S6(HSERPENT_S7); HSERPENT_AFTER_S7(HSERPENT_SK);
      HSERPENT_AFTER_S5(HSERPENT_LK); HSERPENT_AFTER_S5(HSERPENT_S6); HSERPENT_AFTER_S6(HSERPENT_SK);
      HSERPENT_AFTER_S4(HSERPENT_LK); HSERPENT_AFTER_S4(HSERPENT_S5); HSERPENT_AFTER_S5(HSERPENT_SK);
      HSERPENT_AFTER_S3(HSERPENT_LK); HSERPENT_AFTER_S3(HSERPENT_S4); HSERPENT_AFTER_S4(HSERPENT_SK);
   }
   HSERPENT_AFTER_S2(HSERPENT_LK); HSERPENT_AFTER_S2(HSERPENT_S3); HSERPENT_AFTER_S3(HSERPENT_SK);

}

static void hserpent_encrypt_core(const unsigned char *in, unsigned char *out, const hserpent_u32 *k)
{
   hserpent_u32 a, b, c, d, e;
   unsigned int i = 1;

   HSERPENT_LOAD32L(a, in + 0);
   HSERPENT_LOAD32L(b, in + 4);
   HSERPENT_LOAD32L(c, in + 8);
   HSERPENT_LOAD32L(d, in + 12);

   do {
      HSERPENT_BEFORE_S0(HSERPENT_KX); HSERPENT_BEFORE_S0(HSERPENT_S0); HSERPENT_AFTER_S0(HSERPENT_LT);
       HSERPENT_AFTER_S0(HSERPENT_KX);  HSERPENT_AFTER_S0(HSERPENT_S1); HSERPENT_AFTER_S1(HSERPENT_LT);
       HSERPENT_AFTER_S1(HSERPENT_KX);  HSERPENT_AFTER_S1(HSERPENT_S2); HSERPENT_AFTER_S2(HSERPENT_LT);
       HSERPENT_AFTER_S2(HSERPENT_KX);  HSERPENT_AFTER_S2(HSERPENT_S3); HSERPENT_AFTER_S3(HSERPENT_LT);
       HSERPENT_AFTER_S3(HSERPENT_KX);  HSERPENT_AFTER_S3(HSERPENT_S4); HSERPENT_AFTER_S4(HSERPENT_LT);
       HSERPENT_AFTER_S4(HSERPENT_KX);  HSERPENT_AFTER_S4(HSERPENT_S5); HSERPENT_AFTER_S5(HSERPENT_LT);
       HSERPENT_AFTER_S5(HSERPENT_KX);  HSERPENT_AFTER_S5(HSERPENT_S6); HSERPENT_AFTER_S6(HSERPENT_LT);
       HSERPENT_AFTER_S6(HSERPENT_KX);  HSERPENT_AFTER_S6(HSERPENT_S7);

      if (i == 4) break;

      ++i;
      c = b;
      b = e;
      e = d;
      d = a;
      a = e;
      k += 32;
      HSERPENT_BEFORE_S0(HSERPENT_LT);
   } while (1);

   HSERPENT_AFTER_S7(HSERPENT_KX);

   HSERPENT_STORE32L(d, out + 0);
   HSERPENT_STORE32L(e, out + 4);
   HSERPENT_STORE32L(b, out + 8);
   HSERPENT_STORE32L(a, out + 12);

}

static void hserpent_decrypt_core(const unsigned char *in, unsigned char *out, const hserpent_u32 *k)
{
   hserpent_u32 a, b, c, d, e;
   unsigned int i;

   HSERPENT_LOAD32L(a, in + 0);
   HSERPENT_LOAD32L(b, in + 4);
   HSERPENT_LOAD32L(c, in + 8);
   HSERPENT_LOAD32L(d, in + 12);
   i = 4;
   k += 96;

   HSERPENT_BEFORE_I7(HSERPENT_KX);
   goto start;

   do {
      c = b;
      b = d;
      d = e;
      k -= 32;
      HSERPENT_BEFORE_I7(HSERPENT_ILT);
start:
                      HSERPENT_BEFORE_I7(HSERPENT_I7); HSERPENT_AFTER_I7(HSERPENT_KX);
      HSERPENT_AFTER_I7(HSERPENT_ILT); HSERPENT_AFTER_I7(HSERPENT_I6); HSERPENT_AFTER_I6(HSERPENT_KX);
      HSERPENT_AFTER_I6(HSERPENT_ILT); HSERPENT_AFTER_I6(HSERPENT_I5); HSERPENT_AFTER_I5(HSERPENT_KX);
      HSERPENT_AFTER_I5(HSERPENT_ILT); HSERPENT_AFTER_I5(HSERPENT_I4); HSERPENT_AFTER_I4(HSERPENT_KX);
      HSERPENT_AFTER_I4(HSERPENT_ILT); HSERPENT_AFTER_I4(HSERPENT_I3); HSERPENT_AFTER_I3(HSERPENT_KX);
      HSERPENT_AFTER_I3(HSERPENT_ILT); HSERPENT_AFTER_I3(HSERPENT_I2); HSERPENT_AFTER_I2(HSERPENT_KX);
      HSERPENT_AFTER_I2(HSERPENT_ILT); HSERPENT_AFTER_I2(HSERPENT_I1); HSERPENT_AFTER_I1(HSERPENT_KX);
      HSERPENT_AFTER_I1(HSERPENT_ILT); HSERPENT_AFTER_I1(HSERPENT_I0); HSERPENT_AFTER_I0(HSERPENT_KX);
   } while (--i != 0);

   HSERPENT_STORE32L(a, out + 0);
   HSERPENT_STORE32L(d, out + 4);
   HSERPENT_STORE32L(b, out + 8);
   HSERPENT_STORE32L(e, out + 12);

}


bool hserpent_set_key(hserpent_context_t *ctx,const uint8_t *key,size_t key_length)
{
    if(ctx==NULL || key==NULL || key_length<HSERPENT_MIN_KEY_SIZE || key_length>HSERPENT_MAX_KEY_SIZE)
    {
        return false;
    }
    if(key_length!=16 && key_length!=24 && key_length!=32)
    {
        return false;
    }
    hserpent_setup_key(key,(int)key_length,ctx->k);
    return true;
}

bool hserpent_encrypt_block(const hserpent_context_t *ctx,const uint8_t in[HSERPENT_BLOCK_SIZE],uint8_t out[HSERPENT_BLOCK_SIZE])
{
    if(ctx==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    hserpent_encrypt_core(in,out,ctx->k);
    return true;
}

bool hserpent_decrypt_block(const hserpent_context_t *ctx,const uint8_t in[HSERPENT_BLOCK_SIZE],uint8_t out[HSERPENT_BLOCK_SIZE])
{
    if(ctx==NULL || in==NULL || out==NULL)
    {
        return false;
    }
    hserpent_decrypt_core(in,out,ctx->k);
    return true;
}

static bool hserpent_blockmode_encrypt_block(const void *ctx,const uint8_t *in,uint8_t *out)
{
    return hserpent_encrypt_block((const hserpent_context_t *)ctx,in,out);
}

void hserpent_cbc_encrypt(const hserpent_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    (void)hserpent_cbc_encrypt_ex(ctx,iv,in,out,length,enc);
}

int hserpent_cbc_encrypt_ex(const hserpent_context_t *ctx,const uint8_t *iv,const uint8_t *in,uint8_t *out,size_t length,bool enc)
{
    if((ctx==NULL) || (iv==NULL) || ((length%HSERPENT_BLOCK_SIZE)!=0) || ((length>0) && ((in==NULL) || (out==NULL))))
    {
        return -1;
    }
    uint8_t chain[HSERPENT_BLOCK_SIZE];
    memcpy(chain,iv,sizeof(chain));
    for(size_t off=0; off<length; off+=HSERPENT_BLOCK_SIZE)
    {
        uint8_t block[HSERPENT_BLOCK_SIZE];
        if(enc)
        {
            memcpy(block,in+off,sizeof(block));
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            if(!hserpent_encrypt_block(ctx,block,out+off))
            {
                hsecure_zero(chain,sizeof(chain));
                hsecure_zero(block,sizeof(block));
                return -1;
            }
            memcpy(chain,out+off,sizeof(chain));
        }
        else
        {
            if(!hserpent_decrypt_block(ctx,in+off,block))
            {
                hsecure_zero(chain,sizeof(chain));
                hsecure_zero(block,sizeof(block));
                return -1;
            }
            for(size_t i=0; i<sizeof(block); i++)
            {
                block[i]^=chain[i];
            }
            memcpy(chain,in+off,sizeof(chain));
            memcpy(out+off,block,sizeof(block));
        }
        hsecure_zero(block,sizeof(block));
    }
    hsecure_zero(chain,sizeof(chain));
    return 0;
}

void hserpent_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec)
{
    (void)hserpent_ctr_crypt_ex(in,out,length,ctx,ivec);
}

int hserpent_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL)
    {
        return -1;
    }
    return hblockmode_ctr(ctx,hserpent_blockmode_encrypt_block,HSERPENT_BLOCK_SIZE,ivec,in,out,length)?0:-1;
}

void hserpent_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    (void)hserpent_cfb128_encrypt_ex(in,out,length,ctx,ivec,num,enc);
}

int hserpent_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_cfb128(ctx,hserpent_blockmode_encrypt_block,HSERPENT_BLOCK_SIZE,ivec,num,in,out,length,enc)?0:-1;
}

void hserpent_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num)
{
    (void)hserpent_ofb_encrypt_ex(in,out,length,ctx,ivec,num);
}

int hserpent_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hserpent_context_t *ctx,uint8_t *ivec,size_t *num)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_ofb(ctx,hserpent_blockmode_encrypt_block,HSERPENT_BLOCK_SIZE,ivec,num,in,out,length)?0:-1;
}

#undef HSERPENT_ROL32
#undef HSERPENT_ROR32
#undef HSERPENT_LOAD32L
#undef HSERPENT_STORE32L
#undef HSERPENT_LT
#undef HSERPENT_ILT
#undef HSERPENT_BEFORE_S0
#undef HSERPENT_AFTER_S0
#undef HSERPENT_AFTER_S1
#undef HSERPENT_AFTER_S2
#undef HSERPENT_AFTER_S3
#undef HSERPENT_AFTER_S4
#undef HSERPENT_AFTER_S5
#undef HSERPENT_AFTER_S6
#undef HSERPENT_AFTER_S7
#undef HSERPENT_BEFORE_I7
#undef HSERPENT_AFTER_I7
#undef HSERPENT_AFTER_I6
#undef HSERPENT_AFTER_I5
#undef HSERPENT_AFTER_I4
#undef HSERPENT_AFTER_I3
#undef HSERPENT_AFTER_I2
#undef HSERPENT_AFTER_I1
#undef HSERPENT_AFTER_I0
#undef HSERPENT_S0
#undef HSERPENT_S1
#undef HSERPENT_S2
#undef HSERPENT_S3
#undef HSERPENT_S4
#undef HSERPENT_S5
#undef HSERPENT_S6
#undef HSERPENT_S7
#undef HSERPENT_I0
#undef HSERPENT_I1
#undef HSERPENT_I2
#undef HSERPENT_I3
#undef HSERPENT_I4
#undef HSERPENT_I5
#undef HSERPENT_I6
#undef HSERPENT_I7
#undef HSERPENT_KX
#undef HSERPENT_LK
#undef HSERPENT_SK
