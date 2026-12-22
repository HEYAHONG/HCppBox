/* GOST R 34.10-2012 椭圆曲线、签名与VKO实现（由hgost.c包含） */
#include "hconstanttime.h"
#include "hconstanttime_ecc.h"

#define HGOST_BN_LIMBS  16
#define HGOST_BN_BITS   (HGOST_BN_LIMBS*32)

typedef struct hgost_bn hgost_bn_t;
struct hgost_bn
{
    uint32_t limb[HGOST_BN_LIMBS];
};

typedef struct hgost_mod_context hgost_mod_context_t;
struct hgost_mod_context
{
    hgost_bn_t mod;
    hgost_bn_t r2;
    hgost_bn_t one_mont;
    uint32_t n0;
    size_t words;
};

typedef struct hgost_point hgost_point_t;
struct hgost_point
{
    hgost_bn_t x;
    hgost_bn_t y;
    hgost_bn_t z;
};

typedef struct hgost_ecc_context hgost_ecc_context_t;
struct hgost_ecc_context
{
    const hgost_curve_t *curve;
    hgost_mod_context_t p_ctx;
    hgost_mod_context_t q_ctx;
    hgost_bn_t a_mont;
    hgost_bn_t b_mont;
    hgost_point_t g;
};

static const uint8_t s_oid_gc256a[9]={0x2A,0x85,0x03,0x07,0x01,0x02,0x01,0x01,0x01};
static const uint8_t s_oid_gc256b[7]={0x2A,0x85,0x03,0x02,0x02,0x23,0x01};
static const uint8_t s_oid_gc256c[7]={0x2A,0x85,0x03,0x02,0x02,0x23,0x02};
static const uint8_t s_oid_gc256d[7]={0x2A,0x85,0x03,0x02,0x02,0x23,0x03};
static const uint8_t s_oid_gc512a[9]={0x2A,0x85,0x03,0x07,0x01,0x02,0x01,0x02,0x01};
static const uint8_t s_oid_gc512b[9]={0x2A,0x85,0x03,0x07,0x01,0x02,0x01,0x02,0x02};
static const uint8_t s_oid_gc512c[9]={0x2A,0x85,0x03,0x07,0x01,0x02,0x01,0x02,0x03};

static const uint8_t s_gc256a_p[32]=
{
    0x97,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc256a_a[32]=
{
    0x35,0x73,0x7E,0x27,0x6F,0x65,0x2C,0xB2,0x33,0xAA,0x95,0xBF,0x13,0x20,0x5E,0xE2,
    0x7C,0xA2,0x35,0x30,0xC2,0x92,0x48,0xAF,0x73,0x16,0x98,0x13,0x15,0x3F,0x17,0xC2
};
static const uint8_t s_gc256a_b[32]=
{
    0x13,0x95,0xAE,0xF8,0xA6,0x37,0x93,0xBA,0xF7,0x7B,0xE1,0x08,0x91,0xCD,0xFC,0x22,
    0x1A,0xD4,0xA9,0x59,0xC3,0xE7,0x20,0xCC,0x9C,0xED,0x28,0x74,0xAE,0x9B,0x5F,0x29
};
static const uint8_t s_gc256a_q[32]=
{
    0x67,0x0C,0x36,0x6C,0x55,0xAF,0x15,0xC1,0x35,0x66,0x7B,0xC8,0xDF,0xCD,0xD8,0x0F,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x40
};
static const uint8_t s_gc256a_x[32]=
{
    0x28,0xAA,0x2D,0x74,0xFE,0x82,0x25,0x8B,0xC7,0x02,0x2E,0x93,0x96,0x91,0x8B,0x65,
    0xBB,0xB2,0x12,0x57,0x42,0x23,0x09,0x88,0x0D,0x2C,0xE8,0xA5,0x43,0x84,0xE3,0x91
};
static const uint8_t s_gc256a_y[32]=
{
    0x5C,0x2E,0x32,0x32,0xDB,0x8A,0x26,0xAF,0x40,0x67,0x76,0x44,0x53,0x0B,0xDE,0x5F,
    0x56,0xE9,0x46,0xBB,0xC4,0x86,0x57,0x89,0x75,0x03,0x1A,0xAB,0x23,0x94,0x87,0x32
};
static const uint8_t s_gc256b_p[32]=
{
    0x97,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc256b_a[32]=
{
    0x94,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc256b_b[32]=
{
    0xA6,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc256b_q[32]=
{
    0x93,0xB8,0x61,0xB7,0x09,0x1B,0x84,0x45,0x00,0xD1,0x5A,0x99,0x70,0x10,0x61,0x6C,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc256b_x[32]=
{
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc256b_y[32]=
{
    0x14,0x1E,0x9F,0x9E,0x9C,0xC9,0xAC,0x22,0xB1,0xE3,0x23,0xDF,0x2D,0x4F,0x29,0x35,
    0x76,0x2B,0x3F,0x45,0x5A,0x50,0xDF,0x27,0xDA,0x9C,0x98,0xE0,0x71,0xE4,0x91,0x8D
};
static const uint8_t s_gc256c_p[32]=
{
    0x99,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc256c_a[32]=
{
    0x96,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc256c_b[32]=
{
    0x8B,0xBC,0x1B,0x7E,0xCE,0xD4,0x49,0x2F,0x18,0x2B,0xFF,0x73,0x93,0x25,0x79,0xE9,
    0x0A,0xF8,0x3D,0x5C,0xC2,0xD3,0xA7,0x66,0xF8,0xA5,0x69,0xA2,0x19,0xF4,0x1A,0x3E
};
static const uint8_t s_gc256c_q[32]=
{
    0x8F,0x19,0x8A,0xCC,0x1B,0x16,0x97,0xE4,0xE5,0x24,0xA6,0xF1,0xFF,0x0C,0x70,0x5F,
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc256c_x[32]=
{
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc256c_y[32]=
{
    0xFC,0x7E,0x71,0x17,0xD7,0xF8,0x4B,0x74,0xFB,0xEC,0x03,0x8D,0x85,0xC9,0x45,0xC5,
    0xE5,0x70,0xC0,0xB2,0x3E,0x1C,0x3D,0xB8,0x80,0x66,0xF9,0x59,0x43,0x12,0xA8,0x3F
};
static const uint8_t s_gc256d_p[32]=
{
    0x9B,0x75,0x2D,0x02,0xB9,0xF7,0x98,0x79,0xD3,0x51,0x90,0x78,0x86,0x6E,0x84,0xCF,
    0xAA,0xC8,0x41,0x6B,0x5E,0xC8,0x1E,0xAB,0x07,0x81,0x85,0x5A,0x5F,0x60,0x9F,0x9B
};
static const uint8_t s_gc256d_a[32]=
{
    0x98,0x75,0x2D,0x02,0xB9,0xF7,0x98,0x79,0xD3,0x51,0x90,0x78,0x86,0x6E,0x84,0xCF,
    0xAA,0xC8,0x41,0x6B,0x5E,0xC8,0x1E,0xAB,0x07,0x81,0x85,0x5A,0x5F,0x60,0x9F,0x9B
};
static const uint8_t s_gc256d_b[32]=
{
    0x5A,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc256d_q[32]=
{
    0xB9,0x0B,0x98,0x98,0x65,0x3A,0x2F,0xF0,0x74,0xFB,0xDD,0x1E,0x51,0xA3,0x2C,0x58,
    0xAA,0xC8,0x41,0x6B,0x5E,0xC8,0x1E,0xAB,0x07,0x81,0x85,0x5A,0x5F,0x60,0x9F,0x9B
};
static const uint8_t s_gc256d_x[32]=
{
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc256d_y[32]=
{
    0x67,0xBB,0xB3,0xFD,0x0D,0x55,0x6E,0x36,0x8F,0x1A,0x64,0xD4,0x40,0xC4,0x4D,0x4D,
    0xEE,0xC0,0x08,0xCD,0x83,0x37,0xBF,0x3C,0x8C,0x1A,0x71,0x43,0x57,0xE5,0xEC,0x41
};
static const uint8_t s_gc512a_p[64]=
{
    0xC7,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc512a_a[64]=
{
    0xC4,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc512a_b[64]=
{
    0x60,0xC7,0x71,0x5A,0x78,0x90,0x31,0x50,0x61,0x47,0xEE,0xEB,0xD4,0xF9,0x2E,0x86,
    0xDD,0x90,0xDA,0x10,0x40,0x57,0xB4,0x4C,0x61,0x27,0x0D,0xF3,0x90,0xB0,0x3C,0xEE,
    0x65,0x62,0x0B,0xFD,0x1C,0x08,0xBD,0x79,0xE8,0xB0,0x1C,0x76,0x74,0x25,0xB8,0x34,
    0xDA,0xF1,0x67,0x66,0x2B,0x0B,0xBD,0xC1,0xDD,0x86,0xFC,0xED,0x5D,0x50,0xC2,0xE8
};
static const uint8_t s_gc512a_q[64]=
{
    0x75,0xB2,0x10,0x1F,0x41,0xB1,0xCD,0xCA,0x5D,0xB8,0xD2,0xFA,0xAB,0x38,0x4B,0x9B,
    0x60,0x60,0x05,0x4E,0x8D,0x2B,0xF2,0x6F,0x11,0x89,0x8D,0xF4,0x32,0x95,0xE6,0x27,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc512a_x[64]=
{
    0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc512a_y[64]=
{
    0xA4,0xF2,0x15,0x52,0xCB,0x89,0xA5,0x89,0xB8,0xF5,0x35,0xC2,0x5F,0xFE,0x28,0x80,
    0xE9,0x41,0x3A,0x0E,0xA5,0xE6,0x75,0x3D,0xE9,0x36,0xD0,0x4F,0xBE,0x26,0x16,0xDF,
    0x21,0xA9,0xEF,0xCB,0xFD,0x64,0x80,0x77,0xC1,0xAB,0xF1,0xAC,0x93,0x1C,0x5E,0xCE,
    0xE6,0x50,0x54,0xE2,0x16,0x88,0x1B,0xA6,0xE3,0x6A,0x83,0x7A,0xE8,0xCF,0x03,0x75
};
static const uint8_t s_gc512b_p[64]=
{
    0x6F,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc512b_a[64]=
{
    0x6C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc512b_b[64]=
{
    0x16,0x01,0x14,0xC5,0xC7,0xCB,0x8C,0xFB,0x6E,0x10,0xA3,0x1F,0xEE,0x8B,0xF7,0x50,
    0x9C,0xB6,0x1A,0xAD,0x6F,0x27,0x8B,0x7F,0x21,0x6D,0x41,0xB1,0x2D,0x5D,0x96,0x3E,
    0x9F,0x28,0x4B,0x6C,0x80,0xDC,0x85,0xBF,0xBC,0x38,0xF1,0x4A,0x61,0x7D,0x7C,0xB9,
    0x17,0x25,0x5E,0x6F,0xCF,0x06,0x3E,0x7E,0x45,0x41,0xC8,0x9D,0x45,0x1B,0x7D,0x68
};
static const uint8_t s_gc512b_q[64]=
{
    0xBD,0x25,0x4F,0x37,0x54,0x6C,0x34,0xC6,0x0E,0xEA,0x1B,0x10,0x12,0x67,0x99,0x8B,
    0xFA,0x0C,0xD4,0xD9,0x7B,0xB7,0xFD,0xAC,0x45,0xA5,0x65,0x25,0x14,0xEC,0xA1,0x49,
    0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x80
};
static const uint8_t s_gc512b_x[64]=
{
    0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc512b_y[64]=
{
    0xBD,0x41,0xFE,0x80,0x07,0x34,0x21,0x7E,0xEC,0xEE,0x4C,0xF9,0x55,0x10,0x04,0x28,
    0x88,0x39,0xC0,0xF8,0xAA,0xBC,0x2C,0x15,0x39,0x4A,0xDF,0x1E,0xFD,0x28,0xB2,0xDC,
    0x35,0x73,0xEC,0xC8,0xE6,0xD9,0x6D,0xBE,0x13,0xC2,0x78,0x75,0x69,0x3B,0x12,0x3C,
    0x0F,0x94,0xA8,0x47,0x36,0x1E,0x07,0x2C,0x4C,0x09,0x9B,0x38,0xDA,0x7E,0x8F,0x1A
};
static const uint8_t s_gc512c_p[64]=
{
    0xC7,0xFD,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF
};
static const uint8_t s_gc512c_a[64]=
{
    0xD3,0x9B,0x68,0x39,0x6F,0x54,0xB6,0x2E,0x2A,0x9F,0xDA,0x1F,0x95,0x7F,0xD9,0x2A,
    0xFF,0x50,0xCF,0x6F,0xF4,0x71,0xDE,0x2A,0xD9,0xED,0xC9,0xE2,0xC0,0x61,0xE8,0x46,
    0x45,0x06,0x43,0xE1,0x68,0x1C,0xE4,0x4D,0x64,0x66,0xB8,0x0E,0x98,0xC8,0x7B,0x18,
    0xFB,0x22,0xC7,0xD2,0x29,0xA5,0x85,0x54,0x87,0x21,0xA7,0x14,0xE5,0x03,0x92,0xDC
};
static const uint8_t s_gc512c_b[64]=
{
    0xE1,0x57,0x25,0x31,0xA5,0x19,0x23,0x8D,0x3C,0x0A,0xBF,0xF5,0xA5,0xC7,0x8C,0x2B,
    0xB5,0xF3,0xFE,0x8B,0x4B,0x28,0xE0,0x8D,0xC1,0xD2,0x19,0xF7,0xFF,0xC2,0xCB,0x38,
    0xE0,0xAD,0xE5,0x0D,0x4F,0x2E,0xDA,0xFF,0x57,0x4B,0x9F,0xF6,0xA9,0xB6,0xEF,0xC7,
    0x6A,0xF1,0x37,0xCF,0x52,0x29,0xC1,0x8A,0x2C,0x6C,0xBC,0xCE,0x28,0xEE,0xC4,0xB4
};
static const uint8_t s_gc512c_q[64]=
{
    0xED,0x23,0xF0,0x47,0xEF,0x3C,0x62,0x94,0x26,0xA1,0x69,0xA7,0xE7,0xA9,0xED,0xC8,
    0x2C,0x50,0x47,0x51,0xFF,0xA9,0x33,0x4C,0x00,0xAB,0x06,0x65,0xA4,0xDB,0x8C,0xC9,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,
    0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x3F
};
static const uint8_t s_gc512c_x[64]=
{
    0x48,0x01,0x95,0xC1,0x28,0x79,0xBC,0xC5,0xAA,0x97,0xAE,0x7E,0x48,0x85,0xFB,0xC6,
    0x10,0x36,0xED,0xB9,0x3D,0x03,0xB9,0xA7,0xF2,0x2B,0x60,0xAE,0xA7,0x72,0x72,0xA2,
    0x3A,0x04,0xEA,0x4C,0x07,0xF7,0x85,0xD3,0x21,0xF0,0xAE,0xCB,0xA9,0xB7,0x95,0x22,
    0xDE,0xF5,0x3E,0x59,0xCE,0x41,0xE2,0xEB,0xBD,0xE7,0x3D,0xC2,0xDF,0x1E,0xE3,0xE2
};
static const uint8_t s_gc512c_y[64]=
{
    0x0F,0xC4,0xDD,0x9A,0x9A,0x6E,0x39,0xD0,0x07,0xAE,0x4B,0x85,0xAA,0x26,0xF7,0x04,
    0x63,0x3B,0x42,0x22,0x58,0xD8,0x32,0xEF,0xD2,0x1E,0x02,0xE3,0x33,0x2D,0x8E,0xE1,
    0x9B,0xFF,0x90,0x20,0x3D,0x8C,0x10,0x8C,0x8B,0x37,0x27,0x65,0x4D,0x80,0x39,0x79,
    0x57,0xB8,0x1C,0x91,0xF5,0xCF,0xBC,0xAB,0x99,0xB8,0x5E,0x5B,0xD9,0x40,0xCE,0xF5
};

static const uint8_t s_oid_gc512t[9]={0x2A,0x85,0x03,0x07,0x01,0x02,0x01,0x02,0x00};

static const uint8_t s_gc512t_p[64]=
{
    0x73,0x63,0xBE,0x28,0xF5,0xBB,0x64,0x16,0xD8,0x4D,0x22,0xAC,0x6F,0x33,0xB8,0x35,
    0x6D,0x54,0xE4,0x80,0x7E,0x04,0x58,0x04,0x4A,0x70,0xF4,0x1A,0x74,0x52,0xD8,0xF1,
    0x5D,0xD1,0xD2,0xB5,0x09,0x7C,0xEB,0xD4,0x04,0x0F,0xB9,0xFF,0xB2,0x14,0x2B,0x92,
    0x80,0xEE,0x2F,0x6B,0x7B,0x26,0x0D,0x55,0xC7,0x23,0x00,0xFE,0xD1,0xAC,0x31,0x45
};
static const uint8_t s_gc512t_a[64]=
{
    0x07,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};
static const uint8_t s_gc512t_b[64]=
{
    0xDC,0x2A,0x30,0x4F,0x08,0xA3,0xD0,0xFA,0x97,0x68,0xDD,0x2A,0x0C,0x54,0x9E,0xBC,
    0x74,0xCF,0xE0,0x58,0xCA,0x89,0x0A,0x48,0x22,0x73,0xAD,0xB2,0x13,0x40,0x83,0x61,
    0x43,0xAC,0xA1,0xEC,0x49,0xB6,0x88,0xD7,0xFD,0x00,0x94,0xE4,0x77,0xF3,0xC5,0x8B,
    0x74,0xEB,0x57,0x4E,0xA5,0xCF,0xD8,0x29,0xDA,0x16,0x11,0xA3,0x06,0x08,0xFF,0x1C
};
static const uint8_t s_gc512t_q[64]=
{
    0xDF,0xE6,0xE6,0x87,0xF1,0xAA,0x44,0xD6,0x95,0xC5,0x23,0xBE,0xED,0x25,0x6E,0xD8,
    0xF1,0x23,0xC4,0xEC,0x5E,0x5C,0x90,0x19,0xC7,0xBA,0x1D,0xCB,0x7E,0x2D,0x2F,0xA8,
    0x5D,0xD1,0xD2,0xB5,0x09,0x7C,0xEB,0xD4,0x04,0x0F,0xB9,0xFF,0xB2,0x14,0x2B,0x92,
    0x80,0xEE,0x2F,0x6B,0x7B,0x26,0x0D,0x55,0xC7,0x23,0x00,0xFE,0xD1,0xAC,0x31,0x45
};
static const uint8_t s_gc512t_x[64]=
{
    0x9A,0x8A,0x24,0x20,0xB1,0xF1,0x30,0xB5,0xB4,0x33,0xAC,0x7F,0x97,0x49,0xC8,0x8B,
    0xE2,0x04,0xE8,0xEE,0xA7,0x0A,0xB6,0xC6,0x8D,0x83,0xCD,0x62,0x12,0x61,0x60,0xFD,
    0x62,0xD7,0x8C,0xA6,0x93,0x10,0xF9,0x25,0xC8,0x7C,0x05,0xD7,0xB3,0xB3,0x13,0x52,
    0x6C,0x7A,0xFD,0xBB,0x6E,0xBF,0x96,0xF3,0x30,0xEE,0x72,0x45,0xC6,0x9C,0xD1,0x24
};
static const uint8_t s_gc512t_y[64]=
{
    0x1E,0x37,0xDD,0x1A,0xCB,0x92,0xBB,0x6D,0x0B,0x64,0x24,0x1B,0xB9,0x18,0x1A,0xDC,
    0x43,0x4E,0xEE,0xE1,0x51,0x33,0xEB,0xF7,0x6B,0x49,0xF1,0x77,0x6D,0x15,0xAB,0x83,
    0x2C,0x9B,0xF3,0x59,0xC2,0x47,0x24,0xF3,0xC3,0xF2,0xE5,0x91,0x1E,0x06,0xBF,0xCF,
    0xDD,0xAC,0x57,0xC8,0x13,0x06,0x02,0x0D,0x6E,0xCE,0xD2,0x3B,0xA4,0x12,0xB3,0x2B
};

static const hgost_curve_t s_gost_curves[8]=
{
    {HGOST_CURVE_GC256A,0x22,0x0709,32,4,s_gc256a_p,s_gc256a_a,s_gc256a_b,s_gc256a_q,s_gc256a_x,s_gc256a_y,s_oid_gc256a,sizeof(s_oid_gc256a)},
    {HGOST_CURVE_GC256B,0x23,0x070A,32,1,s_gc256b_p,s_gc256b_a,s_gc256b_b,s_gc256b_q,s_gc256b_x,s_gc256b_y,s_oid_gc256b,sizeof(s_oid_gc256b)},
    {HGOST_CURVE_GC256C,0x24,0x070B,32,1,s_gc256c_p,s_gc256c_a,s_gc256c_b,s_gc256c_q,s_gc256c_x,s_gc256c_y,s_oid_gc256c,sizeof(s_oid_gc256c)},
    {HGOST_CURVE_GC256D,0x25,0x070C,32,1,s_gc256d_p,s_gc256d_a,s_gc256d_b,s_gc256d_q,s_gc256d_x,s_gc256d_y,s_oid_gc256d,sizeof(s_oid_gc256d)},
    {HGOST_CURVE_GC512A,0x26,0x070D,64,1,s_gc512a_p,s_gc512a_a,s_gc512a_b,s_gc512a_q,s_gc512a_x,s_gc512a_y,s_oid_gc512a,sizeof(s_oid_gc512a)},
    {HGOST_CURVE_GC512B,0x27,0x070E,64,1,s_gc512b_p,s_gc512b_a,s_gc512b_b,s_gc512b_q,s_gc512b_x,s_gc512b_y,s_oid_gc512b,sizeof(s_oid_gc512b)},
    {HGOST_CURVE_GC512C,0x28,0x070F,64,4,s_gc512c_p,s_gc512c_a,s_gc512c_b,s_gc512c_q,s_gc512c_x,s_gc512c_y,s_oid_gc512c,sizeof(s_oid_gc512c)},
    {HGOST_CURVE_GC512_TEST,0,0,64,1,s_gc512t_p,s_gc512t_a,s_gc512t_b,s_gc512t_q,s_gc512t_x,s_gc512t_y,s_oid_gc512t,sizeof(s_oid_gc512t)}
};

const hgost_curve_t *hgost_curve_get(hgost_curve_id_t id)
{
    if((id<HGOST_CURVE_GC256A)||(id>HGOST_CURVE_GC512_TEST))
    {
        return NULL;
    }
    return &s_gost_curves[(size_t)id];
}

bool hgost_curve_id_from_oid(const uint8_t *oid,size_t oid_length,hgost_curve_id_t *id)
{
    if((oid==NULL)||(id==NULL))
    {
        return false;
    }
    for(size_t i=0;i<sizeof(s_gost_curves)/sizeof(s_gost_curves[0]);i++)
    {
        if((s_gost_curves[i].oid_length==oid_length)&&(memcmp(s_gost_curves[i].oid,oid,oid_length)==0))
        {
            *id=s_gost_curves[i].id;
            return true;
        }
    }
    return false;
}

static void s_bn_zero(hgost_bn_t *value)
{
    memset(value,0,sizeof(*value));
}

static void s_bn_one(hgost_bn_t *value)
{
    s_bn_zero(value);
    value->limb[0]=1;
}

static void s_bn_copy(hgost_bn_t *dst,const hgost_bn_t *src)
{
    memcpy(dst,src,sizeof(*dst));
}

static void s_bn_select(hgost_bn_t *dst,uint32_t mask,const hgost_bn_t *if_true,const hgost_bn_t *if_false)
{
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        dst->limb[i]=(if_true->limb[i]&mask)|(if_false->limb[i]&(~mask));
    }
}

#if HGOST_CONSTANT_TIME
static void s_point_select(hgost_point_t *dst,uint32_t mask,const hgost_point_t *if_true,const hgost_point_t *if_false)
{
    s_bn_select(&dst->x,mask,&if_true->x,&if_false->x);
    s_bn_select(&dst->y,mask,&if_true->y,&if_false->y);
    s_bn_select(&dst->z,mask,&if_true->z,&if_false->z);
}
#endif


static bool s_bn_is_zero(const hgost_bn_t *value)
{
    uint64_t aggregate=0;
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        aggregate|=value->limb[i];
    }
    return hconstant_time_is_zero_u64(aggregate)!=0;
}

static int s_bn_cmp(const hgost_bn_t *left,const hgost_bn_t *right)
{
    uint64_t borrow=0;
    uint64_t aggregate=0;
    uint64_t word=0;
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        aggregate|=((uint64_t)left->limb[i])^((uint64_t)right->limb[i]);
        borrow=hct_sub_word(left->limb[i],right->limb[i],borrow,&word);
    }
    uint64_t is_equal=hconstant_time_is_zero_u64(aggregate);
    int64_t sign=(int64_t)1-(int64_t)(borrow<<1);
    return (int)(sign*(int64_t)(is_equal^1u));
}

static void s_bn_from_le(hgost_bn_t *value,const uint8_t *bytes,size_t length)
{
    s_bn_zero(value);
    for(size_t i=0;i<length;i++)
    {
        size_t limb=i/4;
        if(limb>=HGOST_BN_LIMBS)
        {
            break;
        }
        value->limb[limb]|=(uint32_t)bytes[i]<<((i%4)*8);
    }
}

static void s_bn_to_le(const hgost_bn_t *value,uint8_t *bytes,size_t length)
{
    for(size_t i=0;i<length;i++)
    {
        size_t limb=i/4;
        if(limb<HGOST_BN_LIMBS)
        {
            bytes[i]=(uint8_t)(value->limb[limb]>>((i%4)*8));
        }
        else
        {
            bytes[i]=0;
        }
    }
}

static uint32_t s_bn_add_raw(hgost_bn_t *result,const hgost_bn_t *left,const hgost_bn_t *right)
{
    uint64_t carry=0;
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        uint64_t sum=(uint64_t)left->limb[i]+(uint64_t)right->limb[i]+carry;
        result->limb[i]=(uint32_t)sum;
        carry=sum>>32;
    }
    return (uint32_t)carry;
}

static uint32_t s_bn_sub_raw(hgost_bn_t *result,const hgost_bn_t *left,const hgost_bn_t *right)
{
    uint64_t borrow=0;
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        uint64_t left_value=left->limb[i];
        uint64_t right_value=(uint64_t)right->limb[i]+borrow;
        if(left_value<right_value)
        {
            result->limb[i]=(uint32_t)(left_value+0x100000000ULL-right_value);
            borrow=1;
        }
        else
        {
            result->limb[i]=(uint32_t)(left_value-right_value);
            borrow=0;
        }
    }
    return (uint32_t)borrow;
}

static void s_bn_mod_add(hgost_bn_t *result,const hgost_bn_t *left,const hgost_bn_t *right,const hgost_bn_t *mod)
{
    hgost_bn_t sub;
    uint32_t carry=s_bn_add_raw(result,left,right);
    uint32_t borrow=s_bn_sub_raw(&sub,result,mod);
    uint32_t take=(uint32_t)((carry!=0u)||(borrow==0u));
    uint32_t mask=(uint32_t)hconstant_time_mask_u64(take);
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        result->limb[i]=(sub.limb[i]&mask)|(result->limb[i]&(~mask));
    }
}

static void s_bn_mod_sub(hgost_bn_t *result,const hgost_bn_t *left,const hgost_bn_t *right,const hgost_bn_t *mod)
{
    hgost_bn_t added;
    uint32_t borrow=s_bn_sub_raw(result,left,right);
    s_bn_add_raw(&added,result,mod);
    uint32_t mask=(uint32_t)hconstant_time_mask_u64(borrow);
    for(size_t i=0;i<HGOST_BN_LIMBS;i++)
    {
        result->limb[i]=(added.limb[i]&mask)|(result->limb[i]&(~mask));
    }
}

static void s_bn_mod_double(hgost_bn_t *result,const hgost_bn_t *value,const hgost_bn_t *mod)
{
    s_bn_mod_add(result,value,value,mod);
}

static uint32_t s_bn_mont_n0(uint32_t modulus_low)
{
    uint32_t inv=1;
    for(size_t i=0;i<5;i++)
    {
        inv*=(uint32_t)(2U-modulus_low*inv);
    }
    return (uint32_t)(0U-inv);
}


static void s_mod_ctx_init(hgost_mod_context_t *ctx,const uint8_t *modulus,size_t bytes)
{
    memset(ctx,0,sizeof(*ctx));
    ctx->words=bytes/sizeof(uint32_t);
    s_bn_from_le(&ctx->mod,modulus,bytes);
    ctx->n0=s_bn_mont_n0(ctx->mod.limb[0]);
    hgost_bn_t value;
    s_bn_one(&value);
    size_t bits=32*ctx->words;
    for(size_t i=0;i<bits;i++)
    {
        s_bn_mod_double(&value,&value,&ctx->mod);
    }
    s_bn_copy(&ctx->one_mont,&value);
    for(size_t i=0;i<bits;i++)
    {
        s_bn_mod_double(&value,&value,&ctx->mod);
    }
    s_bn_copy(&ctx->r2,&value);
}

static void s_bn_mont_mul(hgost_bn_t *out,const hgost_bn_t *a,const hgost_bn_t *b,const hgost_mod_context_t *ctx)
{
    hgost_bn_t result;
    s_bn_zero(&result);
    uint32_t t_high=0;
    size_t words=ctx->words;
    for(size_t i=0;i<words;i++)
    {
        uint64_t carry=0;
        uint32_t bi=b->limb[i];
        for(size_t j=0;j<words;j++)
        {
            uint64_t sum=(uint64_t)result.limb[j]+(uint64_t)a->limb[j]*(uint64_t)bi+carry;
            result.limb[j]=(uint32_t)sum;
            carry=sum>>32;
        }
        uint64_t high_sum=(uint64_t)t_high+carry;
        uint32_t extra=(uint32_t)(high_sum>>32);
        t_high=(uint32_t)high_sum;
        uint32_t m=(uint32_t)(result.limb[0]*ctx->n0);
        uint64_t reduce=(uint64_t)result.limb[0]+(uint64_t)m*(uint64_t)ctx->mod.limb[0];
        carry=reduce>>32;
        for(size_t j=1;j<words;j++)
        {
            uint64_t sum=(uint64_t)result.limb[j]+(uint64_t)m*(uint64_t)ctx->mod.limb[j]+carry;
            result.limb[j-1]=(uint32_t)sum;
            carry=sum>>32;
        }
        uint64_t top=(uint64_t)t_high+carry;
        result.limb[words-1]=(uint32_t)top;
        t_high=extra+(uint32_t)(top>>32);
    }
    for(size_t round=0;round<2;round++)
    {
        uint32_t candidate[HGOST_BN_LIMBS];
        uint64_t borrow=0;
        for(size_t j=0;j<words;j++)
        {
            uint64_t sub=(uint64_t)ctx->mod.limb[j]+borrow;
            uint64_t cur=result.limb[j];
            candidate[j]=(uint32_t)(cur-sub);
            borrow=(cur<sub);
        }
        uint32_t take=(uint32_t)((t_high!=0u)||(borrow==0));
        uint32_t mask=(uint32_t)hconstant_time_mask_u64(take);
        for(size_t j=0;j<words;j++)
        {
            result.limb[j]=(candidate[j]&mask)|(result.limb[j]&(~mask));
        }
        uint32_t next_high=t_high-(uint32_t)borrow;
        t_high=(next_high&mask)|(t_high&(~mask));
    }
    for(size_t i=words;i<HGOST_BN_LIMBS;i++)
    {
        result.limb[i]=0;
    }
    s_bn_copy(out,&result);
}

static void s_bn_to_mont(hgost_bn_t *out,const hgost_bn_t *a,const hgost_mod_context_t *ctx)
{
    s_bn_mont_mul(out,a,&ctx->r2,ctx);
}

static void s_bn_from_mont(hgost_bn_t *out,const hgost_bn_t *a,const hgost_mod_context_t *ctx)
{
    hgost_bn_t one;
    s_bn_one(&one);
    s_bn_mont_mul(out,a,&one,ctx);
}

static void s_bn_mod_mul(hgost_bn_t *out,const hgost_bn_t *a,const hgost_bn_t *b,const hgost_mod_context_t *ctx)
{
    hgost_bn_t am,bm,rm;
    s_bn_to_mont(&am,a,ctx);
    s_bn_to_mont(&bm,b,ctx);
    s_bn_mont_mul(&rm,&am,&bm,ctx);
    s_bn_from_mont(out,&rm,ctx);
}

static void s_bn_mod_mul_small(hgost_bn_t *value,uint8_t multiplier,const hgost_mod_context_t *ctx)
{
    if(multiplier==1)
    {
        return;
    }
    hgost_bn_t factor;
    s_bn_zero(&factor);
    factor.limb[0]=multiplier;
    s_bn_mod_mul(value,value,&factor,ctx);
}

static void s_bn_mod_reduce(hgost_bn_t *out,const hgost_bn_t *value,const hgost_bn_t *mod)
{
    hgost_bn_t rem;
    s_bn_zero(&rem);
    for(size_t bit=HGOST_BN_BITS;bit>0;bit--)
    {
        uint32_t carry=0;
        for(size_t i=0;i<HGOST_BN_LIMBS;i++)
        {
            uint32_t next=rem.limb[i]>>31;
            rem.limb[i]=(rem.limb[i]<<1)|carry;
            carry=next;
        }
        size_t index=bit-1;
        rem.limb[0]|=(value->limb[index/32]>>(index%32))&1u;
        uint32_t difference[HGOST_BN_LIMBS];
        uint64_t borrow=0;
        for(size_t j=0;j<HGOST_BN_LIMBS;j++)
        {
            uint64_t cur=rem.limb[j];
            uint64_t sub=(uint64_t)mod->limb[j]+borrow;
            difference[j]=(uint32_t)(cur-sub);
            borrow=(cur<sub);
        }
        uint32_t take=(uint32_t)((carry!=0u)||(borrow==0));
        uint32_t mask=(uint32_t)hconstant_time_mask_u64(take);
        for(size_t j=0;j<HGOST_BN_LIMBS;j++)
        {
            rem.limb[j]=(difference[j]&mask)|(rem.limb[j]&(~mask));
        }
    }
    s_bn_copy(out,&rem);
}

static bool s_bn_bit(const hgost_bn_t *value,size_t bit)
{
    return ((value->limb[bit/32]>>(bit%32))&1u)!=0;
}

static void s_bn_mod_inv(hgost_bn_t *out,const hgost_bn_t *a,const hgost_mod_context_t *ctx)
{
    /* 素数模逆：a^(m-2) mod m */
    hgost_bn_t exponent;
    hgost_bn_t two;
    s_bn_zero(&two);
    two.limb[0]=2;
    s_bn_sub_raw(&exponent,&ctx->mod,&two);
    hgost_bn_t base,result,base_mont,result_mont,temp;
    s_bn_mod_reduce(&base,a,&ctx->mod);
    s_bn_to_mont(&base_mont,&base,ctx);
    s_bn_copy(&result_mont,&ctx->one_mont);
    for(size_t bit=HGOST_BN_LIMBS*32;bit>0;bit--)
    {
        hgost_bn_t multiplied;
        s_bn_mont_mul(&temp,&result_mont,&result_mont,ctx);
        s_bn_mont_mul(&multiplied,&temp,&base_mont,ctx);
        uint32_t condition=(uint32_t)s_bn_bit(&exponent,bit-1);
        uint32_t mask=(uint32_t)hconstant_time_mask_u64(condition);
        s_bn_select(&result_mont,mask,&multiplied,&temp);
    }
    s_bn_from_mont(&result,&result_mont,ctx);
    s_bn_copy(out,&result);
}

static void s_bn_neg(hgost_bn_t *out,const hgost_bn_t *a,const hgost_bn_t *mod)
{
    hgost_bn_t zero;
    s_bn_zero(&zero);
    s_bn_mod_sub(out,&zero,a,mod);
}

static void s_point_infinity(hgost_point_t *point)
{
    memset(point,0,sizeof(*point));
}

static bool s_point_is_infinity(const hgost_point_t *point)
{
    return s_bn_is_zero(&point->z);
}

static void s_ecc_ctx_init(hgost_ecc_context_t *ctx,const hgost_curve_t *curve)
{
    memset(ctx,0,sizeof(*ctx));
    ctx->curve=curve;
    s_mod_ctx_init(&ctx->p_ctx,curve->p,curve->bytes);
    s_mod_ctx_init(&ctx->q_ctx,curve->q,curve->bytes);
    hgost_bn_t a,b,gx,gy;
    s_bn_from_le(&a,curve->a,curve->bytes);
    s_bn_from_le(&b,curve->b,curve->bytes);
    s_bn_from_le(&gx,curve->x,curve->bytes);
    s_bn_from_le(&gy,curve->y,curve->bytes);
    s_bn_to_mont(&ctx->a_mont,&a,&ctx->p_ctx);
    s_bn_to_mont(&ctx->b_mont,&b,&ctx->p_ctx);
    s_bn_to_mont(&ctx->g.x,&gx,&ctx->p_ctx);
    s_bn_to_mont(&ctx->g.y,&gy,&ctx->p_ctx);
    s_bn_copy(&ctx->g.z,&ctx->p_ctx.one_mont);
}

static void s_point_double(hgost_point_t *result,const hgost_point_t *point,const hgost_ecc_context_t *ctx)
{
#if HGOST_CONSTANT_TIME
    const hgost_bn_t *mod=&ctx->p_ctx.mod;
    hgost_bn_t y2,xy2,s,z2,z4,x2,m,t1,t2,t3;
    s_bn_mont_mul(&y2,&point->y,&point->y,&ctx->p_ctx);
    s_bn_mont_mul(&xy2,&point->x,&y2,&ctx->p_ctx);
    s_bn_mod_add(&s,&xy2,&xy2,mod);
    s_bn_mod_add(&s,&s,&s,mod);
    s_bn_mont_mul(&z2,&point->z,&point->z,&ctx->p_ctx);
    s_bn_mont_mul(&z4,&z2,&z2,&ctx->p_ctx);
    s_bn_mont_mul(&x2,&point->x,&point->x,&ctx->p_ctx);
    s_bn_mod_add(&m,&x2,&x2,mod);
    s_bn_mod_add(&m,&m,&x2,mod);
    s_bn_mont_mul(&t1,&ctx->a_mont,&z4,&ctx->p_ctx);
    s_bn_mod_add(&m,&m,&t1,mod);
    hgost_bn_t x3,y4,y3;
    s_bn_mont_mul(&x3,&m,&m,&ctx->p_ctx);
    s_bn_mod_sub(&x3,&x3,&s,mod);
    s_bn_mod_sub(&x3,&x3,&s,mod);
    s_bn_mont_mul(&y4,&y2,&y2,&ctx->p_ctx);
    s_bn_mod_sub(&t1,&s,&x3,mod);
    s_bn_mont_mul(&t1,&m,&t1,&ctx->p_ctx);
    s_bn_mod_add(&t2,&y4,&y4,mod);
    s_bn_mod_add(&t2,&t2,&t2,mod);
    s_bn_mod_add(&t2,&t2,&t2,mod);
    s_bn_mod_sub(&y3,&t1,&t2,mod);
    s_bn_mont_mul(&t3,&point->y,&point->z,&ctx->p_ctx);
    s_bn_mod_add(&t3,&t3,&t3,mod);
    uint32_t infinity=s_bn_is_zero(&t3)?1u:0u;
    uint32_t mask=(uint32_t)hconstant_time_mask_u64(infinity);
    hgost_bn_t zero;
    s_bn_zero(&zero);
    s_bn_select(&result->x,mask,&zero,&x3);
    s_bn_select(&result->y,mask,&zero,&y3);
    s_bn_select(&result->z,mask,&zero,&t3);
    hsecure_zero(&y2,sizeof(y2));
    hsecure_zero(&xy2,sizeof(xy2));
    hsecure_zero(&s,sizeof(s));
    hsecure_zero(&z2,sizeof(z2));
    hsecure_zero(&z4,sizeof(z4));
    hsecure_zero(&x2,sizeof(x2));
    hsecure_zero(&m,sizeof(m));
    hsecure_zero(&t1,sizeof(t1));
    hsecure_zero(&t2,sizeof(t2));
    hsecure_zero(&x3,sizeof(x3));
    hsecure_zero(&y4,sizeof(y4));
    hsecure_zero(&y3,sizeof(y3));
    hsecure_zero(&t3,sizeof(t3));
#else

    if(s_point_is_infinity(point)||s_bn_is_zero(&point->y))
    {
        s_point_infinity(result);
        return;
    }
    const hgost_bn_t *mod=&ctx->p_ctx.mod;
    hgost_bn_t y2,xy2,s,z2,z4,x2,m,t1,t2,t3;
    s_bn_mont_mul(&y2,&point->y,&point->y,&ctx->p_ctx);
    s_bn_mont_mul(&xy2,&point->x,&y2,&ctx->p_ctx);
    s_bn_mod_add(&s,&xy2,&xy2,mod);
    s_bn_mod_add(&s,&s,&s,mod); /* S=4XY^2 */
    s_bn_mont_mul(&z2,&point->z,&point->z,&ctx->p_ctx);
    s_bn_mont_mul(&z4,&z2,&z2,&ctx->p_ctx);
    s_bn_mont_mul(&x2,&point->x,&point->x,&ctx->p_ctx);
    s_bn_mod_add(&m,&x2,&x2,mod);
    s_bn_mod_add(&m,&m,&x2,mod); /* 3X^2 */
    s_bn_mont_mul(&t1,&ctx->a_mont,&z4,&ctx->p_ctx);
    s_bn_mod_add(&m,&m,&t1,mod);
    /* X3 = M^2 - 2S */
    hgost_bn_t x3;
    s_bn_mont_mul(&x3,&m,&m,&ctx->p_ctx);
    s_bn_mod_sub(&x3,&x3,&s,mod);
    s_bn_mod_sub(&x3,&x3,&s,mod);
    /* Y3 = M*(S-X3) - 8*Y^4 */
    hgost_bn_t y4;
    s_bn_mont_mul(&y4,&y2,&y2,&ctx->p_ctx);
    s_bn_mod_sub(&t1,&s,&x3,mod);
    s_bn_mont_mul(&t1,&m,&t1,&ctx->p_ctx);
    s_bn_mod_add(&t2,&y4,&y4,mod);
    s_bn_mod_add(&t2,&t2,&t2,mod);
    s_bn_mod_add(&t2,&t2,&t2,mod);
    s_bn_mod_sub(&t1,&t1,&t2,mod);
    s_bn_mont_mul(&y2,&point->y,&point->z,&ctx->p_ctx);
    s_bn_mod_add(&t3,&y2,&y2,mod);
    s_point_infinity(result);
    s_bn_copy(&result->x,&x3);
    s_bn_copy(&result->y,&t1);
    s_bn_copy(&result->z,&t3);
#endif
}

static void s_point_add(hgost_point_t *result,const hgost_point_t *p,const hgost_point_t *q,const hgost_ecc_context_t *ctx)
{
#if HGOST_CONSTANT_TIME
    const hgost_bn_t *mod=&ctx->p_ctx.mod;
    hgost_bn_t z1z1,z2z2,u1,u2,s1,s2,h,r,h2,h3,v,x3,y3,t1,t2,z3;
    s_bn_mont_mul(&z1z1,&p->z,&p->z,&ctx->p_ctx);
    s_bn_mont_mul(&z2z2,&q->z,&q->z,&ctx->p_ctx);
    s_bn_mont_mul(&u1,&p->x,&z2z2,&ctx->p_ctx);
    s_bn_mont_mul(&u2,&q->x,&z1z1,&ctx->p_ctx);
    s_bn_mont_mul(&t1,&q->z,&z2z2,&ctx->p_ctx);
    s_bn_mont_mul(&s1,&p->y,&t1,&ctx->p_ctx);
    s_bn_mont_mul(&t1,&p->z,&z1z1,&ctx->p_ctx);
    s_bn_mont_mul(&s2,&q->y,&t1,&ctx->p_ctx);
    s_bn_mod_sub(&h,&u2,&u1,mod);
    s_bn_mod_sub(&r,&s2,&s1,mod);
    s_bn_mont_mul(&h2,&h,&h,&ctx->p_ctx);
    s_bn_mont_mul(&h3,&h2,&h,&ctx->p_ctx);
    s_bn_mont_mul(&v,&u1,&h2,&ctx->p_ctx);
    s_bn_mont_mul(&x3,&r,&r,&ctx->p_ctx);
    s_bn_mod_sub(&x3,&x3,&h3,mod);
    s_bn_mod_sub(&x3,&x3,&v,mod);
    s_bn_mod_sub(&x3,&x3,&v,mod);
    s_bn_mod_sub(&t1,&v,&x3,mod);
    s_bn_mont_mul(&y3,&r,&t1,&ctx->p_ctx);
    s_bn_mont_mul(&t2,&s1,&h3,&ctx->p_ctx);
    s_bn_mod_sub(&y3,&y3,&t2,mod);
    s_bn_mont_mul(&z3,&p->z,&q->z,&ctx->p_ctx);
    s_bn_mont_mul(&z3,&z3,&h,&ctx->p_ctx);

    hgost_point_t generic,doubled,infinity,temporary;
    s_bn_copy(&generic.x,&x3);
    s_bn_copy(&generic.y,&y3);
    s_bn_copy(&generic.z,&z3);
    s_point_double(&doubled,p,ctx);
    s_point_infinity(&infinity);

    uint64_t h_zero=s_bn_is_zero(&h)?1u:0u;
    uint64_t r_zero=s_bn_is_zero(&r)?1u:0u;
    uint32_t same=(uint32_t)hconstant_time_mask_u64(h_zero&r_zero);
    uint32_t opposite=(uint32_t)hconstant_time_mask_u64(h_zero&(r_zero^1u));
    s_point_select(&temporary,same,&doubled,&generic);
    s_point_select(&temporary,opposite,&infinity,&temporary);
    uint32_t p_inf=(uint32_t)hconstant_time_mask_u64(s_bn_is_zero(&p->z)?1u:0u);
    uint32_t q_inf=(uint32_t)hconstant_time_mask_u64(s_bn_is_zero(&q->z)?1u:0u);
    s_point_select(&temporary,p_inf,q,&temporary);
    s_point_select(&temporary,q_inf,p,&temporary);
    *result=temporary;
    hsecure_zero(&z1z1,sizeof(z1z1));
    hsecure_zero(&z2z2,sizeof(z2z2));
    hsecure_zero(&u1,sizeof(u1));
    hsecure_zero(&u2,sizeof(u2));
    hsecure_zero(&s1,sizeof(s1));
    hsecure_zero(&s2,sizeof(s2));
    hsecure_zero(&h,sizeof(h));
    hsecure_zero(&r,sizeof(r));
    hsecure_zero(&h2,sizeof(h2));
    hsecure_zero(&h3,sizeof(h3));
    hsecure_zero(&v,sizeof(v));
    hsecure_zero(&x3,sizeof(x3));
    hsecure_zero(&y3,sizeof(y3));
    hsecure_zero(&t1,sizeof(t1));
    hsecure_zero(&t2,sizeof(t2));
    hsecure_zero(&z3,sizeof(z3));
    hsecure_zero(&generic,sizeof(generic));
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&infinity,sizeof(infinity));
    hsecure_zero(&temporary,sizeof(temporary));
#else

    if(s_point_is_infinity(p))
    {
        *result=*q;
        return;
    }
    if(s_point_is_infinity(q))
    {
        *result=*p;
        return;
    }
    const hgost_bn_t *mod=&ctx->p_ctx.mod;
    hgost_bn_t z1z1,z2z2,u1,u2,s1,s2,h,r,h2,h3,v,x3,y3,t1;
    s_bn_mont_mul(&z1z1,&p->z,&p->z,&ctx->p_ctx);
    s_bn_mont_mul(&z2z2,&q->z,&q->z,&ctx->p_ctx);
    s_bn_mont_mul(&u1,&p->x,&z2z2,&ctx->p_ctx);
    s_bn_mont_mul(&u2,&q->x,&z1z1,&ctx->p_ctx);
    s_bn_mont_mul(&t1,&q->z,&z2z2,&ctx->p_ctx);
    s_bn_mont_mul(&s1,&p->y,&t1,&ctx->p_ctx);
    s_bn_mont_mul(&t1,&p->z,&z1z1,&ctx->p_ctx);
    s_bn_mont_mul(&s2,&q->y,&t1,&ctx->p_ctx);
    s_bn_mod_sub(&h,&u2,&u1,mod);
    s_bn_mod_sub(&r,&s2,&s1,mod);
    if(s_bn_is_zero(&h))
    {
        if(s_bn_is_zero(&r))
        {
            s_point_double(result,p,ctx);
        }
        else
        {
            s_point_infinity(result);
        }
        return;
    }
    s_bn_mont_mul(&h2,&h,&h,&ctx->p_ctx);
    s_bn_mont_mul(&h3,&h2,&h,&ctx->p_ctx);
    s_bn_mont_mul(&v,&u1,&h2,&ctx->p_ctx);
    s_bn_mont_mul(&x3,&r,&r,&ctx->p_ctx);
    s_bn_mod_sub(&x3,&x3,&h3,mod);
    s_bn_mod_sub(&x3,&x3,&v,mod);
    s_bn_mod_sub(&x3,&x3,&v,mod);
    s_bn_mod_sub(&t1,&v,&x3,mod);
    s_bn_mont_mul(&y3,&r,&t1,&ctx->p_ctx);
    s_bn_mont_mul(&t1,&s1,&h3,&ctx->p_ctx);
    s_bn_mod_sub(&y3,&y3,&t1,mod);
    hgost_bn_t z3;
    s_bn_mont_mul(&z3,&p->z,&q->z,&ctx->p_ctx);
    s_bn_mont_mul(&z3,&z3,&h,&ctx->p_ctx);
    s_point_infinity(result);
    s_bn_copy(&result->x,&x3);
    s_bn_copy(&result->y,&y3);
    s_bn_copy(&result->z,&z3);
#endif
}

static void s_point_mul(hgost_point_t *result,const hgost_point_t *point,const hgost_bn_t *scalar,const hgost_ecc_context_t *ctx)
{
#if HGOST_CONSTANT_TIME
    HCRYPTO_CT_TEST_INC(1);
    hgost_point_t acc,doubled,added;
    s_point_infinity(&acc);
    for(size_t bit=HGOST_BN_BITS;bit>0;bit--)
    {
        s_point_double(&doubled,&acc,ctx);
        s_point_add(&added,&doubled,point,ctx);
        uint32_t condition=(uint32_t)s_bn_bit(scalar,bit-1);
        uint32_t mask=(uint32_t)hconstant_time_mask_u64(condition);
        s_point_select(&acc,mask,&added,&doubled);
    }
    *result=acc;
    hsecure_zero(&acc,sizeof(acc));
    hsecure_zero(&doubled,sizeof(doubled));
    hsecure_zero(&added,sizeof(added));
#else

    hgost_point_t acc;
    s_point_infinity(&acc);
    for(size_t bit=HGOST_BN_BITS;bit>0;bit--)
    {
        hgost_point_t doubled;
        s_point_double(&doubled,&acc,ctx);
        s_bn_copy(&acc.x,&doubled.x);
        s_bn_copy(&acc.y,&doubled.y);
        s_bn_copy(&acc.z,&doubled.z);
        if(s_bn_bit(scalar,bit-1))
        {
            hgost_point_t added;
            s_point_add(&added,&acc,point,ctx);
            s_bn_copy(&acc.x,&added.x);
            s_bn_copy(&acc.y,&added.y);
            s_bn_copy(&acc.z,&added.z);
        }
    }
    *result=acc;
#endif
}

static bool s_point_to_affine(const hgost_point_t *point,const hgost_ecc_context_t *ctx,hgost_bn_t *x_out,hgost_bn_t *y_out)
{
    if(s_point_is_infinity(point))
    {
        return false;
    }
    hgost_bn_t z_normal,zinv,zinv_m,zinv2,zinv3,x,y;
    s_bn_from_mont(&z_normal,&point->z,&ctx->p_ctx);
    s_bn_mod_inv(&zinv,&z_normal,&ctx->p_ctx);
    s_bn_to_mont(&zinv_m,&zinv,&ctx->p_ctx);
    s_bn_mont_mul(&zinv2,&zinv_m,&zinv_m,&ctx->p_ctx);
    s_bn_mont_mul(&zinv3,&zinv2,&zinv_m,&ctx->p_ctx);
    s_bn_mont_mul(&x,&point->x,&zinv2,&ctx->p_ctx);
    s_bn_mont_mul(&y,&point->y,&zinv3,&ctx->p_ctx);
    s_bn_from_mont(x_out,&x,&ctx->p_ctx);
    s_bn_from_mont(y_out,&y,&ctx->p_ctx);
    return true;
}

static bool s_point_from_bytes(hgost_point_t *point,const hgost_ecc_context_t *ctx,const uint8_t *public_key)
{
    size_t bytes=ctx->curve->bytes;
    hgost_bn_t x,y;
    s_bn_from_le(&x,public_key,bytes);
    s_bn_from_le(&y,public_key+bytes,bytes);
    if((s_bn_cmp(&x,&ctx->p_ctx.mod)>=0)||(s_bn_cmp(&y,&ctx->p_ctx.mod)>=0))
    {
        return false;
    }
    /* 校验曲线方程 y^2 = x^3 + a*x + b */
    hgost_bn_t xm,ym,lhs,rhs,t;
    s_bn_to_mont(&xm,&x,&ctx->p_ctx);
    s_bn_to_mont(&ym,&y,&ctx->p_ctx);
    s_bn_mont_mul(&lhs,&ym,&ym,&ctx->p_ctx);
    s_bn_mont_mul(&rhs,&xm,&xm,&ctx->p_ctx);
    s_bn_mont_mul(&rhs,&rhs,&xm,&ctx->p_ctx);
    s_bn_mont_mul(&t,&ctx->a_mont,&xm,&ctx->p_ctx);
    s_bn_mod_add(&rhs,&rhs,&t,&ctx->p_ctx.mod);
    s_bn_mod_add(&rhs,&rhs,&ctx->b_mont,&ctx->p_ctx.mod);
    if(s_bn_cmp(&lhs,&rhs)!=0)
    {
        return false;
    }
    s_point_infinity(point);
    s_bn_copy(&point->x,&xm);
    s_bn_copy(&point->y,&ym);
    s_bn_copy(&point->z,&ctx->p_ctx.one_mont);
    return true;
}

static bool s_private_valid(const hgost_ecc_context_t *ctx,const uint8_t *private_key,hgost_bn_t *scalar_out)
{
    hgost_bn_t scalar;
    s_bn_from_le(&scalar,private_key,ctx->curve->bytes);
    if(s_bn_is_zero(&scalar)||(s_bn_cmp(&scalar,&ctx->q_ctx.mod)>=0))
    {
        return false;
    }
    if(scalar_out!=NULL)
    {
        s_bn_copy(scalar_out,&scalar);
    }
    return true;
}

static bool s_public_point_load_valid(hgost_point_t *point,const hgost_ecc_context_t *ctx,const uint8_t *public_key)
{
    if(!s_point_from_bytes(point,ctx,public_key))
    {
        return false;
    }
    hgost_point_t check;
    s_point_mul(&check,point,&ctx->q_ctx.mod,ctx);
    if(!s_point_is_infinity(&check))
    {
        return false;
    }
    return true;
}

static const hgost_curve_t *s_curve_validate(const hgost_curve_t *curve)
{
    if(curve==NULL)
    {
        return NULL;
    }
    if((curve->bytes!=32)&&(curve->bytes!=64))
    {
        return NULL;
    }
    if((curve->p==NULL)||(curve->a==NULL)||(curve->b==NULL)||(curve->q==NULL)
            ||(curve->x==NULL)||(curve->y==NULL)||(curve->oid==NULL)||(curve->oid_length==0))
    {
        return NULL;
    }
    for(size_t i=0;i<sizeof(s_gost_curves)/sizeof(s_gost_curves[0]);i++)
    {
        const hgost_curve_t *builtin=&s_gost_curves[i];
        if((curve->id==builtin->id)
                &&(curve->tls_group==builtin->tls_group)
                &&(curve->signature_scheme==builtin->signature_scheme)
                &&(curve->bytes==builtin->bytes)
                &&(curve->cofactor==builtin->cofactor)
                &&(curve->p==builtin->p)
                &&(curve->a==builtin->a)
                &&(curve->b==builtin->b)
                &&(curve->q==builtin->q)
                &&(curve->x==builtin->x)
                &&(curve->y==builtin->y)
                &&(curve->oid==builtin->oid)
                &&(curve->oid_length==builtin->oid_length))
        {
            return builtin;
        }
    }
    return NULL;
}

bool hgost_public_key_from_private(const hgost_curve_t *curve,const uint8_t *private_key,uint8_t *public_key)
{
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if((private_key==NULL)||(public_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,bytes*2);
        }
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_bn_t scalar;
    bool ok=false;
    if(!s_private_valid(&ctx,private_key,&scalar))
    {
        goto cleanup;
    }
    {
        hgost_point_t point;
        s_point_mul(&point,&ctx.g,&scalar,&ctx);
        hgost_bn_t x,y;
        ok=s_point_to_affine(&point,&ctx,&x,&y);
        if(ok)
        {
            s_bn_to_le(&x,public_key,bytes);
            s_bn_to_le(&y,public_key+bytes,bytes);
        }
        hsecure_zero(&point,sizeof(point));
        hsecure_zero(&x,sizeof(x));
        hsecure_zero(&y,sizeof(y));
    }
cleanup:
    hsecure_zero(&scalar,sizeof(scalar));
    if(!ok)
    {
        hsecure_zero(public_key,bytes*2);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

bool hgost_public_key_check(const hgost_curve_t *curve,const uint8_t *public_key)
{
    curve=s_curve_validate(curve);
    if((curve==NULL)||(public_key==NULL))
    {
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_point_t point;
    bool ok=s_public_point_load_valid(&point,&ctx,public_key);
    hsecure_zero(&point,sizeof(point));
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

bool hgost_keygen(const hgost_curve_t *curve,uint8_t *public_key,uint8_t *private_key)
{
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if((public_key==NULL)||(private_key==NULL))
    {
        if(public_key!=NULL)
        {
            hsecure_zero(public_key,bytes*2);
        }
        if(private_key!=NULL)
        {
            hsecure_zero(private_key,bytes);
        }
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    bool result=false;
    for(size_t retry=0;retry<128;retry++)
    {
        uint8_t random_bytes[HGOST_CURVE_BYTES_MAX];
        if(hgetrandom(random_bytes,bytes,0)!=(hgetrandom_ssize_t)bytes)
        {
            hsecure_zero(random_bytes,sizeof(random_bytes));
            goto cleanup;
        }
        hgost_bn_t scalar;
        s_bn_from_le(&scalar,random_bytes,bytes);
        s_bn_mod_reduce(&scalar,&scalar,&ctx.q_ctx.mod);
        if(s_bn_is_zero(&scalar))
        {
            hsecure_zero(&scalar,sizeof(scalar));
            hsecure_zero(random_bytes,sizeof(random_bytes));
            continue;
        }
        hgost_point_t point;
        s_point_mul(&point,&ctx.g,&scalar,&ctx);
        hgost_bn_t x,y;
        bool ok=s_point_to_affine(&point,&ctx,&x,&y);
        if(ok)
        {
            s_bn_to_le(&scalar,private_key,bytes);
            s_bn_to_le(&x,public_key,bytes);
            s_bn_to_le(&y,public_key+bytes,bytes);
            result=true;
        }
        hsecure_zero(random_bytes,sizeof(random_bytes));
        hsecure_zero(&scalar,sizeof(scalar));
        hsecure_zero(&point,sizeof(point));
        hsecure_zero(&x,sizeof(x));
        hsecure_zero(&y,sizeof(y));
        break;
    }
cleanup:
    if(!result)
    {
        hsecure_zero(public_key,bytes*2);
        hsecure_zero(private_key,bytes);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return result;
}

static bool s_digest_to_scalar(const hgost_ecc_context_t *ctx,const uint8_t *digest,size_t digest_length,hgost_bn_t *scalar)
{
    if((digest==NULL)&&(digest_length>0))
    {
        return false;
    }
    hgost_bn_t value;
    s_bn_zero(&value);
    for(size_t i=0;i<digest_length;i++)
    {
        size_t limb=i/4;
        if(limb>=HGOST_BN_LIMBS)
        {
            break;
        }
        value.limb[limb]|=(uint32_t)digest[i]<<((i%4)*8);
    }
    s_bn_mod_reduce(scalar,&value,&ctx->q_ctx.mod);
    if(s_bn_is_zero(scalar))
    {
        s_bn_one(scalar);
    }
    return true;
}

bool hgost_sign_digest(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *digest,size_t digest_length,const uint8_t *random,uint8_t *signature)
{
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if((private_key==NULL)||(digest==NULL)||(signature==NULL))
    {
        if(signature!=NULL)
        {
            hsecure_zero(signature,bytes*2);
        }
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_bn_t d,alpha,k;
    bool result=false;
    if(!s_private_valid(&ctx,private_key,&d))
    {
        goto cleanup;
    }
    if(!s_digest_to_scalar(&ctx,digest,digest_length,&alpha))
    {
        goto cleanup;
    }
    bool have_random=(random!=NULL);
    if(have_random)
    {
        s_bn_from_le(&k,random,bytes);
        if(s_bn_is_zero(&k)||(s_bn_cmp(&k,&ctx.q_ctx.mod)>=0))
        {
            goto cleanup;
        }
    }
    for(size_t retry=0;retry<(have_random?1u:128u);retry++)
    {
        if(!have_random)
        {
            uint8_t random_bytes[HGOST_CURVE_BYTES_MAX];
            if(hgetrandom(random_bytes,bytes,0)!=(hgetrandom_ssize_t)bytes)
            {
                hsecure_zero(random_bytes,sizeof(random_bytes));
                goto cleanup;
            }
            s_bn_from_le(&k,random_bytes,bytes);
            s_bn_mod_reduce(&k,&k,&ctx.q_ctx.mod);
            hsecure_zero(random_bytes,sizeof(random_bytes));
            if(s_bn_is_zero(&k))
            {
                continue;
            }
        }
        hgost_point_t c_point;
        s_point_mul(&c_point,&ctx.g,&k,&ctx);
        hgost_bn_t x,y;
        if(!s_point_to_affine(&c_point,&ctx,&x,&y))
        {
            hsecure_zero(&c_point,sizeof(c_point));
            continue;
        }
        hgost_bn_t r;
        s_bn_mod_reduce(&r,&x,&ctx.q_ctx.mod);
        if(s_bn_is_zero(&r))
        {
            hsecure_zero(&c_point,sizeof(c_point));
            hsecure_zero(&x,sizeof(x));
            hsecure_zero(&y,sizeof(y));
            continue;
        }
        hgost_bn_t rd,ka,s_term;
        s_bn_mod_mul(&rd,&r,&d,&ctx.q_ctx);
        s_bn_mod_mul(&ka,&k,&alpha,&ctx.q_ctx);
        s_bn_mod_add(&s_term,&rd,&ka,&ctx.q_ctx.mod);
        bool accepted=!s_bn_is_zero(&s_term);
        if(accepted)
        {
            s_bn_to_le(&r,signature,bytes);
            s_bn_to_le(&s_term,signature+bytes,bytes);
            result=true;
        }
        hsecure_zero(&c_point,sizeof(c_point));
        hsecure_zero(&x,sizeof(x));
        hsecure_zero(&y,sizeof(y));
        hsecure_zero(&r,sizeof(r));
        hsecure_zero(&rd,sizeof(rd));
        hsecure_zero(&ka,sizeof(ka));
        hsecure_zero(&s_term,sizeof(s_term));
        if(accepted)
        {
            break;
        }
    }
cleanup:
    if(!result)
    {
        hsecure_zero(signature,bytes*2);
    }
    hsecure_zero(&d,sizeof(d));
    hsecure_zero(&alpha,sizeof(alpha));
    hsecure_zero(&k,sizeof(k));
    hsecure_zero(&ctx,sizeof(ctx));
    return result;
}

bool hgost_verify_digest(const hgost_curve_t *curve,const uint8_t *public_key,const uint8_t *digest,size_t digest_length,const uint8_t *signature)
{
    curve=s_curve_validate(curve);
    if((curve==NULL)||(public_key==NULL)||(digest==NULL)||(signature==NULL))
    {
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_point_t q_point;
    if(!s_public_point_load_valid(&q_point,&ctx,public_key))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return false;
    }
    hgost_bn_t r,s_term;
    s_bn_from_le(&r,signature,curve->bytes);
    s_bn_from_le(&s_term,signature+curve->bytes,curve->bytes);
    if(s_bn_is_zero(&r)||(s_bn_cmp(&r,&ctx.q_ctx.mod)>=0)||s_bn_is_zero(&s_term)||(s_bn_cmp(&s_term,&ctx.q_ctx.mod)>=0))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return false;
    }
    hgost_bn_t alpha;
    if(!s_digest_to_scalar(&ctx,digest,digest_length,&alpha))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return false;
    }
    hgost_bn_t e;
    s_bn_mod_inv(&e,&alpha,&ctx.q_ctx);
    hgost_bn_t z1,z2,re,z2n;
    s_bn_mod_mul(&z1,&s_term,&e,&ctx.q_ctx);
    s_bn_mod_mul(&re,&r,&e,&ctx.q_ctx);
    s_bn_neg(&z2n,&re,&ctx.q_ctx.mod);
    s_bn_copy(&z2,&z2n);
    hgost_point_t p1,p2,c_point;
    s_point_mul(&p1,&ctx.g,&z1,&ctx);
    s_point_mul(&p2,&q_point,&z2,&ctx);
    s_point_add(&c_point,&p1,&p2,&ctx);
    if(s_point_is_infinity(&c_point))
    {
        hsecure_zero(&ctx,sizeof(ctx));
        return false;
    }
    hgost_bn_t x,y,result;
    bool ok=s_point_to_affine(&c_point,&ctx,&x,&y);
    if(ok)
    {
        s_bn_mod_reduce(&result,&x,&ctx.q_ctx.mod);
        ok=(s_bn_cmp(&result,&r)==0);
    }
    hsecure_zero(&ctx,sizeof(ctx));
    return ok;
}

bool hgost_sign(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *message,size_t message_length,const uint8_t *random,uint8_t *signature)
{
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if((private_key==NULL)||((message==NULL)&&(message_length>0))||(signature==NULL))
    {
        if(signature!=NULL)
        {
            hsecure_zero(signature,bytes*2);
        }
        return false;
    }
    uint8_t digest[64];
    bool ok=false;
    if(bytes==32)
    {
        ok=(hstreebog256(message,message_length,digest)==0);
    }
    else
    {
        ok=(hstreebog512(message,message_length,digest)==0);
    }
    if(ok)
    {
        ok=hgost_sign_digest(curve,private_key,digest,bytes,random,signature);
    }
    else
    {
        hsecure_zero(signature,bytes*2);
    }
    hsecure_zero(digest,sizeof(digest));
    return ok;
}

bool hgost_verify(const hgost_curve_t *curve,const uint8_t *public_key,const uint8_t *message,size_t message_length,const uint8_t *signature)
{
    curve=s_curve_validate(curve);
    if((curve==NULL)||(public_key==NULL)||((message==NULL)&&(message_length>0))||(signature==NULL))
    {
        return false;
    }
    size_t bytes=curve->bytes;
    uint8_t digest[64];
    bool ok=false;
    if(bytes==32)
    {
        ok=(hstreebog256(message,message_length,digest)==0);
    }
    else
    {
        ok=(hstreebog512(message,message_length,digest)==0);
    }
    if(ok)
    {
        ok=hgost_verify_digest(curve,public_key,digest,bytes,signature);
    }
    hsecure_zero(digest,sizeof(digest));
    return ok;
}

static bool s_vko_compute(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,const uint8_t *ukm,size_t ukm_length,size_t digest_bits,uint8_t *output)
{
    size_t output_bytes=(digest_bits==256)?32:64;
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        if(output!=NULL)
        {
            hsecure_zero(output,output_bytes);
        }
        return false;
    }
    size_t bytes=curve->bytes;
    if((private_key==NULL)||(public_key==NULL)||((ukm==NULL)&&(ukm_length>0))||(output==NULL)||(ukm_length>HGOST_CURVE_BYTES_MAX))
    {
        if(output!=NULL)
        {
            hsecure_zero(output,output_bytes);
        }
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_bn_t d,ukm_value,ukm_reduced,scalar;
    hgost_point_t q_point,shared;
    hgost_bn_t x,y;
    bool result=false;
    if(!s_private_valid(&ctx,private_key,&d))
    {
        goto cleanup;
    }
    if(!s_public_point_load_valid(&q_point,&ctx,public_key))
    {
        goto cleanup;
    }
    s_bn_zero(&ukm_value);
    if(ukm_length>0)
    {
        s_bn_from_le(&ukm_value,ukm,ukm_length);
    }
    s_bn_mod_reduce(&ukm_reduced,&ukm_value,&ctx.q_ctx.mod);
    if(s_bn_is_zero(&ukm_reduced))
    {
        s_bn_one(&ukm_reduced);
    }
    s_bn_mod_mul(&scalar,&ukm_reduced,&d,&ctx.q_ctx);
    s_bn_mod_mul_small(&scalar,curve->cofactor,&ctx.q_ctx);
    if(s_bn_is_zero(&scalar))
    {
        goto cleanup;
    }
    s_point_mul(&shared,&q_point,&scalar,&ctx);
    if(s_point_to_affine(&shared,&ctx,&x,&y))
    {
        uint8_t point_bytes[128];
        s_bn_to_le(&x,point_bytes,bytes);
        s_bn_to_le(&y,point_bytes+bytes,bytes);
        if(digest_bits==256)
        {
            result=(hstreebog256(point_bytes,bytes*2,output)==0);
        }
        else
        {
            result=(hstreebog512(point_bytes,bytes*2,output)==0);
        }
        hsecure_zero(point_bytes,sizeof(point_bytes));
    }
cleanup:
    if(!result && (output!=NULL))
    {
        hsecure_zero(output,output_bytes);
    }
    hsecure_zero(&d,sizeof(d));
    hsecure_zero(&ukm_value,sizeof(ukm_value));
    hsecure_zero(&ukm_reduced,sizeof(ukm_reduced));
    hsecure_zero(&scalar,sizeof(scalar));
    hsecure_zero(&q_point,sizeof(q_point));
    hsecure_zero(&shared,sizeof(shared));
    hsecure_zero(&x,sizeof(x));
    hsecure_zero(&y,sizeof(y));
    hsecure_zero(&ctx,sizeof(ctx));
    return result;
}

bool hgost_vko_gost3410_2012_256(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,const uint8_t *ukm,size_t ukm_length,uint8_t output[32])
{
    return s_vko_compute(curve,private_key,public_key,ukm,ukm_length,256,output);
}

bool hgost_vko_gost3410_2012_512(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,const uint8_t *ukm,size_t ukm_length,uint8_t output[64])
{
    return s_vko_compute(curve,private_key,public_key,ukm,ukm_length,512,output);
}

bool hgost_ecdh(const hgost_curve_t *curve,const uint8_t *private_key,const uint8_t *public_key,uint8_t *shared_x)
{
    curve=s_curve_validate(curve);
    if(curve==NULL)
    {
        return false;
    }
    size_t bytes=curve->bytes;
    if((private_key==NULL)||(public_key==NULL)||(shared_x==NULL))
    {
        if(shared_x!=NULL)
        {
            hsecure_zero(shared_x,bytes);
        }
        return false;
    }
    hgost_ecc_context_t ctx;
    s_ecc_ctx_init(&ctx,curve);
    hgost_bn_t d,scalar;
    hgost_point_t q_point,shared;
    hgost_bn_t x,y;
    bool result=false;
    if(!s_private_valid(&ctx,private_key,&d))
    {
        goto cleanup;
    }
    if(!s_public_point_load_valid(&q_point,&ctx,public_key))
    {
        goto cleanup;
    }
    s_bn_copy(&scalar,&d);
    s_bn_mod_mul_small(&scalar,curve->cofactor,&ctx.q_ctx);
    s_point_mul(&shared,&q_point,&scalar,&ctx);
    if(s_point_to_affine(&shared,&ctx,&x,&y))
    {
        s_bn_to_le(&x,shared_x,bytes);
        result=true;
    }
cleanup:
    if(!result)
    {
        hsecure_zero(shared_x,bytes);
    }
    hsecure_zero(&d,sizeof(d));
    hsecure_zero(&scalar,sizeof(scalar));
    hsecure_zero(&q_point,sizeof(q_point));
    hsecure_zero(&shared,sizeof(shared));
    hsecure_zero(&x,sizeof(x));
    hsecure_zero(&y,sizeof(y));
    hsecure_zero(&ctx,sizeof(ctx));
    return result;
}
