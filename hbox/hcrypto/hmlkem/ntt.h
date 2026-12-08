#ifndef hmlkem768_NTT_H
#define hmlkem768_NTT_H
#include "params.h"
#include <stdint.h>

extern const int16_t hmlkem768_zetas[128];

void hmlkem768_ntt(int16_t r[256]);

void hmlkem768_invntt(int16_t r[256]);

void hmlkem768_basemul(int16_t r[2], const int16_t a[2], const int16_t b[2], int16_t zeta);

#endif
