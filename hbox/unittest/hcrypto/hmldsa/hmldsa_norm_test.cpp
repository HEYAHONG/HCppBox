/*
 * hbox 单元测试
 * ML-DSA(FIPS 204)多项式范数边界检查测试。
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "hbox.h"
#include "hcrypto/hsecurezero.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "hcrypto/hmldsa/polyvec.c"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

static bool hmldsa_norm_test_poly(int32_t bound)
{
    hmldsa_poly_t poly;
    static const size_t positions[]={0,HMLDSA_N-1};

    memset(&poly,0,sizeof(poly));
    if(hmldsa_poly_chknorm(&poly,bound))
    {
        return false;
    }
    for(size_t p=0; p<sizeof(positions)/sizeof(positions[0]); p++)
    {
        size_t position=positions[p];
        const int32_t values[]={bound-1,-(bound-1),bound,-bound,bound+1,-(bound+1)};
        const bool expected[]={false,false,true,true,true,true};
        for(size_t i=0; i<sizeof(values)/sizeof(values[0]); i++)
        {
            memset(&poly,0,sizeof(poly));
            poly.coeffs[position]=values[i];
            if(hmldsa_poly_chknorm(&poly,bound)!=expected[i])
            {
                return false;
            }
        }
    }
    return true;
}

static bool hmldsa_norm_test_vectors(int k,int l,int32_t bound)
{
    hmldsa_polyveck_t vector_k;
    hmldsa_polyvecl_t vector_l;

    memset(&vector_k,0,sizeof(vector_k));
    memset(&vector_l,0,sizeof(vector_l));
    if(hmldsa_polyveck_chknorm(&vector_k,k,bound) || hmldsa_polyvecl_chknorm(&vector_l,l,bound))
    {
        return false;
    }

    vector_k.vec[k-1].coeffs[HMLDSA_N-1]=bound-1;
    if(hmldsa_polyveck_chknorm(&vector_k,k,bound))
    {
        return false;
    }
    vector_k.vec[k-1].coeffs[HMLDSA_N-1]=-(bound-1);
    if(hmldsa_polyveck_chknorm(&vector_k,k,bound))
    {
        return false;
    }
    vector_k.vec[k-1].coeffs[HMLDSA_N-1]=bound;
    if(!hmldsa_polyveck_chknorm(&vector_k,k,bound))
    {
        return false;
    }
    vector_k.vec[k-1].coeffs[HMLDSA_N-1]=-bound;
    if(!hmldsa_polyveck_chknorm(&vector_k,k,bound))
    {
        return false;
    }

    vector_l.vec[l-1].coeffs[0]=bound-1;
    if(hmldsa_polyvecl_chknorm(&vector_l,l,bound))
    {
        return false;
    }
    vector_l.vec[l-1].coeffs[0]=-(bound-1);
    if(hmldsa_polyvecl_chknorm(&vector_l,l,bound))
    {
        return false;
    }
    vector_l.vec[l-1].coeffs[0]=bound;
    if(!hmldsa_polyvecl_chknorm(&vector_l,l,bound))
    {
        return false;
    }
    vector_l.vec[l-1].coeffs[0]=-bound;
    if(!hmldsa_polyvecl_chknorm(&vector_l,l,bound))
    {
        return false;
    }
    return true;
}

static bool hmldsa_norm_test_params(const char *name,const hmldsa_params_t *params)
{
    const int32_t bounds[]={params->gamma1-params->beta,params->gamma2-params->beta,params->gamma2};
    bool ok=true;

    for(size_t i=0; i<sizeof(bounds)/sizeof(bounds[0]); i++)
    {
        ok=ok&&hmldsa_norm_test_poly(bounds[i]);
        ok=ok&&hmldsa_norm_test_vectors(params->k,params->l,bounds[i]);
    }

    hmldsa_poly_t poly;
    memset(&poly,0,sizeof(poly));
    ok=ok&&hmldsa_poly_chknorm(&poly,0);

    printf("ML-DSA norm test: %s %s\n",name,ok?"ok":"failed");
    return ok;
}

int main(void)
{
    bool ok=true;
    ok=hmldsa_norm_test_params("ML-DSA-44",&hmldsa_params_44)&&ok;
    ok=hmldsa_norm_test_params("ML-DSA-65",&hmldsa_params_65)&&ok;
    ok=hmldsa_norm_test_params("ML-DSA-87",&hmldsa_params_87)&&ok;
    if(ok)
    {
        printf("ML-DSA norm tests passed.\n");
        return 0;
    }
    printf("ML-DSA norm tests failed.\n");
    return 1;
}
