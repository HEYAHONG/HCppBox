/***************************************************************
 * Name:      virtio_crypto_alg.c
 * Purpose:   实现virtio-crypto算法掩码校验与能力检查
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

#define VIRTIO_CRYPTO_CIPHER_MASK 0x00007ffeu
#define VIRTIO_CRYPTO_HASH_MASK 0x00001ffeu
#define VIRTIO_CRYPTO_MAC_L_MASK 0x1e00007eu
#define VIRTIO_CRYPTO_MAC_H_MASK 0x00660600u
#define VIRTIO_CRYPTO_AEAD_MASK 0x0000000eu
#define VIRTIO_CRYPTO_AKCIPHER_MASK 0x00000006u
#define VIRTIO_CRYPTO_SERVICES_MASK 0x0000001fu

bool virtio_crypto_service_offered(const hs_common_virtio_crypto_t *dev,
        uint32_t service)
{
    if(dev == NULL || service > 4u)
    {
        return false;
    }
    return (dev->services_shown & (1u << service)) != 0;
}

bool virtio_crypto_stateless_offered(const hs_common_virtio_crypto_t *dev,
        uint32_t service)
{
    if(dev == NULL || service > 4u || dev->caps.revision_1 == 0)
    {
        return false;
    }
    if(!virtio_crypto_service_offered(dev, service))
    {
        return false;
    }
    switch(service)
    {
    case VIRTIO_CRYPTO_SERVICE_CIPHER:
        return dev->caps.stateless_cipher != 0;
    case VIRTIO_CRYPTO_SERVICE_HASH:
        return dev->caps.stateless_hash != 0;
    case VIRTIO_CRYPTO_SERVICE_MAC:
        return dev->caps.stateless_mac != 0;
    case VIRTIO_CRYPTO_SERVICE_AEAD:
        return dev->caps.stateless_aead != 0;
    case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
        return dev->caps.stateless_akcipher != 0;
    default:
        return false;
    }
}

bool virtio_crypto_validate_caps(const hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return false;
    }
    const hs_common_virtio_crypto_caps_t *c = &dev->caps;
    if((c->services & ~VIRTIO_CRYPTO_SERVICES_MASK) != 0)
    {
        return false;
    }
    if((c->services & (1u << VIRTIO_CRYPTO_SERVICE_IPSEC)) != 0)
    {
        return false;
    }
    bool have_cipher = (c->services & (1u << VIRTIO_CRYPTO_SERVICE_CIPHER)) != 0;
    bool have_hash = (c->services & (1u << VIRTIO_CRYPTO_SERVICE_HASH)) != 0;
    bool have_mac = (c->services & (1u << VIRTIO_CRYPTO_SERVICE_MAC)) != 0;
    bool have_aead = (c->services & (1u << VIRTIO_CRYPTO_SERVICE_AEAD)) != 0;
    bool have_ak = (c->services & (1u << VIRTIO_CRYPTO_SERVICE_AKCIPHER)) != 0;
    if((c->cipher_algo_l & ~VIRTIO_CRYPTO_CIPHER_MASK) != 0 || c->cipher_algo_h != 0)
    {
        return false;
    }
    if((c->hash_algo & ~VIRTIO_CRYPTO_HASH_MASK) != 0)
    {
        return false;
    }
    if((c->mac_algo_l & ~VIRTIO_CRYPTO_MAC_L_MASK) != 0 ||
       (c->mac_algo_h & ~VIRTIO_CRYPTO_MAC_H_MASK) != 0)
    {
        return false;
    }
    if((c->aead_algo & ~VIRTIO_CRYPTO_AEAD_MASK) != 0)
    {
        return false;
    }
    if((c->akcipher_algo & ~VIRTIO_CRYPTO_AKCIPHER_MASK) != 0)
    {
        return false;
    }
    if(have_cipher != ((c->cipher_algo_l | c->cipher_algo_h) != 0))
    {
        return false;
    }
    if(have_hash != (c->hash_algo != 0))
    {
        return false;
    }
    if(have_mac != ((c->mac_algo_l | c->mac_algo_h) != 0))
    {
        return false;
    }
    if(have_aead != (c->aead_algo != 0))
    {
        return false;
    }
    if(have_ak != (c->akcipher_algo != 0))
    {
        return false;
    }
    if(c->max_dataqueues < 1u ||
       c->max_dataqueues > HS_COMMON_VIRTIO_CRYPTO_MAX_DATAQUEUES ||
       c->max_dataqueues + 1u > HS_COMMON_VIRTIO_QUEUE_MAX)
    {
        return false;
    }
    if(c->max_cipher_key_len > HS_COMMON_VIRTIO_CRYPTO_MAX_KEY_LEN)
    {
        return false;
    }
    if(c->max_auth_key_len > HS_COMMON_VIRTIO_CRYPTO_MAX_AUTH_KEY_LEN)
    {
        return false;
    }
    if(have_cipher && c->max_cipher_key_len == 0)
    {
        return false;
    }
    if(have_mac && c->max_auth_key_len == 0)
    {
        return false;
    }
    if(c->max_size == 0 || c->max_size > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
    {
        return false;
    }
    return true;
}

bool virtio_crypto_cipher_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo)
{
    if(dev == NULL || algo == 0 || algo >= 32u)
    {
        return false;
    }
    return (dev->cipher_algo_l_shown & (1u << algo)) != 0;
}

bool virtio_crypto_hash_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo)
{
    if(dev == NULL || algo == 0 || algo >= 32u)
    {
        return false;
    }
    return (dev->hash_algo_shown & (1u << algo)) != 0;
}

bool virtio_crypto_mac_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo)
{
    if(dev == NULL || algo == 0)
    {
        return false;
    }
    if(algo < 32u)
    {
        return (dev->mac_algo_l_shown & (1u << algo)) != 0;
    }
    if(algo < 64u)
    {
        return (dev->mac_algo_h_shown & (1u << (algo - 32u))) != 0;
    }
    return false;
}

bool virtio_crypto_aead_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo)
{
    if(dev == NULL || algo == 0 || algo >= 32u)
    {
        return false;
    }
    return (dev->aead_algo_shown & (1u << algo)) != 0;
}

bool virtio_crypto_akcipher_algo_valid(const hs_common_virtio_crypto_t *dev, uint32_t algo)
{
    if(dev == NULL || algo == 0 || algo >= 32u)
    {
        return false;
    }
    return (dev->akcipher_algo_shown & (1u << algo)) != 0;
}

uint32_t virtio_crypto_map_status(const hs_common_virtio_crypto_t *dev,
        uint32_t service, uint32_t opcode, int status)
{
    (void)dev;
    if(status == 0)
    {
        return VIRTIO_CRYPTO_OK;
    }
    if(status < 0 || status == VIRTIO_CRYPTO_MAX || status > VIRTIO_CRYPTO_MAX)
    {
        return VIRTIO_CRYPTO_ERR;
    }
    switch(status)
    {
    case VIRTIO_CRYPTO_OK:
        return VIRTIO_CRYPTO_OK;
    case VIRTIO_CRYPTO_NOTSUPP:
        return VIRTIO_CRYPTO_NOTSUPP;
    case VIRTIO_CRYPTO_INVSESS:
        return VIRTIO_CRYPTO_INVSESS;
    case VIRTIO_CRYPTO_BADMSG:
        if(service == VIRTIO_CRYPTO_SERVICE_AEAD)
        {
            return VIRTIO_CRYPTO_BADMSG;
        }
        if(service == VIRTIO_CRYPTO_SERVICE_AKCIPHER &&
           opcode == VIRTIO_CRYPTO_AKCIPHER_VERIFY)
        {
            return VIRTIO_CRYPTO_KEY_REJECTED;
        }
        return VIRTIO_CRYPTO_ERR;
    case VIRTIO_CRYPTO_KEY_REJECTED:
        if(service == VIRTIO_CRYPTO_SERVICE_AKCIPHER &&
           opcode == VIRTIO_CRYPTO_AKCIPHER_VERIFY)
        {
            return VIRTIO_CRYPTO_KEY_REJECTED;
        }
        return VIRTIO_CRYPTO_ERR;
    default:
        return VIRTIO_CRYPTO_ERR;
    }
}
