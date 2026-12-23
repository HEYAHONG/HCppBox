/*
 * ML-DSA多项式向量与矩阵运算。
 */
#ifndef HMLDSA_POLYVEC_C
#define HMLDSA_POLYVEC_C
#include "params.h"
#include "poly.c"

static void hmldsa_polyvecl_ntt(hmldsa_polyvecl_t *vector,int l)
{
    for(int i=0; i<l; i++)
    {
        hmldsa_ntt(&vector->vec[i]);
    }
}

static void hmldsa_polyveck_ntt(hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_ntt(&vector->vec[i]);
    }
}

static void hmldsa_polyveck_invntt(hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_invntt_tomont(&vector->vec[i]);
    }
}

static void hmldsa_polyveck_reduce(hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_reduce(&vector->vec[i]);
    }
}

static void hmldsa_polyveck_caddq(hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_caddq(&vector->vec[i]);
    }
}

static void hmldsa_polyveck_add(hmldsa_polyveck_t *result,const hmldsa_polyveck_t *left,const hmldsa_polyveck_t *right,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_add(&result->vec[i],&left->vec[i],&right->vec[i]);
    }
}

static void hmldsa_polyveck_sub(hmldsa_polyveck_t *result,const hmldsa_polyveck_t *left,const hmldsa_polyveck_t *right,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_sub(&result->vec[i],&left->vec[i],&right->vec[i]);
    }
}

static bool hmldsa_polys_chknorm(const hmldsa_poly_t *vec,int count,int32_t bound)
{
    for(int i=0; i<count; i++)
    {
        if(hmldsa_poly_chknorm(&vec[i],bound))
        {
            return true;
        }
    }
    return false;
}

static bool hmldsa_polyveck_chknorm(const hmldsa_polyveck_t *vector,int k,int32_t bound)
{
    return hmldsa_polys_chknorm(vector->vec,k,bound);
}

static bool hmldsa_polyvecl_chknorm(const hmldsa_polyvecl_t *vector,int l,int32_t bound)
{
    return hmldsa_polys_chknorm(vector->vec,l,bound);
}

static void hmldsa_polyveck_power2round(hmldsa_polyveck_t *high,hmldsa_polyveck_t *low,const hmldsa_polyveck_t *value,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_power2round(&high->vec[i],&low->vec[i],&value->vec[i]);
    }
}

static void hmldsa_polyveck_decompose(hmldsa_polyveck_t *high,hmldsa_polyveck_t *low,const hmldsa_polyveck_t *value,int k,int32_t gamma2)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_decompose(&high->vec[i],&low->vec[i],&value->vec[i],gamma2);
    }
}

static unsigned int hmldsa_polyveck_make_hint(hmldsa_polyveck_t *hint,const hmldsa_polyveck_t *low,const hmldsa_polyveck_t *high,int k,int32_t gamma2)
{
    unsigned int ones=0;
    for(int i=0; i<k; i++)
    {
        ones+=hmldsa_poly_make_hint(&hint->vec[i],&low->vec[i],&high->vec[i],gamma2);
    }
    return ones;
}

static void hmldsa_polyveck_use_hint(hmldsa_polyveck_t *result,const hmldsa_polyveck_t *value,const hmldsa_polyveck_t *hint,int k,int32_t gamma2)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_use_hint(&result->vec[i],&value->vec[i],&hint->vec[i],gamma2);
    }
}

static void hmldsa_polyveck_shiftl(hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        for(size_t j=0; j<HMLDSA_N; j++)
        {
            vector->vec[i].coeffs[j]<<=HMLDSA_D;
        }
    }
}

static void hmldsa_polyveck_pointwise_poly_montgomery(hmldsa_polyveck_t *result,const hmldsa_poly_t *poly,const hmldsa_polyveck_t *vector,int k)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_poly_pointwise_montgomery(&result->vec[i],poly,&vector->vec[i]);
    }
}

static void hmldsa_polyveck_pack_w1(uint8_t *output,const hmldsa_polyveck_t *vector,int k,size_t polyw1_bytes,int32_t gamma2)
{
    for(int i=0; i<k; i++)
    {
        hmldsa_polyw1_pack(output+(size_t)i*polyw1_bytes,&vector->vec[i],gamma2);
    }
}

static void hmldsa_matrix_expand(hmldsa_poly_t *matrix,const uint8_t rho[32],const hmldsa_params_t *params)
{
    for(int i=0; i<params->k; i++)
    {
        for(int j=0; j<params->l; j++)
        {
            hmldsa_poly_uniform(&matrix[(size_t)i*(size_t)params->l+(size_t)j],rho,(uint16_t)((i << 8)+j));
        }
    }
}

static void hmldsa_matrix_pointwise_montgomery(hmldsa_polyveck_t *result,const hmldsa_poly_t *matrix,const hmldsa_polyvecl_t *vector,const hmldsa_params_t *params)
{
    for(int i=0; i<params->k; i++)
    {
        for(size_t coefficient=0; coefficient<HMLDSA_N; coefficient++)
        {
            int64_t accumulator=0;
            for(int j=0; j<params->l; j++)
            {
                accumulator+=(int64_t)matrix[(size_t)i*(size_t)params->l+(size_t)j].coeffs[coefficient]
                             *vector->vec[j].coeffs[coefficient];
            }
            result->vec[i].coeffs[coefficient]=hmldsa_montgomery_reduce(accumulator);
        }
    }
}

#endif /* HMLDSA_POLYVEC_C */
