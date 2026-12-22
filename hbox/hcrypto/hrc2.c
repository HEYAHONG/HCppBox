/* RC2 block cipher (RFC 2268). Core adapted from LibTomCrypt (Unlicense). */
#include "hrc2.h"
#include "hblockmode.h"
#include "string.h"
#define zeromem(p,l) memset((p),0,(l))
#define CRYPT_OK 0
#define CRYPT_INVALID_KEYSIZE 1
#define CRYPT_INVALID_ROUNDS 2
static const unsigned char permute[256] = {
        217,120,249,196, 25,221,181,237, 40,233,253,121, 74,160,216,157,
        198,126, 55,131, 43,118, 83,142, 98, 76,100,136, 68,139,251,162,
         23,154, 89,245,135,179, 79, 19, 97, 69,109,141,  9,129,125, 50,
        189,143, 64,235,134,183,123, 11,240,149, 33, 34, 92,107, 78,130,
         84,214,101,147,206, 96,178, 28,115, 86,192, 20,167,140,241,220,
         18,117,202, 31, 59,190,228,209, 66, 61,212, 48,163, 60,182, 38,
        111,191, 14,218, 70,105,  7, 87, 39,242, 29,155,188,148, 67,  3,
        248, 17,199,246,144,239, 62,231,  6,195,213, 47,200,102, 30,215,
          8,232,234,222,128, 82,238,247,132,170,114,172, 53, 77,106, 42,
        150, 26,210,113, 90, 21, 73,116, 75,159,208, 94,  4, 24,164,236,
        194,224, 65,110, 15, 81,203,204, 36,145,175, 80,161,244,112, 57,
        153,124, 58,133, 35,184,180,122,252,  2, 54, 91, 37, 85,151, 49,
         45, 93,250,152,227,138,146,174,  5,223, 41, 16,103,108,186,201,
        211,  0,230,207,225,158,168, 44, 99, 22,  1, 63, 88,226,137,169,
         13, 56, 52, 27,171, 51,255,176,187, 72, 12, 95,185,177,205, 46,
        197,243,219, 71,229,165,156,119, 10,166, 32,104,254,127,193,173
};

 /**
    Initialize the RC2 block cipher
    @param key The symmetric key you wish to pass
    @param keylen The key length in bytes
    @param bits The effective key length in bits
    @param num_rounds The number of rounds desired (0 for default)
    @param skey The key in as scheduled by this function.
    @return CRYPT_OK if successful
 */
static int s_hrc2_setup_ex(const unsigned char *key, int keylen, int bits, int num_rounds, hrc2_context_t *ctx)
{
   unsigned *xkey = ctx->xkey;
   unsigned char tmp[128];
   unsigned T8, TM;
   int i;


   if (key == NULL || ctx == NULL || keylen <= 0 || keylen > 128 || bits < 0 || bits > 1024) {
      return CRYPT_INVALID_KEYSIZE;
   }
   if (bits == 0) {
      bits = 1024;
   }

   if (num_rounds != 0 && num_rounds != 16) {
      return CRYPT_INVALID_ROUNDS;
   }

   for (i = 0; i < keylen; i++) {
      tmp[i] = key[i] & 255;
   }

   /* Phase 1: Expand input key to 128 bytes */
   if (keylen < 128) {
      for (i = keylen; i < 128; i++) {
         tmp[i] = permute[(tmp[i - 1] + tmp[i - keylen]) & 255];
      }
   }

   /* Phase 2 - reduce effective key size to "bits" */
   T8   = (unsigned)(bits+7)>>3;
   TM   = (255 >> (unsigned)(7 & -bits));
   tmp[128 - T8] = permute[tmp[128 - T8] & TM];
   for (i = 127 - T8; i >= 0; i--) {
      tmp[i] = permute[tmp[i + 1] ^ tmp[i + T8]];
   }

   /* Phase 3 - copy to xkey in little-endian order */
   for (i = 0; i < 64; i++) {
      xkey[i] =  (unsigned)tmp[2*i] + ((unsigned)tmp[2*i+1] << 8);
   }

   zeromem(tmp, sizeof(tmp));

   return CRYPT_OK;
}

/**
   Initialize the RC2 block cipher

     The effective key length is here always keylen * 8

   @param key The symmetric key you wish to pass
   @param keylen The key length in bytes
   @param num_rounds The number of rounds desired (0 for default)
   @param skey The key in as scheduled by this function.
   @return CRYPT_OK if successful
*/
/**********************************************************************\
* Encrypt an 8-byte block of plaintext using the given key.            *
\**********************************************************************/
/**
  Encrypts a block of text with RC2
  @param pt The input plaintext (8 bytes)
  @param ct The output ciphertext (8 bytes)
  @param skey The key as scheduled
  @return CRYPT_OK if successful
*/
#ifdef LTC_CLEAN_STACK
static int s_rc2_ecb_encrypt( const unsigned char *pt,
                            unsigned char *ct,
                            const hrc2_context_t *ctx)
#else
static int s_hrc2_encrypt(const unsigned char *pt,unsigned char *ct,const hrc2_context_t *ctx)
#endif
{
    const unsigned *xkey;
    unsigned x76, x54, x32, x10, i;


    xkey = ctx->xkey;

    x76 = ((unsigned)pt[7] << 8) + (unsigned)pt[6];
    x54 = ((unsigned)pt[5] << 8) + (unsigned)pt[4];
    x32 = ((unsigned)pt[3] << 8) + (unsigned)pt[2];
    x10 = ((unsigned)pt[1] << 8) + (unsigned)pt[0];

    for (i = 0; i < 16; i++) {
        x10 = (x10 + (x32 & ~x76) + (x54 & x76) + xkey[4*i+0]) & 0xFFFF;
        x10 = ((x10 << 1) | (x10 >> 15));

        x32 = (x32 + (x54 & ~x10) + (x76 & x10) + xkey[4*i+1]) & 0xFFFF;
        x32 = ((x32 << 2) | (x32 >> 14));

        x54 = (x54 + (x76 & ~x32) + (x10 & x32) + xkey[4*i+2]) & 0xFFFF;
        x54 = ((x54 << 3) | (x54 >> 13));

        x76 = (x76 + (x10 & ~x54) + (x32 & x54) + xkey[4*i+3]) & 0xFFFF;
        x76 = ((x76 << 5) | (x76 >> 11));

        if (i == 4 || i == 10) {
            x10 = (x10 + xkey[x76 & 63]) & 0xFFFF;
            x32 = (x32 + xkey[x10 & 63]) & 0xFFFF;
            x54 = (x54 + xkey[x32 & 63]) & 0xFFFF;
            x76 = (x76 + xkey[x54 & 63]) & 0xFFFF;
        }
    }

    ct[0] = (unsigned char)x10;
    ct[1] = (unsigned char)(x10 >> 8);
    ct[2] = (unsigned char)x32;
    ct[3] = (unsigned char)(x32 >> 8);
    ct[4] = (unsigned char)x54;
    ct[5] = (unsigned char)(x54 >> 8);
    ct[6] = (unsigned char)x76;
    ct[7] = (unsigned char)(x76 >> 8);

    return CRYPT_OK;
}

#ifdef LTC_CLEAN_STACK
static int s_hrc2_encrypt(const unsigned char *pt,unsigned char *ct,const hrc2_context_t *ctx)
{
    int err = s_rc2_ecb_encrypt(pt, ct, skey);
    burn_stack(sizeof(unsigned *) + sizeof(unsigned) * 5);
    return err;
}
#endif

/**********************************************************************\
* Decrypt an 8-byte block of ciphertext using the given key.           *
\**********************************************************************/
/**
  Decrypts a block of text with RC2
  @param ct The input ciphertext (8 bytes)
  @param pt The output plaintext (8 bytes)
  @param skey The key as scheduled
  @return CRYPT_OK if successful
*/
#ifdef LTC_CLEAN_STACK
static int s_rc2_ecb_decrypt( const unsigned char *ct,
                            unsigned char *pt,
                            const hrc2_context_t *ctx)
#else
static int s_hrc2_decrypt(const unsigned char *ct,unsigned char *pt,const hrc2_context_t *ctx)
#endif
{
    unsigned x76, x54, x32, x10;
    const unsigned *xkey;
    int i;


    xkey = ctx->xkey;

    x76 = ((unsigned)ct[7] << 8) + (unsigned)ct[6];
    x54 = ((unsigned)ct[5] << 8) + (unsigned)ct[4];
    x32 = ((unsigned)ct[3] << 8) + (unsigned)ct[2];
    x10 = ((unsigned)ct[1] << 8) + (unsigned)ct[0];

    for (i = 15; i >= 0; i--) {
        if (i == 4 || i == 10) {
            x76 = (x76 - xkey[x54 & 63]) & 0xFFFF;
            x54 = (x54 - xkey[x32 & 63]) & 0xFFFF;
            x32 = (x32 - xkey[x10 & 63]) & 0xFFFF;
            x10 = (x10 - xkey[x76 & 63]) & 0xFFFF;
        }

        x76 = ((x76 << 11) | (x76 >> 5));
        x76 = (x76 - ((x10 & ~x54) + (x32 & x54) + xkey[4*i+3])) & 0xFFFF;

        x54 = ((x54 << 13) | (x54 >> 3));
        x54 = (x54 - ((x76 & ~x32) + (x10 & x32) + xkey[4*i+2])) & 0xFFFF;

        x32 = ((x32 << 14) | (x32 >> 2));
        x32 = (x32 - ((x54 & ~x10) + (x76 & x10) + xkey[4*i+1])) & 0xFFFF;

        x10 = ((x10 << 15) | (x10 >> 1));
        x10 = (x10 - ((x32 & ~x76) + (x54 & x76) + xkey[4*i+0])) & 0xFFFF;
    }

    pt[0] = (unsigned char)x10;
    pt[1] = (unsigned char)(x10 >> 8);
    pt[2] = (unsigned char)x32;
    pt[3] = (unsigned char)(x32 >> 8);
    pt[4] = (unsigned char)x54;
    pt[5] = (unsigned char)(x54 >> 8);
    pt[6] = (unsigned char)x76;
    pt[7] = (unsigned char)(x76 >> 8);

    return CRYPT_OK;
}

#ifdef LTC_CLEAN_STACK
static int s_hrc2_decrypt(const unsigned char *ct,unsigned char *pt,const hrc2_context_t *ctx)
{
    int err = s_rc2_ecb_decrypt(ct, pt, skey);
    burn_stack(sizeof(unsigned *) + sizeof(unsigned) * 4 + sizeof(int));
    return err;
}
#endif

/**
  Performs a self-test of the RC2 block cipher
  @return CRYPT_OK if functional, CRYPT_NOP if self-test has been disabled
*/
bool hrc2_set_key(hrc2_context_t *ctx,const uint8_t *key,size_t key_length,size_t effective_bits)
{
    if((ctx==NULL) || (key==NULL))
    {
        return false;
    }
    if((key_length==0) || (key_length>128) || (effective_bits>1024))
    {
        return false;
    }
    return s_hrc2_setup_ex(key,(int)key_length,(int)effective_bits,0,ctx)==CRYPT_OK;
}
bool hrc2_encrypt_block(const hrc2_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    return (ctx!=NULL) && (in!=NULL) && (out!=NULL) && s_hrc2_encrypt(in,out,ctx)==CRYPT_OK;
}
bool hrc2_decrypt_block(const hrc2_context_t *ctx,const uint8_t in[8],uint8_t out[8])
{
    return (ctx!=NULL) && (in!=NULL) && (out!=NULL) && s_hrc2_decrypt(in,out,ctx)==CRYPT_OK;
}

static bool hrc2_blockmode_encrypt_block(const void *ctx,const uint8_t *in,uint8_t *out)
{
    return hrc2_encrypt_block((const hrc2_context_t *)ctx,in,out);
}

void hrc2_ctr_crypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec)
{
    (void)hrc2_ctr_crypt_ex(in,out,length,ctx,ivec);
}

int hrc2_ctr_crypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL)
    {
        return -1;
    }
    return hblockmode_ctr(ctx,hrc2_blockmode_encrypt_block,8,ivec,in,out,length)?0:-1;
}

void hrc2_cfb128_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    (void)hrc2_cfb128_encrypt_ex(in,out,length,ctx,ivec,num,enc);
}

int hrc2_cfb128_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num,bool enc)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_cfb128(ctx,hrc2_blockmode_encrypt_block,8,ivec,num,in,out,length,enc)?0:-1;
}

void hrc2_ofb_encrypt(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num)
{
    (void)hrc2_ofb_encrypt_ex(in,out,length,ctx,ivec,num);
}

int hrc2_ofb_encrypt_ex(const uint8_t *in,uint8_t *out,size_t length,const hrc2_context_t *ctx,uint8_t *ivec,size_t *num)
{
    if(in==NULL || out==NULL || ctx==NULL || ivec==NULL || num==NULL)
    {
        return -1;
    }
    return hblockmode_ofb(ctx,hrc2_blockmode_encrypt_block,8,ivec,num,in,out,length)?0:-1;
}
