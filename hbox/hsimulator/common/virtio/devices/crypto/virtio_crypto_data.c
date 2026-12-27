/***************************************************************
 * Name:      virtio_crypto_data.c
 * Purpose:   实现virtio-crypto数据队列请求处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

#define VIRTIO_CRYPTO_DATA_LOOP_LIMIT 4u

static uint32_t hs_common_d_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static uint64_t hs_common_d_rd64(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u64(buf + off, false);
}

static bool hs_common_d_add_ok(uint64_t a, uint64_t b, uint64_t *out)
{
    if(a > UINT64_MAX - b)
    {
        return false;
    }
    *out = a + b;
    return true;
}

static hs_common_virtio_error_t hs_common_d_complete_locked(hs_common_virtio_crypto_t *dev,
        hs_common_virtio_crypto_slot_t *slot, uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, slot->qidx);
    if(q == NULL)
    {
        virtio_crypto_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = slot->chain.id;
    c.ndescs = slot->chain.ndescs;
    c.seq = slot->chain.seq;
    c.len = used_len;
    c.has_write = has_write ? 1u : 0u;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    virtio_crypto_slot_release_locked(slot);
    return err;
}

static hs_common_virtio_error_t hs_common_d_write_inhdr_locked(hs_common_virtio_crypto_t *dev,
        hs_common_virtio_crypto_slot_t *slot, uint64_t offset, uint8_t status,
        uint32_t used_len)
{
    if(offset >= slot->chain.writable_len)
    {
        return hs_common_d_complete_locked(dev, slot, 0, false);
    }
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, offset, &status,
            1, NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_crypto_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    return hs_common_d_complete_locked(dev, slot, used_len, true);
}

static hs_common_virtio_error_t hs_common_d_fail_locked(hs_common_virtio_crypto_t *dev,
        hs_common_virtio_crypto_slot_t *slot, uint32_t status)
{
    return hs_common_d_write_inhdr_locked(dev, slot, slot->out_capacity, (uint8_t)status, 1);
}

static bool hs_common_d_write_payload_locked(hs_common_virtio_crypto_t *dev,
        hs_common_virtio_crypto_slot_t *slot, uint64_t offset,
        const uint8_t *buf, uint32_t len)
{
    if(len == 0)
    {
        return true;
    }
    return hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, offset, buf,
            len, NULL) == HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_d_iv_alloc_len(uint32_t algo, uint32_t iv_len, uint32_t *status)
{
    if(algo == VIRTIO_CRYPTO_AEAD_GCM)
    {
        if(iv_len != 12u && iv_len != 16u)
        {
            *status = VIRTIO_CRYPTO_NOTSUPP;
            return 0;
        }
        return 16u;
    }
    if(algo == VIRTIO_CRYPTO_AEAD_CCM)
    {
        if(iv_len < 7u || iv_len > 13u)
        {
            *status = VIRTIO_CRYPTO_NOTSUPP;
            return 0;
        }
        return 16u;
    }
    if(algo == VIRTIO_CRYPTO_AEAD_CHACHA20_POLY1305)
    {
        if(iv_len == 0 || iv_len > 16u)
        {
            *status = VIRTIO_CRYPTO_NOTSUPP;
            return 0;
        }
        return iv_len;
    }
    *status = VIRTIO_CRYPTO_NOTSUPP;
    return 0;
}

static hs_common_virtio_error_t hs_common_d_process_one_locked(hs_common_virtio_crypto_t *dev,
        hs_common_virtio_crypto_slot_t *slot)
{
    hs_common_virtio_chain_t *chain = &slot->chain;
    if(chain->readable_len < 24u)
    {
        return hs_common_d_complete_locked(dev, slot, 0, false);
    }
    uint8_t hdr[24];
    if(hs_common_virtio_chain_read(chain, &dev->base.mem, 0, hdr, sizeof(hdr),
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_crypto_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
    uint32_t opcode = hs_common_d_rd32(hdr, 0);
    uint32_t header_algo = hs_common_d_rd32(hdr, 4);
    uint64_t session_id = hs_common_d_rd64(hdr, 8);
    uint32_t flag = hs_common_d_rd32(hdr, 16);
    slot->opcode = opcode;
    slot->req_algo = header_algo;
    slot->req_flag = flag;
    slot->session_id = session_id;
    uint32_t service = opcode >> 8;
    uint32_t op = opcode & 0xffu;
    switch(service)
    {
    case VIRTIO_CRYPTO_SERVICE_CIPHER:
        if(op > 1u)
        {
            goto unknown_opcode;
        }
        break;
    case VIRTIO_CRYPTO_SERVICE_HASH:
    case VIRTIO_CRYPTO_SERVICE_MAC:
    case VIRTIO_CRYPTO_SERVICE_AEAD:
        if(service == VIRTIO_CRYPTO_SERVICE_HASH && op != 0)
        {
            goto unknown_opcode;
        }
        if(service == VIRTIO_CRYPTO_SERVICE_MAC && op != 0)
        {
            goto unknown_opcode;
        }
        if(service == VIRTIO_CRYPTO_SERVICE_AEAD && op > 1u)
        {
            goto unknown_opcode;
        }
        break;
    case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
        if(op > 3u)
        {
            goto unknown_opcode;
        }
        break;
    case VIRTIO_CRYPTO_SERVICE_IPSEC:
        if(op > 1u)
        {
            goto unknown_opcode;
        }
        break;
    default:
        goto unknown_opcode;
    }
    {
        bool rev1 = virtio_crypto_neg_locked(dev,
                HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1);
        if(service == VIRTIO_CRYPTO_SERVICE_IPSEC)
        {
            uint32_t flf_len = rev1 ? 8u : 48u;
            if(chain->readable_len < 24u + (uint64_t)flf_len)
            {
                return hs_common_d_complete_locked(dev, slot, 0, false);
            }
            uint8_t flf[48];
            memset(flf, 0, sizeof(flf));
            if(hs_common_virtio_chain_read(chain, &dev->base.mem, 24,
                    flf, flf_len, NULL) != HS_COMMON_VIRTIO_OK)
            {
                virtio_crypto_slot_release_locked(slot);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
            uint32_t dst_len = (flf_len >= 8u) ? hs_common_d_rd32(flf, 4) : 0;
            slot->out_capacity = dst_len;
            if(chain->writable_len < slot->out_capacity + 1u)
            {
                return hs_common_d_complete_locked(dev, slot, 0, false);
            }
            return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
        }
        bool stat_mode = false;
        uint32_t override_status = VIRTIO_CRYPTO_OK;
        if(service > VIRTIO_CRYPTO_SERVICE_AKCIPHER)
        {
            goto unknown_opcode;
        }
        if(!virtio_crypto_service_offered(dev, service))
        {
            override_status = VIRTIO_CRYPTO_NOTSUPP;
        }
        if(rev1 && service <= 4u &&
           virtio_crypto_neg_locked(dev, service + 1u))
        {
            if(flag == VIRTIO_CRYPTO_FLAG_SESSION_MODE)
            {
                stat_mode = false;
            }
            else if(flag == 0u)
            {
                stat_mode = true;
            }
            else
            {
                override_status = VIRTIO_CRYPTO_NOTSUPP;
                stat_mode = false;
            }
        }
        else if(rev1)
        {
            if(flag != VIRTIO_CRYPTO_FLAG_SESSION_MODE)
            {
                override_status = VIRTIO_CRYPTO_NOTSUPP;
            }
        }
        uint32_t flf_len = 48u;
        if(rev1)
        {
            switch(service)
            {
            case VIRTIO_CRYPTO_SERVICE_CIPHER:
                flf_len = stat_mode ? 76u : 48u;
                break;
            case VIRTIO_CRYPTO_SERVICE_HASH:
                flf_len = stat_mode ? 16u : 8u;
                break;
            case VIRTIO_CRYPTO_SERVICE_MAC:
                flf_len = stat_mode ? 16u : 8u;
                break;
            case VIRTIO_CRYPTO_SERVICE_AEAD:
                flf_len = stat_mode ? 32u : 24u;
                break;
            case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
                flf_len = stat_mode ? 28u : 8u;
                break;
            default:
                flf_len = 8u;
                break;
            }
        }
        if(chain->readable_len < 24u + (uint64_t)flf_len)
        {
            return hs_common_d_complete_locked(dev, slot, 0, false);
        }
        uint8_t flf[80];
        memset(flf, 0, sizeof(flf));
        if(hs_common_virtio_chain_read(chain, &dev->base.mem, 24, flf, flf_len,
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        memcpy(slot->flf, flf, flf_len);
        /* parsed request fields */
        uint32_t algo = 0, key_len = 0, auth_len = 0;
        uint32_t src_len = 0, dst_len = 0, result_len = 0;
        uint32_t iv_len = 0, aad_len = 0, tag_len = 0;
        uint32_t sym_op_type = 0, chain_order = 0, hash_mode = 0, hash_algo = 0;
        uint32_t cipher_start = 0, len_cipher = 0, hash_start = 0, len_hash = 0;
        uint32_t key_type = 0, rsa_padding = 0, rsa_hash = 0, curve = 0;
        uint32_t req_op = 0;
        uint32_t outcap = 0;
        uint32_t total_out = 0;
        uint32_t status = override_status;
        bool is_verify = (service == VIRTIO_CRYPTO_SERVICE_AKCIPHER &&
                          opcode == VIRTIO_CRYPTO_AKCIPHER_VERIFY);
        slot->stateless = stat_mode ? 1u : 0u;
        slot->is_verify = is_verify ? 1u : 0u;
        slot->service = service;
        slot->subop = op;
        switch(service)
        {
        case VIRTIO_CRYPTO_SERVICE_HASH:
            if(stat_mode)
            {
                algo = hs_common_d_rd32(flf, 0);
                src_len = hs_common_d_rd32(flf, 4);
                result_len = hs_common_d_rd32(flf, 8);
            }
            else
            {
                src_len = hs_common_d_rd32(flf, 0);
                result_len = hs_common_d_rd32(flf, 4);
            }
            outcap = result_len;
            total_out = result_len;
            break;
        case VIRTIO_CRYPTO_SERVICE_MAC:
            if(stat_mode)
            {
                algo = hs_common_d_rd32(flf, 0);
                auth_len = hs_common_d_rd32(flf, 4);
                src_len = hs_common_d_rd32(flf, 8);
                result_len = hs_common_d_rd32(flf, 12);
            }
            else
            {
                src_len = hs_common_d_rd32(flf, 0);
                result_len = hs_common_d_rd32(flf, 4);
            }
            outcap = result_len;
            total_out = result_len;
            break;
        case VIRTIO_CRYPTO_SERVICE_CIPHER:
            if(stat_mode && rev1)
            {
                sym_op_type = hs_common_d_rd32(flf, 72);
                if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_CIPHER)
                {
                    algo = hs_common_d_rd32(flf, 0);
                    key_len = hs_common_d_rd32(flf, 4);
                    req_op = hs_common_d_rd32(flf, 8);
                    iv_len = hs_common_d_rd32(flf, 12);
                    src_len = hs_common_d_rd32(flf, 16);
                    dst_len = hs_common_d_rd32(flf, 20);
                    outcap = dst_len;
                    total_out = dst_len;
                }
                else if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING)
                {
                    chain_order = hs_common_d_rd32(flf, 0);
                    aad_len = hs_common_d_rd32(flf, 4);
                    algo = hs_common_d_rd32(flf, 8);
                    key_len = hs_common_d_rd32(flf, 12);
                    req_op = hs_common_d_rd32(flf, 16);
                    hash_algo = hs_common_d_rd32(flf, 20);
                    auth_len = hs_common_d_rd32(flf, 24);
                    hash_mode = hs_common_d_rd32(flf, 28);
                    iv_len = hs_common_d_rd32(flf, 32);
                    src_len = hs_common_d_rd32(flf, 36);
                    dst_len = hs_common_d_rd32(flf, 40);
                    cipher_start = hs_common_d_rd32(flf, 44);
                    len_cipher = hs_common_d_rd32(flf, 48);
                    hash_start = hs_common_d_rd32(flf, 52);
                    len_hash = hs_common_d_rd32(flf, 56);
                    uint32_t outer_aad = hs_common_d_rd32(flf, 60);
                    result_len = hs_common_d_rd32(flf, 64);
                    if(outer_aad != aad_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    uint64_t sum = 0;
                    if((uint64_t)cipher_start + len_cipher > src_len ||
                       (uint64_t)hash_start + len_hash > src_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    if(!hs_common_d_add_ok(dst_len, result_len, &sum))
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    outcap = (sum <= 0xffffffffu) ? (uint32_t)sum : 0xffffffffu;
                    total_out = outcap;
                }
                else
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                    dst_len = hs_common_d_rd32(flf, 20);
                    outcap = dst_len;
                    total_out = dst_len;
                }
            }
            else
            {
                sym_op_type = hs_common_d_rd32(flf, 40);
                if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_CIPHER)
                {
                    iv_len = hs_common_d_rd32(flf, 0);
                    src_len = hs_common_d_rd32(flf, 4);
                    dst_len = hs_common_d_rd32(flf, 8);
                    outcap = dst_len;
                    total_out = dst_len;
                }
                else if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING)
                {
                    iv_len = hs_common_d_rd32(flf, 0);
                    src_len = hs_common_d_rd32(flf, 4);
                    dst_len = hs_common_d_rd32(flf, 8);
                    cipher_start = hs_common_d_rd32(flf, 12);
                    len_cipher = hs_common_d_rd32(flf, 16);
                    hash_start = hs_common_d_rd32(flf, 20);
                    len_hash = hs_common_d_rd32(flf, 24);
                    aad_len = hs_common_d_rd32(flf, 28);
                    result_len = hs_common_d_rd32(flf, 32);
                    if((uint64_t)cipher_start + len_cipher > src_len ||
                       (uint64_t)hash_start + len_hash > src_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    uint64_t sum = 0;
                    if(!hs_common_d_add_ok(dst_len, result_len, &sum))
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    outcap = (sum <= 0xffffffffu) ? (uint32_t)sum : 0xffffffffu;
                    total_out = outcap;
                }
                else
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                    dst_len = hs_common_d_rd32(flf, 8);
                    outcap = dst_len;
                    total_out = dst_len;
                }
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_AEAD:
            if(stat_mode)
            {
                algo = hs_common_d_rd32(flf, 0);
                key_len = hs_common_d_rd32(flf, 4);
                req_op = hs_common_d_rd32(flf, 8);
                iv_len = hs_common_d_rd32(flf, 12);
                tag_len = hs_common_d_rd32(flf, 16);
                aad_len = hs_common_d_rd32(flf, 20);
                src_len = hs_common_d_rd32(flf, 24);
                dst_len = hs_common_d_rd32(flf, 28);
            }
            else
            {
                iv_len = hs_common_d_rd32(flf, 0);
                aad_len = hs_common_d_rd32(flf, 4);
                src_len = hs_common_d_rd32(flf, 8);
                dst_len = hs_common_d_rd32(flf, 12);
                tag_len = hs_common_d_rd32(flf, 16);
            }
            outcap = dst_len;
            total_out = dst_len;
            break;
        case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
            if(stat_mode)
            {
                algo = hs_common_d_rd32(flf, 0);
                key_type = hs_common_d_rd32(flf, 4);
                key_len = hs_common_d_rd32(flf, 8);
                if(algo == VIRTIO_CRYPTO_AKCIPHER_RSA)
                {
                    rsa_padding = hs_common_d_rd32(flf, 12);
                    rsa_hash = hs_common_d_rd32(flf, 16);
                }
                else
                {
                    curve = hs_common_d_rd32(flf, 12);
                }
                src_len = hs_common_d_rd32(flf, 20);
                dst_len = hs_common_d_rd32(flf, 24);
            }
            else
            {
                src_len = hs_common_d_rd32(flf, 0);
                dst_len = hs_common_d_rd32(flf, 4);
            }
            outcap = dst_len;
            total_out = dst_len;
            break;
        default:
            break;
        }
        slot->out_capacity = outcap;
        slot->src_len = src_len;
        slot->dst_len = dst_len;
        slot->hash_result_len = result_len;
        slot->iv_len = iv_len;
        slot->aad_len = aad_len;
        slot->key_len = key_len;
        slot->auth_key_len = auth_len;
        slot->total_out = total_out;
        if(chain->writable_len < slot->out_capacity + 1u)
        {
            return hs_common_d_complete_locked(dev, slot, 0, false);
        }
        if(status != VIRTIO_CRYPTO_OK)
        {
            return hs_common_d_fail_locked(dev, slot, status);
        }
        /* session / stateless validation */
        hs_common_virtio_crypto_session_t *sess = NULL;
        if(!stat_mode)
        {
            sess = virtio_crypto_session_find_active_locked(dev, session_id);
            if(sess == NULL || sess->service != service)
            {
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_INVSESS);
            }
            algo = sess->algo;
        }
        uint32_t required_in = 0;
        uint32_t key_off = 0, auth_off = 0, iv_off = 0, aad_off = 0, src_off = 0;
        uint32_t iv_alloc = iv_len;
        switch(service)
        {
        case VIRTIO_CRYPTO_SERVICE_HASH:
            if(!stat_mode)
            {
                if(result_len != sess->params.hash_result_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                algo = sess->params.algo;
            }
            else if(!virtio_crypto_hash_algo_valid(dev, algo))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            if((uint64_t)src_len > dev->max_size ||
               (uint64_t)result_len > dev->max_size ||
               src_len > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE ||
               result_len > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            required_in = src_len;
            src_off = 0;
            break;
        case VIRTIO_CRYPTO_SERVICE_MAC:
            if(!stat_mode)
            {
                if(result_len != sess->params.hash_result_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                algo = sess->params.algo;
            }
            else
            {
                if(!virtio_crypto_mac_algo_valid(dev, algo))
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                }
                if(auth_len > dev->caps.max_auth_key_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                auth_off = 0;
                src_off = auth_len;
            }
            if((uint64_t)src_len > dev->max_size ||
               (uint64_t)result_len > dev->max_size ||
               src_len > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE ||
               result_len > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            if(stat_mode)
            {
                required_in = auth_len + src_len;
            }
            else
            {
                required_in = src_len;
                src_off = 0;
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_CIPHER:
            if(!stat_mode)
            {
                if(sym_op_type != sess->params.sym_op_type)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                algo = sess->params.algo;
                if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING)
                {
                    if(aad_len != sess->params.aad_len ||
                       result_len != sess->params.hash_result_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    chain_order = sess->params.alg_chain_order;
                    hash_mode = sess->params.hash_mode;
                    hash_algo = sess->params.hash_algo;
                }
                req_op = (op == 0u) ? VIRTIO_CRYPTO_OP_ENCRYPT :
                        VIRTIO_CRYPTO_OP_DECRYPT;
                iv_off = 0;
                src_off = iv_len;
                aad_off = iv_len + src_len;
                required_in = (sym_op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING) ?
                        iv_len + src_len + aad_len : iv_len + src_len;
            }
            else
            {
                if(sym_op_type == VIRTIO_CRYPTO_SYM_OP_CIPHER)
                {
                    if(!virtio_crypto_cipher_algo_valid(dev, algo) ||
                       (req_op != VIRTIO_CRYPTO_OP_ENCRYPT &&
                        req_op != VIRTIO_CRYPTO_OP_DECRYPT))
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                    if(key_len > dev->caps.max_cipher_key_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    key_off = 0;
                    iv_off = key_len;
                    src_off = key_len + iv_len;
                    required_in = key_len + iv_len + src_len;
                }
                else
                {
                    if((chain_order != VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_HASH_THEN_CIPHER &&
                        chain_order != VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_CIPHER_THEN_HASH) ||
                       (hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_PLAIN &&
                        hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH &&
                        hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_NESTED) ||
                       (req_op != VIRTIO_CRYPTO_OP_ENCRYPT &&
                        req_op != VIRTIO_CRYPTO_OP_DECRYPT))
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                    if(!virtio_crypto_cipher_algo_valid(dev, algo))
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                    bool hash_ok = (hash_mode == VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH) ?
                            virtio_crypto_mac_algo_valid(dev, hash_algo) :
                            virtio_crypto_hash_algo_valid(dev, hash_algo);
                    if(!hash_ok)
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                    if(key_len > dev->caps.max_cipher_key_len ||
                       auth_len > dev->caps.max_auth_key_len)
                    {
                        status = VIRTIO_CRYPTO_ERR;
                    }
                    key_off = 0;
                    auth_off = key_len;
                    iv_off = key_len + auth_len;
                    aad_off = iv_off + iv_len;
                    src_off = aad_off + aad_len;
                    required_in = key_len + auth_len + iv_len + aad_len + src_len;
                }
                req_op = req_op;
            }
            if((uint64_t)src_len > dev->max_size ||
               (uint64_t)dst_len > dev->max_size ||
               (uint64_t)result_len > dev->max_size ||
               (uint64_t)iv_len > dev->max_size ||
               (uint64_t)aad_len > dev->max_size)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            if((uint64_t)required_in > dev->max_size ||
               required_in > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE ||
               total_out > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE ||
               (uint64_t)total_out > dev->max_size)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_AEAD:
            if(!stat_mode)
            {
                if(tag_len != sess->params.tag_len ||
                   aad_len != sess->params.aad_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                algo = sess->params.algo;
            }
            else
            {
                if(!virtio_crypto_aead_algo_valid(dev, algo) ||
                   (req_op != VIRTIO_CRYPTO_OP_ENCRYPT &&
                    req_op != VIRTIO_CRYPTO_OP_DECRYPT))
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                }
                if(key_len > dev->caps.max_cipher_key_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
            }
            if(stat_mode)
            {
                req_op = req_op;
            }
            else
            {
                req_op = (op == 0u) ? VIRTIO_CRYPTO_OP_ENCRYPT :
                        VIRTIO_CRYPTO_OP_DECRYPT;
            }
            if(status == VIRTIO_CRYPTO_OK || status == VIRTIO_CRYPTO_ERR)
            {
                uint32_t ivs = VIRTIO_CRYPTO_OK;
                iv_alloc = hs_common_d_iv_alloc_len(algo, iv_len, &ivs);
                if(ivs != VIRTIO_CRYPTO_OK)
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                }
            }
            if((uint64_t)src_len > dev->max_size ||
               (uint64_t)dst_len > dev->max_size ||
               (uint64_t)tag_len > dev->max_size ||
               (uint64_t)aad_len > dev->max_size ||
               (uint64_t)iv_len > dev->max_size)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            if(req_op == VIRTIO_CRYPTO_OP_ENCRYPT)
            {
                if((uint64_t)src_len + tag_len > dst_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
            }
            else
            {
                if(src_len < tag_len)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
            }
            if(stat_mode)
            {
                key_off = 0;
                iv_off = key_len;
                src_off = key_len + iv_alloc;
                aad_off = key_len + iv_alloc + src_len;
                required_in = key_len + iv_alloc + src_len + aad_len;
            }
            else
            {
                iv_off = 0;
                src_off = iv_alloc;
                aad_off = iv_alloc + src_len;
                required_in = iv_alloc + src_len + aad_len;
            }
            if((uint64_t)required_in > dev->max_size ||
               required_in > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
            if(!stat_mode)
            {
                algo = sess->algo;
                key_type = sess->params.key_type;
                rsa_padding = sess->params.rsa_padding_algo;
                rsa_hash = sess->params.rsa_hash_algo;
                curve = sess->params.ec_curve_id;
            }
            else
            {
                if(!virtio_crypto_akcipher_algo_valid(dev, algo) ||
                   (key_type != VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PUBLIC &&
                    key_type != VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PRIVATE))
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                }
                if(algo == VIRTIO_CRYPTO_AKCIPHER_RSA)
                {
                    if(rsa_padding != VIRTIO_CRYPTO_RSA_RAW_PADDING &&
                       rsa_padding != VIRTIO_CRYPTO_RSA_PKCS1_PADDING)
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                    else if(rsa_padding == VIRTIO_CRYPTO_RSA_PKCS1_PADDING &&
                            (rsa_hash < VIRTIO_CRYPTO_RSA_MD2 ||
                             rsa_hash > VIRTIO_CRYPTO_RSA_SHA224))
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                }
                else if(algo == VIRTIO_CRYPTO_AKCIPHER_ECDSA)
                {
                    if(curve < VIRTIO_CRYPTO_CURVE_NIST_P192 ||
                       curve > VIRTIO_CRYPTO_CURVE_NIST_P521)
                    {
                        status = VIRTIO_CRYPTO_NOTSUPP;
                    }
                }
                if((uint64_t)key_len > dev->max_size ||
                   key_len > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
            }
            if(algo == VIRTIO_CRYPTO_AKCIPHER_RSA &&
               rsa_padding == VIRTIO_CRYPTO_RSA_RAW_PADDING &&
               (op == 2u || op == 3u))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            if((uint64_t)src_len > dev->max_size ||
               (uint64_t)dst_len > dev->max_size)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            if(is_verify)
            {
                uint64_t total_src = 0;
                if(!hs_common_d_add_ok(src_len, dst_len, &total_src))
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                else if(total_src > dev->max_size ||
                        total_src > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
                required_in = (uint32_t)((total_src <= 0xffffffffu) ? total_src : 0);
                if(stat_mode)
                {
                    key_off = 0;
                    src_off = key_len;
                    required_in = key_len + (uint32_t)total_src;
                }
                else
                {
                    src_off = 0;
                }
            }
            else
            {
                required_in = src_len;
                if(stat_mode)
                {
                    key_off = 0;
                    src_off = key_len;
                    required_in = key_len + src_len;
                }
                else
                {
                    src_off = 0;
                }
            }
            if((uint64_t)required_in > dev->max_size ||
               required_in > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            break;
        default:
            status = VIRTIO_CRYPTO_NOTSUPP;
            break;
        }
        if(status != VIRTIO_CRYPTO_OK)
        {
            return hs_common_d_fail_locked(dev, slot, status);
        }
        if((uint64_t)required_in > dev->max_size ||
           required_in > HS_COMMON_VIRTIO_CRYPTO_MAX_SIZE)
        {
            return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_ERR);
        }
        uint64_t prefix = 24u + (uint64_t)flf_len;
        if(prefix + required_in > chain->readable_len)
        {
            return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_ERR);
        }
        if(required_in > 0)
        {
            if(hs_common_virtio_chain_read(chain, &dev->base.mem, prefix,
                    dev->data_in, required_in, NULL) != HS_COMMON_VIRTIO_OK)
            {
                virtio_crypto_slot_release_locked(slot);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        /* fill arguments */
        uint64_t token = virtio_crypto_next_token_locked(dev);
        slot->token = token;
        slot->pending = 0;
        slot->params.algo = algo;
        slot->params.service = service;
        slot->params.op = req_op;
        slot->params.sym_op_type = sym_op_type;
        slot->params.alg_chain_order = chain_order;
        slot->params.hash_mode = hash_mode;
        slot->params.hash_algo = hash_algo;
        slot->params.hash_result_len = result_len;
        slot->params.aad_len = aad_len;
        slot->params.tag_len = tag_len;
        slot->params.cipher_key_len = key_len;
        slot->params.auth_key_len = auth_len;
        slot->params.rsa_padding_algo = rsa_padding;
        slot->params.rsa_hash_algo = rsa_hash;
        slot->params.ec_curve_id = curve;
        slot->params.key_type = key_type;
        slot->subop = req_op;
        uint8_t *data_in = dev->data_in;
        uint8_t *data_out = dev->data_out;
        uintptr_t handle = sess != NULL ? sess->backend_handle : 0;
        int st = 0;
        dev->data_active = 1;
        dev->data_owner_qidx = slot->qidx;
        switch(service)
        {
        case VIRTIO_CRYPTO_SERVICE_HASH:
            memset(&slot->hash_args, 0, sizeof(slot->hash_args));
            slot->hash_args.token = token;
            slot->hash_args.ctx = slot;
            slot->hash_args.algo = algo;
            slot->hash_args.src = data_in + src_off;
            slot->hash_args.src_len = src_len;
            slot->hash_args.out = data_out;
            slot->hash_args.out_cap = result_len;
            slot->hash_args.out_len = 0;
            if(dev->backend->hash == NULL)
            {
                dev->data_active = 0;
                dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
            }
            st = dev->backend->hash(dev, handle, &slot->hash_args);
            break;
        case VIRTIO_CRYPTO_SERVICE_MAC:
            memset(&slot->mac_args, 0, sizeof(slot->mac_args));
            slot->mac_args.token = token;
            slot->mac_args.ctx = slot;
            slot->mac_args.algo = algo;
            slot->mac_args.auth_key = stat_mode ? (data_in + auth_off) : NULL;
            slot->mac_args.auth_key_len = stat_mode ? auth_len : 0;
            slot->mac_args.src = data_in + src_off;
            slot->mac_args.src_len = src_len;
            slot->mac_args.out = data_out;
            slot->mac_args.out_cap = result_len;
            slot->mac_args.out_len = 0;
            if(dev->backend->mac == NULL)
            {
                dev->data_active = 0;
                dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
            }
            st = dev->backend->mac(dev, handle, &slot->mac_args);
            break;
        case VIRTIO_CRYPTO_SERVICE_CIPHER:
            memset(&slot->cipher_args, 0, sizeof(slot->cipher_args));
            slot->cipher_args.token = token;
            slot->cipher_args.ctx = slot;
            slot->cipher_args.algo = algo;
            slot->cipher_args.op = req_op;
            slot->cipher_args.sym_op_type = sym_op_type;
            slot->cipher_args.alg_chain_order = chain_order;
            slot->cipher_args.hash_mode = hash_mode;
            slot->cipher_args.cipher_key = stat_mode ? (data_in + key_off) : NULL;
            slot->cipher_args.cipher_key_len = stat_mode ? key_len : 0;
            slot->cipher_args.auth_key = (stat_mode && auth_len > 0) ?
                    (data_in + auth_off) : NULL;
            slot->cipher_args.auth_key_len = stat_mode ? auth_len : 0;
            slot->cipher_args.hash_algo = hash_algo;
            slot->cipher_args.hash_result_len = result_len;
            slot->cipher_args.iv = (iv_len > 0 || iv_alloc > 0) ?
                    (data_in + iv_off) : NULL;
            slot->cipher_args.iv_len = iv_len;
            slot->cipher_args.src = data_in + src_off;
            slot->cipher_args.src_len = src_len;
            slot->cipher_args.aad = (aad_len > 0) ? (data_in + aad_off) : NULL;
            slot->cipher_args.aad_len = aad_len;
            slot->cipher_args.cipher_start_src_offset = cipher_start;
            slot->cipher_args.len_to_cipher = len_cipher;
            slot->cipher_args.hash_start_src_offset = hash_start;
            slot->cipher_args.len_to_hash = len_hash;
            slot->cipher_args.dst = data_out;
            slot->cipher_args.dst_cap = dst_len;
            slot->cipher_args.dst_len = 0;
            slot->cipher_args.hash_out = (result_len > 0) ?
                    (data_out + dst_len) : NULL;
            slot->cipher_args.hash_cap = result_len;
            slot->cipher_args.hash_len = 0;
            if(dev->backend->cipher == NULL)
            {
                dev->data_active = 0;
                dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
            }
            st = dev->backend->cipher(dev, handle, &slot->cipher_args);
            break;
        case VIRTIO_CRYPTO_SERVICE_AEAD:
            memset(&slot->aead_args, 0, sizeof(slot->aead_args));
            slot->aead_args.token = token;
            slot->aead_args.ctx = slot;
            slot->aead_args.algo = algo;
            slot->aead_args.op = req_op;
            slot->aead_args.tag_len = tag_len;
            slot->aead_args.key = stat_mode ? (data_in + key_off) : NULL;
            slot->aead_args.key_len = stat_mode ? key_len : 0;
            slot->aead_args.iv = (data_in + iv_off);
            slot->aead_args.iv_len = iv_len;
            slot->aead_args.src = data_in + src_off;
            slot->aead_args.src_len = src_len;
            slot->aead_args.aad = (aad_len > 0) ? (data_in + aad_off) : NULL;
            slot->aead_args.aad_len = aad_len;
            slot->aead_args.dst = data_out;
            slot->aead_args.dst_cap = dst_len;
            slot->aead_args.dst_len = 0;
            if(dev->backend->aead == NULL)
            {
                dev->data_active = 0;
                dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
            }
            st = dev->backend->aead(dev, handle, &slot->aead_args);
            break;
        case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
            memset(&slot->akcipher_args, 0, sizeof(slot->akcipher_args));
            slot->akcipher_args.token = token;
            slot->akcipher_args.ctx = slot;
            slot->akcipher_args.algo = algo;
            slot->akcipher_args.key_type = key_type;
            slot->akcipher_args.opcode = opcode;
            slot->akcipher_args.key = stat_mode ? (data_in + key_off) : NULL;
            slot->akcipher_args.key_len = stat_mode ? key_len : 0;
            slot->akcipher_args.rsa_padding_algo = rsa_padding;
            slot->akcipher_args.rsa_hash_algo = rsa_hash;
            slot->akcipher_args.ec_curve_id = curve;
            slot->akcipher_args.src = data_in + src_off;
            slot->akcipher_args.src_len = src_len;
            slot->akcipher_args.verify_data_len = is_verify ? dst_len : 0;
            slot->akcipher_args.dst = data_out;
            slot->akcipher_args.dst_cap = dst_len;
            slot->akcipher_args.dst_len = 0;
            if(dev->backend->akcipher == NULL)
            {
                dev->data_active = 0;
                dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
                return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
            }
            st = dev->backend->akcipher(dev, handle, &slot->akcipher_args);
            break;
        default:
            dev->data_active = 0;
            dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
            return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
        }
        if(st == HS_COMMON_VIRTIO_CRYPTO_PENDING)
        {
            slot->pending = 1;
            return HS_COMMON_VIRTIO_OK;
        }
        return virtio_crypto_data_handle_completion_locked(dev, slot, st);
    }
unknown_opcode:
    slot->out_capacity = 0;
    if(chain->writable_len < 1u)
    {
        return hs_common_d_complete_locked(dev, slot, 0, false);
    }
    return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_NOTSUPP);
}

hs_common_virtio_error_t virtio_crypto_data_handle_completion_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot, int status)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(status == HS_COMMON_VIRTIO_CRYPTO_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    slot->pending = 0;
    slot->completion_ready = 0;
    if(dev->data_active && dev->data_owner_qidx == slot->qidx)
    {
        dev->data_active = 0;
        dev->data_owner_qidx = VIRTIO_CRYPTO_NO_DATA_OWNER;
    }
    uint32_t mapped = (status == 0) ? VIRTIO_CRYPTO_OK :
            virtio_crypto_map_status(dev, slot->service, slot->opcode, status);
    uint32_t actual = 0;
    if(mapped == VIRTIO_CRYPTO_OK)
    {
        switch(slot->service)
        {
        case VIRTIO_CRYPTO_SERVICE_HASH:
            if(slot->hash_args.out_len != slot->hash_result_len)
            {
                mapped = VIRTIO_CRYPTO_ERR;
            }
            else
            {
                actual = slot->hash_result_len;
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_MAC:
            if(slot->mac_args.out_len != slot->hash_result_len)
            {
                mapped = VIRTIO_CRYPTO_ERR;
            }
            else
            {
                actual = slot->hash_result_len;
            }
            break;
        case VIRTIO_CRYPTO_SERVICE_CIPHER:
        {
            bool chain = (slot->params.sym_op_type ==
                    VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING);
            if(slot->cipher_args.dst_len != slot->dst_len ||
               (chain && slot->cipher_args.hash_len != slot->hash_result_len))
            {
                mapped = VIRTIO_CRYPTO_ERR;
            }
            else
            {
                actual = slot->dst_len +
                        (chain ? slot->hash_result_len : 0);
            }
            break;
        }
        case VIRTIO_CRYPTO_SERVICE_AEAD:
        {
            uint32_t expected = 0;
            if(slot->params.op == VIRTIO_CRYPTO_OP_ENCRYPT)
            {
                uint64_t exp64 = 0;
                if(!hs_common_d_add_ok(slot->src_len, slot->params.tag_len, &exp64) ||
                   exp64 > slot->dst_len)
                {
                    mapped = VIRTIO_CRYPTO_ERR;
                }
                else
                {
                    expected = (uint32_t)exp64;
                }
            }
            else
            {
                if(slot->src_len < slot->params.tag_len)
                {
                    mapped = VIRTIO_CRYPTO_ERR;
                }
                else
                {
                    expected = slot->src_len - slot->params.tag_len;
                }
            }
            if(mapped == VIRTIO_CRYPTO_OK)
            {
                if(slot->aead_args.dst_len != expected ||
                   expected > slot->dst_len)
                {
                    mapped = VIRTIO_CRYPTO_ERR;
                }
                else
                {
                    actual = expected;
                }
            }
            break;
        }
        case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
            if(slot->is_verify)
            {
                actual = 0;
            }
            else if(slot->akcipher_args.dst_len > slot->dst_len)
            {
                mapped = VIRTIO_CRYPTO_ERR;
            }
            else
            {
                actual = slot->akcipher_args.dst_len;
            }
            break;
        default:
            mapped = VIRTIO_CRYPTO_ERR;
            break;
        }
    }
    if(mapped != VIRTIO_CRYPTO_OK)
    {
        return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_ERR == mapped ? mapped : mapped);
    }
    if(slot->service == VIRTIO_CRYPTO_SERVICE_HASH ||
       slot->service == VIRTIO_CRYPTO_SERVICE_MAC)
    {
        if(!hs_common_d_write_payload_locked(dev, slot, 0, dev->data_out, actual))
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        return hs_common_d_write_inhdr_locked(dev, slot, slot->out_capacity,
                VIRTIO_CRYPTO_OK, actual + 1u);
    }
    if(slot->service == VIRTIO_CRYPTO_SERVICE_CIPHER)
    {
        if(!hs_common_d_write_payload_locked(dev, slot, 0, dev->data_out, slot->dst_len))
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(slot->params.sym_op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING)
        {
            if(!hs_common_d_write_payload_locked(dev, slot, slot->dst_len,
                    dev->data_out + slot->dst_len, slot->hash_result_len))
            {
                virtio_crypto_slot_release_locked(slot);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        return hs_common_d_write_inhdr_locked(dev, slot, slot->out_capacity,
                VIRTIO_CRYPTO_OK, actual + 1u);
    }
    if(slot->service == VIRTIO_CRYPTO_SERVICE_AEAD)
    {
        if(!hs_common_d_write_payload_locked(dev, slot, 0, dev->data_out, actual))
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        return hs_common_d_write_inhdr_locked(dev, slot, slot->out_capacity,
                VIRTIO_CRYPTO_OK, actual + 1u);
    }
    if(slot->service == VIRTIO_CRYPTO_SERVICE_AKCIPHER)
    {
        if(!slot->is_verify)
        {
            if(!hs_common_d_write_payload_locked(dev, slot, 0, dev->data_out, actual))
            {
                virtio_crypto_slot_release_locked(slot);
                return HS_COMMON_VIRTIO_ERR_IO;
            }
        }
        return hs_common_d_write_inhdr_locked(dev, slot, slot->out_capacity,
                VIRTIO_CRYPTO_OK, slot->is_verify ? 1u : actual + 1u);
    }
    return hs_common_d_fail_locked(dev, slot, VIRTIO_CRYPTO_ERR);
}

hs_common_virtio_error_t virtio_crypto_process_dataq_locked(
        hs_common_virtio_crypto_t *dev, uint32_t qidx)
{
    if(dev == NULL || qidx >= dev->max_dataqueues)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(dev->data_active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_crypto_slot_t *slot = &dev->slots[qidx];
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_CRYPTO_DATA_LOOP_LIMIT; limit++)
    {
        if(slot->in_use || dev->data_active)
        {
            break;
        }
        hs_common_virtio_chain_t chain;
        memset(&chain, 0, sizeof(chain));
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        hs_common_virtio_crypto_t *sdev = slot->dev;
        uint32_t sqidx = slot->qidx;
        memset(slot, 0, sizeof(*slot));
        slot->dev = sdev;
        slot->qidx = sqidx;
        slot->in_use = 1;
        slot->chain = chain;
        err = hs_common_d_process_one_locked(dev, slot);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(slot->in_use)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}
