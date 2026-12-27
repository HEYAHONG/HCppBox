/***************************************************************
 * Name:      virtio_crypto_ctrl.c
 * Purpose:   实现virtio-crypto控制队列会话请求处理
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_crypto_internal.h"
#include <string.h>

#define VIRTIO_CRYPTO_LOOP_LIMIT 16u

static uint32_t hs_common_crypto_rd32(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u32(buf + off, false);
}

static uint64_t hs_common_crypto_rd64(const uint8_t *buf, uint32_t off)
{
    return hs_common_virtio_decode_u64(buf + off, false);
}

static void hs_common_crypto_wr32(uint8_t *buf, uint32_t v)
{
    hs_common_virtio_encode_u32(buf, v, false);
}

static void hs_common_crypto_wr64(uint8_t *buf, uint64_t v)
{
    hs_common_virtio_encode_u64(buf, v, false);
}

static bool hs_common_crypto_ctrl_create_opcode(uint32_t opcode)
{
    return opcode == VIRTIO_CRYPTO_CIPHER_CREATE_SESSION ||
           opcode == VIRTIO_CRYPTO_HASH_CREATE_SESSION ||
           opcode == VIRTIO_CRYPTO_MAC_CREATE_SESSION ||
           opcode == VIRTIO_CRYPTO_AEAD_CREATE_SESSION ||
           opcode == VIRTIO_CRYPTO_AKCIPHER_CREATE_SESSION;
}

static bool hs_common_crypto_ctrl_destroy_opcode(uint32_t opcode)
{
    return opcode == VIRTIO_CRYPTO_CIPHER_DESTROY_SESSION ||
           opcode == VIRTIO_CRYPTO_HASH_DESTROY_SESSION ||
           opcode == VIRTIO_CRYPTO_MAC_DESTROY_SESSION ||
           opcode == VIRTIO_CRYPTO_AEAD_DESTROY_SESSION ||
           opcode == VIRTIO_CRYPTO_AKCIPHER_DESTROY_SESSION;
}

static uint32_t hs_common_crypto_ctrl_rev1_flf_len(uint32_t opcode)
{
    switch(opcode)
    {
    case VIRTIO_CRYPTO_CIPHER_CREATE_SESSION:
        return 56u;
    case VIRTIO_CRYPTO_HASH_CREATE_SESSION:
        return 8u;
    case VIRTIO_CRYPTO_MAC_CREATE_SESSION:
        return 16u;
    case VIRTIO_CRYPTO_AEAD_CREATE_SESSION:
        return 24u;
    case VIRTIO_CRYPTO_AKCIPHER_CREATE_SESSION:
        return 56u;
    case VIRTIO_CRYPTO_CIPHER_DESTROY_SESSION:
    case VIRTIO_CRYPTO_HASH_DESTROY_SESSION:
    case VIRTIO_CRYPTO_MAC_DESTROY_SESSION:
    case VIRTIO_CRYPTO_AEAD_DESTROY_SESSION:
    case VIRTIO_CRYPTO_AKCIPHER_DESTROY_SESSION:
        return 8u;
    default:
        return 8u;
    }
}

hs_common_virtio_error_t virtio_crypto_ctrl_respond_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        bool is_create, uint64_t session_id, uint32_t status)
{
    if(dev == NULL || slot == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t len = is_create ? 16u : 1u;
    if(slot->chain.writable_len < len)
    {
        hs_common_virtio_crypto_slot_t *s = slot;
        uint64_t tok_copy = 0;
        (void)tok_copy;
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, s->qidx);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = s->chain.id;
        c.ndescs = s->chain.ndescs;
        c.seq = s->chain.seq;
        c.len = 0;
        c.has_write = 0;
        bool notified = false;
        hs_common_virtio_error_t err = q != NULL ?
                hs_common_virtio_queue_complete_locked(q, &c, &notified) :
                HS_COMMON_VIRTIO_ERR_QUEUE;
        virtio_crypto_slot_release_locked(s);
        return err;
    }
    uint8_t buf[16];
    memset(buf, 0, sizeof(buf));
    if(is_create)
    {
        hs_common_crypto_wr64(buf + 0, session_id);
        hs_common_crypto_wr32(buf + 8, status);
        hs_common_crypto_wr32(buf + 12, 0);
    }
    else
    {
        buf[0] = (uint8_t)(status & 0xffu);
    }
    if(hs_common_virtio_chain_write(&slot->chain, &dev->base.mem, 0, buf, len,
            NULL) != HS_COMMON_VIRTIO_OK)
    {
        virtio_crypto_slot_release_locked(slot);
        return HS_COMMON_VIRTIO_ERR_IO;
    }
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
    c.len = len;
    c.has_write = 1;
    bool notified = false;
    hs_common_virtio_error_t err =
            hs_common_virtio_queue_complete_locked(q, &c, &notified);
    virtio_crypto_slot_release_locked(slot);
    return err;
}

hs_common_virtio_error_t virtio_crypto_ctrl_handle_completion_locked(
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
    if(hs_common_crypto_ctrl_create_opcode(slot->opcode))
    {
        if(status == 0)
        {
            hs_common_virtio_crypto_session_t *sess =
                    virtio_crypto_session_find_index_locked(dev, slot->session_index);
            if(sess == NULL || slot->session_index_valid == 0)
            {
                return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0,
                        VIRTIO_CRYPTO_ERR);
            }
            sess->state = 2u;
            sess->backend_handle = slot->backend_handle;
            return virtio_crypto_ctrl_respond_locked(dev, slot, true,
                    slot->session_id, VIRTIO_CRYPTO_OK);
        }
        if(slot->session_index_valid != 0)
        {
            virtio_crypto_session_release_locked(dev, slot->session_index);
            slot->session_index_valid = 0;
        }
        uint32_t mapped = VIRTIO_CRYPTO_ERR;
        if(status == VIRTIO_CRYPTO_NOTSUPP)
        {
            mapped = VIRTIO_CRYPTO_NOTSUPP;
        }
        else if(status == VIRTIO_CRYPTO_NOSPC &&
                virtio_crypto_neg_locked(dev, HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1))
        {
            mapped = VIRTIO_CRYPTO_NOSPC;
        }
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0, mapped);
    }
    if(hs_common_crypto_ctrl_destroy_opcode(slot->opcode))
    {
        if(status == 0)
        {
            if(slot->session_index_valid != 0)
            {
                virtio_crypto_session_release_locked(dev, slot->session_index);
                slot->session_index_valid = 0;
            }
            return virtio_crypto_ctrl_respond_locked(dev, slot, false, 0,
                    VIRTIO_CRYPTO_OK);
        }
        return virtio_crypto_ctrl_respond_locked(dev, slot, false, 0,
                VIRTIO_CRYPTO_ERR);
    }
    return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0, VIRTIO_CRYPTO_ERR);
}

hs_common_virtio_error_t virtio_crypto_ctrl_destroy_session_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        uint32_t opcode, uint32_t flf_len, const uint8_t *flf)
{
    (void)flf_len;
    uint64_t session_id = hs_common_crypto_rd64(flf, 0);
    hs_common_virtio_crypto_session_t *sess =
            virtio_crypto_session_find_active_locked(dev, session_id);
    if(sess == NULL)
    {
        return virtio_crypto_ctrl_respond_locked(dev, slot, false, 0,
                VIRTIO_CRYPTO_ERR);
    }
    uint32_t idx = (uint32_t)(sess - dev->sessions);
    slot->opcode = opcode;
    slot->session_index = idx;
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    slot->service = opcode >> 8;
    if(dev->backend->session_destroy == NULL)
    {
        return virtio_crypto_ctrl_respond_locked(dev, slot, false, 0,
                VIRTIO_CRYPTO_ERR);
    }
    slot->token = virtio_crypto_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->session_destroy(dev, slot->token, slot,
            sess->backend_handle);
    if(st == HS_COMMON_VIRTIO_CRYPTO_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_crypto_ctrl_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_crypto_ctrl_create_session_locked(
        hs_common_virtio_crypto_t *dev, hs_common_virtio_crypto_slot_t *slot,
        uint32_t opcode, uint32_t flf_len, const uint8_t *flf, uint32_t flf_avail)
{
    if(flf_avail < flf_len)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t service = opcode >> 8;
    if(service > VIRTIO_CRYPTO_SERVICE_AKCIPHER ||
       !virtio_crypto_service_offered(dev, service))
    {
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0,
                VIRTIO_CRYPTO_NOTSUPP);
    }
    hs_common_virtio_crypto_session_params_t params;
    memset(&params, 0, sizeof(params));
    uint32_t key_len = 0, auth_len = 0;
    uint32_t status = VIRTIO_CRYPTO_OK;
    params.service = service;
    switch(service)
    {
    case VIRTIO_CRYPTO_SERVICE_CIPHER:
    {
        uint32_t op_type = hs_common_crypto_rd32(flf, 48);
        if(op_type == VIRTIO_CRYPTO_SYM_OP_CIPHER)
        {
            uint32_t algo = hs_common_crypto_rd32(flf, 0);
            key_len = hs_common_crypto_rd32(flf, 4);
            uint32_t op = hs_common_crypto_rd32(flf, 8);
            if(!virtio_crypto_cipher_algo_valid(dev, algo) ||
               (op != VIRTIO_CRYPTO_OP_ENCRYPT && op != VIRTIO_CRYPTO_OP_DECRYPT))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            else if(key_len > dev->caps.max_cipher_key_len)
            {
                status = VIRTIO_CRYPTO_ERR;
            }
            params.algo = algo;
            params.op = op;
            params.sym_op_type = op_type;
            params.cipher_key_len = key_len;
        }
        else if(op_type == VIRTIO_CRYPTO_SYM_OP_ALGORITHM_CHAINING)
        {
            uint32_t order = hs_common_crypto_rd32(flf, 0);
            uint32_t hash_mode = hs_common_crypto_rd32(flf, 4);
            uint32_t c_algo = hs_common_crypto_rd32(flf, 8);
            key_len = hs_common_crypto_rd32(flf, 12);
            uint32_t c_op = hs_common_crypto_rd32(flf, 16);
            uint32_t h_algo = hs_common_crypto_rd32(flf, 24);
            uint32_t h_len = hs_common_crypto_rd32(flf, 28);
            uint32_t a_len = (hash_mode == VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH) ?
                    hs_common_crypto_rd32(flf, 32) : 0;
            uint32_t aad = hs_common_crypto_rd32(flf, 40);
            if((order != VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_HASH_THEN_CIPHER &&
                order != VIRTIO_CRYPTO_SYM_ALG_CHAIN_ORDER_CIPHER_THEN_HASH) ||
               (hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_PLAIN &&
                hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH &&
                hash_mode != VIRTIO_CRYPTO_SYM_HASH_MODE_NESTED) ||
               (c_op != VIRTIO_CRYPTO_OP_ENCRYPT && c_op != VIRTIO_CRYPTO_OP_DECRYPT))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            if(status == VIRTIO_CRYPTO_OK &&
               !virtio_crypto_cipher_algo_valid(dev, c_algo))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            if(status == VIRTIO_CRYPTO_OK)
            {
                bool hash_ok = (hash_mode == VIRTIO_CRYPTO_SYM_HASH_MODE_AUTH) ?
                        virtio_crypto_mac_algo_valid(dev, h_algo) :
                        virtio_crypto_hash_algo_valid(dev, h_algo);
                if(!hash_ok)
                {
                    status = VIRTIO_CRYPTO_NOTSUPP;
                }
            }
            if(status == VIRTIO_CRYPTO_OK)
            {
                if(key_len > dev->caps.max_cipher_key_len ||
                   a_len > dev->caps.max_auth_key_len ||
                   (uint64_t)h_len > dev->max_size ||
                   (uint64_t)aad > dev->max_size)
                {
                    status = VIRTIO_CRYPTO_ERR;
                }
            }
            auth_len = a_len;
            params.algo = c_algo;
            params.op = c_op;
            params.sym_op_type = op_type;
            params.alg_chain_order = order;
            params.hash_mode = hash_mode;
            params.hash_algo = h_algo;
            params.hash_result_len = h_len;
            params.cipher_key_len = key_len;
            params.auth_key_len = auth_len;
            params.aad_len = aad;
        }
        else
        {
            status = VIRTIO_CRYPTO_NOTSUPP;
        }
        break;
    }
    case VIRTIO_CRYPTO_SERVICE_HASH:
    {
        uint32_t algo = hs_common_crypto_rd32(flf, 0);
        uint32_t result_len = hs_common_crypto_rd32(flf, 4);
        if(!virtio_crypto_hash_algo_valid(dev, algo))
        {
            status = VIRTIO_CRYPTO_NOTSUPP;
        }
        else if((uint64_t)result_len > dev->max_size)
        {
            status = VIRTIO_CRYPTO_ERR;
        }
        params.algo = algo;
        params.hash_algo = algo;
        params.hash_result_len = result_len;
        break;
    }
    case VIRTIO_CRYPTO_SERVICE_MAC:
    {
        uint32_t algo = hs_common_crypto_rd32(flf, 0);
        uint32_t result_len = hs_common_crypto_rd32(flf, 4);
        auth_len = hs_common_crypto_rd32(flf, 8);
        if(!virtio_crypto_mac_algo_valid(dev, algo))
        {
            status = VIRTIO_CRYPTO_NOTSUPP;
        }
        else if((uint64_t)result_len > dev->max_size ||
                auth_len > dev->caps.max_auth_key_len)
        {
            status = VIRTIO_CRYPTO_ERR;
        }
        params.algo = algo;
        params.hash_algo = algo;
        params.hash_result_len = result_len;
        params.auth_key_len = auth_len;
        break;
    }
    case VIRTIO_CRYPTO_SERVICE_AEAD:
    {
        uint32_t algo = hs_common_crypto_rd32(flf, 0);
        key_len = hs_common_crypto_rd32(flf, 4);
        uint32_t tag_len = hs_common_crypto_rd32(flf, 8);
        uint32_t aad_len = hs_common_crypto_rd32(flf, 12);
        uint32_t op = hs_common_crypto_rd32(flf, 16);
        if(!virtio_crypto_aead_algo_valid(dev, algo) ||
           (op != VIRTIO_CRYPTO_OP_ENCRYPT && op != VIRTIO_CRYPTO_OP_DECRYPT))
        {
            status = VIRTIO_CRYPTO_NOTSUPP;
        }
        else if(key_len > dev->caps.max_cipher_key_len ||
                (uint64_t)tag_len > dev->max_size ||
                (uint64_t)aad_len > dev->max_size)
        {
            status = VIRTIO_CRYPTO_ERR;
        }
        params.algo = algo;
        params.op = op;
        params.cipher_key_len = key_len;
        params.tag_len = tag_len;
        params.aad_len = aad_len;
        break;
    }
    case VIRTIO_CRYPTO_SERVICE_AKCIPHER:
    {
        uint32_t algo = hs_common_crypto_rd32(flf, 0);
        uint32_t key_type = hs_common_crypto_rd32(flf, 4);
        key_len = hs_common_crypto_rd32(flf, 8);
        if(!virtio_crypto_akcipher_algo_valid(dev, algo) ||
           (key_type != VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PUBLIC &&
            key_type != VIRTIO_CRYPTO_AKCIPHER_KEY_TYPE_PRIVATE))
        {
            status = VIRTIO_CRYPTO_NOTSUPP;
        }
        else if(algo == VIRTIO_CRYPTO_AKCIPHER_RSA)
        {
            uint32_t padding = hs_common_crypto_rd32(flf, 12);
            uint32_t hash_algo = hs_common_crypto_rd32(flf, 16);
            if(padding != VIRTIO_CRYPTO_RSA_RAW_PADDING &&
               padding != VIRTIO_CRYPTO_RSA_PKCS1_PADDING)
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            else if(padding == VIRTIO_CRYPTO_RSA_PKCS1_PADDING &&
                    (hash_algo < VIRTIO_CRYPTO_RSA_MD2 ||
                     hash_algo > VIRTIO_CRYPTO_RSA_SHA224))
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            params.rsa_padding_algo = padding;
            params.rsa_hash_algo = padding == VIRTIO_CRYPTO_RSA_PKCS1_PADDING ?
                    hash_algo : 0;
        }
        else if(algo == VIRTIO_CRYPTO_AKCIPHER_ECDSA)
        {
            uint32_t curve = hs_common_crypto_rd32(flf, 12);
            if(curve < VIRTIO_CRYPTO_CURVE_NIST_P192 ||
               curve > VIRTIO_CRYPTO_CURVE_NIST_P521)
            {
                status = VIRTIO_CRYPTO_NOTSUPP;
            }
            params.ec_curve_id = curve;
        }
        if(status == VIRTIO_CRYPTO_OK && (uint64_t)key_len > dev->max_size)
        {
            status = VIRTIO_CRYPTO_ERR;
        }
        params.algo = algo;
        params.key_type = key_type;
        params.cipher_key_len = key_len;
        break;
    }
    default:
        status = VIRTIO_CRYPTO_NOTSUPP;
        break;
    }
    if(status != VIRTIO_CRYPTO_OK)
    {
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0, status);
    }
    uint64_t vlf_len = (uint64_t)key_len + (uint64_t)auth_len;
    if(16u + (uint64_t)flf_len + vlf_len > HS_COMMON_VIRTIO_CRYPTO_CTRL_BUF_SIZE)
    {
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0,
                VIRTIO_CRYPTO_ERR);
    }
    uint64_t total_read = 16u + (uint64_t)flf_len + vlf_len;
    if(total_read > slot->chain.readable_len)
    {
        hs_common_virtio_crypto_slot_t *sl = slot;
        hs_common_virtio_queue_t *q =
                hs_common_virtio_device_queue_get_locked(&dev->base, sl->qidx);
        hs_common_virtio_completion_t c;
        memset(&c, 0, sizeof(c));
        c.id = sl->chain.id;
        c.ndescs = sl->chain.ndescs;
        c.seq = sl->chain.seq;
        c.len = 0;
        c.has_write = 0;
        bool notified = false;
        hs_common_virtio_error_t err = q != NULL ?
                hs_common_virtio_queue_complete_locked(q, &c, &notified) :
                HS_COMMON_VIRTIO_ERR_QUEUE;
        virtio_crypto_slot_release_locked(sl);
        return err;
    }
    const uint8_t *key_ptr = NULL;
    const uint8_t *auth_ptr = NULL;
    if(vlf_len > 0)
    {
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem,
                16u + (uint64_t)flf_len, dev->ctrl_buf, (size_t)vlf_len,
                NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(key_len > 0)
        {
            key_ptr = dev->ctrl_buf;
        }
        if(auth_len > 0)
        {
            auth_ptr = dev->ctrl_buf + key_len;
        }
    }
    int sidx = virtio_crypto_session_alloc_locked(dev);
    if(sidx < 0)
    {
        uint32_t st = virtio_crypto_neg_locked(dev,
                HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1) ?
                VIRTIO_CRYPTO_NOSPC : VIRTIO_CRYPTO_ERR;
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0, st);
    }
    uint64_t session_id = virtio_crypto_session_alloc_id_locked(dev);
    hs_common_virtio_crypto_session_t *sess = &dev->sessions[sidx];
    memset(sess, 0, sizeof(*sess));
    sess->state = 1u;
    sess->session_id = session_id;
    sess->service = service;
    sess->algo = params.algo;
    sess->params = params;
    slot->opcode = opcode;
    slot->service = service;
    slot->params = params;
    slot->session_index = (uint32_t)sidx;
    slot->session_index_valid = 1;
    slot->session_id = session_id;
    if(dev->backend->session_create == NULL)
    {
        virtio_crypto_session_release_locked(dev, (uint32_t)sidx);
        slot->session_index_valid = 0;
        return virtio_crypto_ctrl_respond_locked(dev, slot, true, 0,
                VIRTIO_CRYPTO_ERR);
    }
    slot->token = virtio_crypto_next_token_locked(dev);
    slot->pending = 0;
    int st = dev->backend->session_create(dev, slot->token, slot,
            &slot->params, key_ptr, key_len, auth_ptr, auth_len,
            &slot->backend_handle);
    if(st == HS_COMMON_VIRTIO_CRYPTO_PENDING)
    {
        slot->pending = 1;
        return HS_COMMON_VIRTIO_OK;
    }
    return virtio_crypto_ctrl_handle_completion_locked(dev, slot, st);
}

hs_common_virtio_error_t virtio_crypto_process_ctrlq_locked(
        hs_common_virtio_crypto_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    uint32_t qidx = dev->max_dataqueues;
    hs_common_virtio_crypto_slot_t *slot = &dev->slots[qidx];
    hs_common_virtio_queue_t *q =
            hs_common_virtio_device_queue_get_locked(&dev->base, qidx);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    for(uint32_t limit = 0; limit < VIRTIO_CRYPTO_LOOP_LIMIT; limit++)
    {
        if(slot->in_use)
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
        slot->is_control = 1;
        slot->in_use = 1;
        slot->chain = chain;
        if(chain.readable_len < 16u)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            bool notified = false;
            err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
            virtio_crypto_slot_release_locked(slot);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        uint8_t hdr[16];
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 0, hdr,
                sizeof(hdr), NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        uint32_t opcode = hs_common_crypto_rd32(hdr, 0);
        bool is_create = hs_common_crypto_ctrl_create_opcode(opcode);
        bool is_destroy = hs_common_crypto_ctrl_destroy_opcode(opcode);
        if(!is_create && !is_destroy)
        {
            if(chain.writable_len >= 16u)
            {
                slot->opcode = opcode;
                err = virtio_crypto_ctrl_respond_locked(dev, slot, true, 0,
                        VIRTIO_CRYPTO_NOTSUPP);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
            }
            else
            {
                hs_common_virtio_completion_t c;
                memset(&c, 0, sizeof(c));
                c.id = chain.id;
                c.ndescs = chain.ndescs;
                c.seq = chain.seq;
                bool notified = false;
                err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
                virtio_crypto_slot_release_locked(slot);
                if(err != HS_COMMON_VIRTIO_OK)
                {
                    return err;
                }
            }
            continue;
        }
        uint32_t outcome_len = is_create ? 16u : 1u;
        if(chain.writable_len < outcome_len)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            bool notified = false;
            err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
            virtio_crypto_slot_release_locked(slot);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        bool rev1 = virtio_crypto_neg_locked(dev,
                HS_COMMON_VIRTIO_CRYPTO_F_REVISION_1);
        uint32_t flf_len = rev1 ? hs_common_crypto_ctrl_rev1_flf_len(opcode) : 56u;
        if(chain.readable_len < 16u + (uint64_t)flf_len)
        {
            hs_common_virtio_completion_t c;
            memset(&c, 0, sizeof(c));
            c.id = chain.id;
            c.ndescs = chain.ndescs;
            c.seq = chain.seq;
            bool notified = false;
            err = hs_common_virtio_queue_complete_locked(q, &c, &notified);
            virtio_crypto_slot_release_locked(slot);
            if(err != HS_COMMON_VIRTIO_OK)
            {
                return err;
            }
            continue;
        }
        memset(slot->flf, 0, sizeof(slot->flf));
        if(hs_common_virtio_chain_read(&slot->chain, &dev->base.mem, 16, slot->flf,
                flf_len, NULL) != HS_COMMON_VIRTIO_OK)
        {
            virtio_crypto_slot_release_locked(slot);
            return HS_COMMON_VIRTIO_ERR_IO;
        }
        if(is_create)
        {
            err = virtio_crypto_ctrl_create_session_locked(dev, slot, opcode,
                    flf_len, slot->flf, flf_len);
        }
        else
        {
            err = virtio_crypto_ctrl_destroy_session_locked(dev, slot, opcode,
                    flf_len, slot->flf);
        }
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
