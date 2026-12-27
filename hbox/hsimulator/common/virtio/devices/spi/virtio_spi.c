/***************************************************************
 * Name:      virtio_spi.c
 * Purpose:   实现virtio-spi设备
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-25
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_spi.h"
#include <string.h>

#define VIRTIO_SPI_STATE_IDLE 0u
#define VIRTIO_SPI_STATE_SYNC_ACTIVE 1u
#define VIRTIO_SPI_STATE_WAIT 2u
#define VIRTIO_SPI_STATE_DONE 3u

static bool hs_common_virtio_spi_tx_read(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, uint8_t *data, size_t len);
static bool hs_common_virtio_spi_tx_write(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, const uint8_t *data, size_t len);
static bool hs_common_virtio_spi_rx_read(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, uint8_t *data, size_t len);
static bool hs_common_virtio_spi_rx_write(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, const uint8_t *data, size_t len);

static void hs_common_virtio_spi_ctx_clear(hs_common_virtio_spi_t *dev)
{
    memset(&dev->active_ctx, 0, sizeof(dev->active_ctx));
    dev->active_ctx.state = VIRTIO_SPI_STATE_IDLE;
    dev->active_ctx.tx_buf.ctx = &dev->active_ctx;
    dev->active_ctx.tx_buf.kind = 1;
    dev->active_ctx.tx_buf.read = hs_common_virtio_spi_tx_read;
    dev->active_ctx.tx_buf.write = hs_common_virtio_spi_tx_write;
    dev->active_ctx.rx_buf.ctx = &dev->active_ctx;
    dev->active_ctx.rx_buf.kind = 2;
    dev->active_ctx.rx_buf.read = hs_common_virtio_spi_rx_read;
    dev->active_ctx.rx_buf.write = hs_common_virtio_spi_rx_write;
}

static uint64_t hs_common_virtio_spi_next_token(hs_common_virtio_spi_t *dev)
{
    do
    {
        dev->next_token++;
    } while(dev->next_token == 0);
    return dev->next_token;
}

static bool hs_common_virtio_spi_ctx_aligned(const hs_common_virtio_spi_req_ctx_t *ctx)
{
    return ctx != NULL &&
           (((uintptr_t)ctx) % _Alignof(hs_common_virtio_spi_req_ctx_t)) == 0;
}

static bool hs_common_virtio_spi_access_valid(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        hs_common_virtio_spi_t **dev_out)
{
    if(!hs_common_virtio_spi_ctx_aligned(ctxp))
    {
        return false;
    }
    hs_common_virtio_spi_req_ctx_t *ctx = ctxp;
    if(ctx->owner == NULL ||
       (((uintptr_t)ctx->owner) % _Alignof(hs_common_virtio_spi_t)) != 0)
    {
        return false;
    }
    hs_common_virtio_spi_t *dev = ctx->owner;
    if(ctx != &dev->active_ctx || token == 0 || token != ctx->token ||
       generation != ctx->generation ||
       (ctx->state != VIRTIO_SPI_STATE_SYNC_ACTIVE &&
        ctx->state != VIRTIO_SPI_STATE_WAIT) ||
       ctx->done)
    {
        return false;
    }
    if(dev_out != NULL)
    {
        *dev_out = dev;
    }
    return true;
}

static bool hs_common_virtio_spi_tx_read(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, uint8_t *data, size_t len)
{
    hs_common_virtio_spi_t *dev = NULL;
    if(!hs_common_virtio_spi_access_valid(ctxp, token, generation, &dev))
    {
        return false;
    }
    hs_common_virtio_spi_req_ctx_t *ctx = &dev->active_ctx;
    uint64_t end = (uint64_t)off + (uint64_t)len;
    if(end > (uint64_t)ctx->tx_len || (len > 0 && data == NULL))
    {
        return false;
    }
    return hs_common_virtio_chain_read(&ctx->chain, &dev->base.mem,
            (uint64_t)32u + (uint64_t)off, data, len, NULL) == HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_spi_tx_write(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, const uint8_t *data, size_t len)
{
    (void)ctxp;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool hs_common_virtio_spi_rx_read(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, uint8_t *data, size_t len)
{
    (void)ctxp;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool hs_common_virtio_spi_rx_write(hs_common_virtio_spi_req_ctx_t *ctxp, uint64_t token, uint32_t generation,
        size_t off, const uint8_t *data, size_t len)
{
    hs_common_virtio_spi_t *dev = NULL;
    if(!hs_common_virtio_spi_access_valid(ctxp, token, generation, &dev))
    {
        return false;
    }
    hs_common_virtio_spi_req_ctx_t *ctx = &dev->active_ctx;
    uint64_t end = (uint64_t)off + (uint64_t)len;
    if(end > (uint64_t)ctx->rx_len || (len > 0 && data == NULL))
    {
        return false;
    }
    if((uint64_t)off != (uint64_t)ctx->rx_written)
    {
        return false;
    }
    if(len == 0)
    {
        return true;
    }
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(&ctx->chain,
            &dev->base.mem, (uint64_t)off, data, len, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return false;
    }
    ctx->rx_written += (uint32_t)len;
    if(ctx->rx_written >= ctx->rx_len)
    {
        ctx->rx_written_full = 1;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_spi_complete_chain_locked(
        hs_common_virtio_spi_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t used_len, bool has_write)
{
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    hs_common_virtio_completion_t c;
    memset(&c, 0, sizeof(c));
    c.id = chain->id;
    c.len = used_len;
    c.ndescs = chain->ndescs;
    c.seq = chain->seq;
    c.has_write = has_write ? 1u : 0u;
    return hs_common_virtio_queue_complete_locked(q, &c, NULL);
}

static hs_common_virtio_error_t hs_common_virtio_spi_write_result_locked(
        hs_common_virtio_spi_t *dev, const hs_common_virtio_chain_t *chain,
        uint32_t result_off, uint8_t result, uint32_t used_len)
{
    uint8_t b = result;
    hs_common_virtio_error_t err = hs_common_virtio_chain_write(chain,
            &dev->base.mem, result_off, &b, 1, NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    return hs_common_virtio_spi_complete_chain_locked(dev, chain, used_len, true);
}

static hs_common_virtio_error_t hs_common_virtio_spi_finish_bad_chain_locked(
        hs_common_virtio_spi_t *dev, const hs_common_virtio_chain_t *chain,
        uint8_t result)
{
    uint64_t in_len = chain->writable_len;
    if(in_len == 0)
    {
        return hs_common_virtio_spi_complete_chain_locked(dev, chain, 0, false);
    }
    if(in_len > 0xffffffffULL)
    {
        return HS_COMMON_VIRTIO_ERR_RANGE;
    }
    return hs_common_virtio_spi_write_result_locked(dev, chain, (uint32_t)(in_len - 1),
            result, (uint32_t)in_len);
}

static hs_common_virtio_error_t hs_common_virtio_spi_finalize_active_locked(
        hs_common_virtio_spi_t *dev)
{
    hs_common_virtio_spi_req_ctx_t *ctx = &dev->active_ctx;
    if(ctx->state != VIRTIO_SPI_STATE_WAIT &&
       ctx->state != VIRTIO_SPI_STATE_SYNC_ACTIVE)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_chain_t chain = ctx->chain;
    uint32_t result_off = ctx->result_off;
    uint32_t used_len = ctx->used_len;
    uint8_t result = ctx->result;
    if(result == HS_COMMON_VIRTIO_SPI_TRANS_OK &&
       ctx->rx_written != ctx->rx_len)
    {
        result = HS_COMMON_VIRTIO_SPI_TRANS_ERR;
    }
    if(result != HS_COMMON_VIRTIO_SPI_TRANS_OK)
    {
        result = HS_COMMON_VIRTIO_SPI_TRANS_ERR;
    }
    hs_common_virtio_error_t err = hs_common_virtio_spi_write_result_locked(dev, &chain,
            result_off, result, used_len);
    hs_common_virtio_spi_ctx_clear(dev);
    return err;
}

static bool hs_common_virtio_spi_check_nbits(uint8_t nbits, uint8_t supported)
{
    if(nbits == 0 || nbits == 1)
    {
        return true;
    }
    if(nbits == 2)
    {
        return (supported & 0x1u) != 0;
    }
    if(nbits == 4)
    {
        return (supported & 0x2u) != 0;
    }
    if(nbits == 8)
    {
        return (supported & 0x4u) != 0;
    }
    return false;
}

static bool hs_common_virtio_spi_validate_params(const hs_common_virtio_spi_config_t *cfg,
        const hs_common_virtio_spi_transfer_head_cfg_t *head)
{
    if(head->chip_select_id >= cfg->cs_max_number)
    {
        return false;
    }
    if(head->bits_per_word == 0)
    {
        return false;
    }
    if(cfg->bits_per_word_mask != 0)
    {
        if(head->bits_per_word > 32)
        {
            return false;
        }
        if((cfg->bits_per_word_mask & (1u << (head->bits_per_word - 1u))) == 0)
        {
            return false;
        }
    }
    if(head->cs_change > 1)
    {
        return false;
    }
    if(head->cs_change == 1 && cfg->cs_change_supported == 0)
    {
        return false;
    }
    if(!hs_common_virtio_spi_check_nbits(head->tx_nbits, cfg->tx_nbits_supported) ||
       !hs_common_virtio_spi_check_nbits(head->rx_nbits, cfg->rx_nbits_supported))
    {
        return false;
    }
    if(head->reserved[0] != 0 || head->reserved[1] != 0 || head->reserved[2] != 0)
    {
        return false;
    }
    if((head->mode & ~0x1fu) != 0)
    {
        return false;
    }
    uint32_t cpha = cfg->mode_func_supported & 0x3u;
    uint32_t cpol = (cfg->mode_func_supported >> 2) & 0x3u;
    if(((head->mode & 0x1u) != 0) ? ((cpha & 0x2u) == 0) : ((cpha & 0x1u) == 0))
    {
        return false;
    }
    if(((head->mode & 0x2u) != 0) ? ((cpol & 0x2u) == 0) : ((cpol & 0x1u) == 0))
    {
        return false;
    }
    if((head->mode & 0x4u) != 0 && (cfg->mode_func_supported & (1u << 4)) == 0)
    {
        return false;
    }
    if((head->mode & 0x8u) != 0 && (cfg->mode_func_supported & (1u << 5)) == 0)
    {
        return false;
    }
    if((head->mode & 0x10u) != 0 && (cfg->mode_func_supported & (1u << 6)) == 0)
    {
        return false;
    }
    if(head->freq == 0)
    {
        return false;
    }
    if(cfg->max_freq_hz != 0 && head->freq > cfg->max_freq_hz)
    {
        return false;
    }
    if(head->word_delay_ns > 0 &&
       (cfg->max_word_delay_ns == 0 || head->word_delay_ns > cfg->max_word_delay_ns))
    {
        return false;
    }
    if(head->cs_setup_ns > 0 &&
       (cfg->max_cs_setup_ns == 0 || head->cs_setup_ns > cfg->max_cs_setup_ns))
    {
        return false;
    }
    if(head->cs_delay_hold_ns > 0 &&
       (cfg->max_cs_hold_ns == 0 || head->cs_delay_hold_ns > cfg->max_cs_hold_ns))
    {
        return false;
    }
    if(head->cs_change_delay_inactive_ns > 0 &&
       (cfg->max_cs_inactive_ns == 0 ||
        head->cs_change_delay_inactive_ns > cfg->max_cs_inactive_ns))
    {
        return false;
    }
    return true;
}

static hs_common_virtio_error_t hs_common_virtio_spi_handle_chain_locked(
        hs_common_virtio_spi_t *dev, const hs_common_virtio_chain_t *chain)
{
    uint64_t out_len64 = chain->readable_len;
    uint64_t in_len64 = chain->writable_len;
    if(in_len64 == 0)
    {
        return hs_common_virtio_spi_complete_chain_locked(dev, chain, 0, false);
    }
    if(out_len64 < 32u || in_len64 > 0xffffffffULL || out_len64 > 0xffffffffULL)
    {
        return hs_common_virtio_spi_finish_bad_chain_locked(dev, chain,
                HS_COMMON_VIRTIO_SPI_TRANS_PARAM_ERR);
    }
    uint8_t hdr[32];
    hs_common_virtio_error_t err = hs_common_virtio_chain_read(chain,
            &dev->base.mem, 0, hdr, sizeof(hdr), NULL);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    hs_common_virtio_spi_transfer_head_cfg_t head;
    memset(&head, 0, sizeof(head));
    head.chip_select_id = hdr[0];
    head.bits_per_word = hdr[1];
    head.cs_change = hdr[2];
    head.tx_nbits = hdr[3];
    head.rx_nbits = hdr[4];
    head.reserved[0] = hdr[5];
    head.reserved[1] = hdr[6];
    head.reserved[2] = hdr[7];
    head.mode = hs_common_virtio_decode_u32(hdr + 8, false);
    head.freq = hs_common_virtio_decode_u32(hdr + 12, false);
    head.word_delay_ns = hs_common_virtio_decode_u32(hdr + 16, false);
    head.cs_setup_ns = hs_common_virtio_decode_u32(hdr + 20, false);
    head.cs_delay_hold_ns = hs_common_virtio_decode_u32(hdr + 24, false);
    head.cs_change_delay_inactive_ns = hs_common_virtio_decode_u32(hdr + 28, false);
    uint32_t out_len = (uint32_t)out_len64;
    uint32_t in_len = (uint32_t)in_len64;
    uint32_t tx_len = out_len > 32u ? out_len - 32u : 0u;
    uint32_t rx_len = in_len - 1u;
    bool full_duplex = tx_len > 0 && rx_len > 0;
    if(full_duplex && tx_len != rx_len)
    {
        return hs_common_virtio_spi_finish_bad_chain_locked(dev, chain,
                HS_COMMON_VIRTIO_SPI_TRANS_PARAM_ERR);
    }
    if(!hs_common_virtio_spi_validate_params(&dev->backend_copy.config, &head))
    {
        return hs_common_virtio_spi_finish_bad_chain_locked(dev, chain,
                HS_COMMON_VIRTIO_SPI_TRANS_PARAM_ERR);
    }
    uint64_t token = hs_common_virtio_spi_next_token(dev);
    hs_common_virtio_spi_ctx_clear(dev);
    hs_common_virtio_spi_req_ctx_t *ctx = &dev->active_ctx;
    ctx->chain = *chain;
    ctx->token = token;
    ctx->generation = dev->priv_generation;
    ctx->tx_len = tx_len;
    ctx->rx_len = rx_len;
    ctx->in_len = in_len;
    ctx->out_len = out_len;
    ctx->rx_written = 0;
    ctx->state = VIRTIO_SPI_STATE_SYNC_ACTIVE;
    ctx->result = HS_COMMON_VIRTIO_SPI_TRANS_ERR;
    ctx->is_read = rx_len > 0;
    ctx->is_write = tx_len > 0;
    ctx->full_duplex = full_duplex;
    ctx->has_write = 1;
    ctx->used_is_in_len = 1;
    ctx->done = 0;
    ctx->async_pending = 0;
    ctx->used_len = in_len;
    ctx->result_off = in_len - 1u;
    ctx->owner = dev;
    ctx->tx_buf.ctx = ctx;
    ctx->tx_buf.kind = 1;
    ctx->tx_buf.len = tx_len;
    ctx->tx_buf.read = hs_common_virtio_spi_tx_read;
    ctx->tx_buf.write = hs_common_virtio_spi_tx_write;
    ctx->rx_buf.ctx = ctx;
    ctx->rx_buf.kind = 2;
    ctx->rx_buf.len = rx_len;
    ctx->rx_buf.read = hs_common_virtio_spi_rx_read;
    ctx->rx_buf.write = hs_common_virtio_spi_rx_write;
    hs_common_virtio_spi_backend_result_t res = dev->backend_copy.transfer(
            dev, token, ctx, &head, &ctx->tx_buf, &ctx->rx_buf);
    if(res == HS_COMMON_VIRTIO_SPI_BACKEND_PENDING)
    {
        ctx->state = VIRTIO_SPI_STATE_WAIT;
        ctx->async_pending = 1;
        ctx->done = 0;
        return HS_COMMON_VIRTIO_OK;
    }
    ctx->result = (res == HS_COMMON_VIRTIO_SPI_BACKEND_OK) ?
            HS_COMMON_VIRTIO_SPI_TRANS_OK : HS_COMMON_VIRTIO_SPI_TRANS_ERR;
    ctx->done = 1;
    ctx->async_pending = 0;
    return hs_common_virtio_spi_finalize_active_locked(dev);
}

static hs_common_virtio_error_t hs_common_virtio_spi_process_locked(hs_common_virtio_spi_t *dev,
        bool active)
{
    if(dev->active_ctx.state == VIRTIO_SPI_STATE_WAIT && dev->active_ctx.done)
    {
        hs_common_virtio_error_t err = hs_common_virtio_spi_finalize_active_locked(dev);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
    }
    if(!active)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    if(dev->active_ctx.state == VIRTIO_SPI_STATE_WAIT)
    {
        return HS_COMMON_VIRTIO_OK;
    }
    hs_common_virtio_queue_t *q =
        hs_common_virtio_device_queue_get_locked(&dev->base, 0);
    if(q == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    while(dev->active_ctx.state == VIRTIO_SPI_STATE_IDLE)
    {
        hs_common_virtio_chain_t chain;
        hs_common_virtio_error_t err = hs_common_virtio_queue_pop_locked(q, &chain);
        if(err == HS_COMMON_VIRTIO_ERR_EMPTY || err == HS_COMMON_VIRTIO_ERR_STATE)
        {
            break;
        }
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        err = hs_common_virtio_spi_handle_chain_locked(dev, &chain);
        if(err != HS_COMMON_VIRTIO_OK)
        {
            return err;
        }
        if(dev->active_ctx.state != VIRTIO_SPI_STATE_IDLE)
        {
            break;
        }
    }
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_spi_get_features(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    (void)dev;
    if(out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
    hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_spi_validate_features(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    (void)dev;
    (void)guest;
    return HS_COMMON_VIRTIO_OK;
}

static uint32_t hs_common_virtio_spi_config_size_get(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return 32u;
}

static bool hs_common_virtio_spi_config_read(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL || buf == NULL || offset > 32u || len > 32u - offset)
    {
        return false;
    }
    uint8_t snap[32];
    memset(snap, 0, sizeof(snap));
    const hs_common_virtio_spi_config_t *cfg = &d->backend_copy.config;
    snap[0] = cfg->cs_max_number;
    snap[1] = cfg->cs_change_supported;
    snap[2] = cfg->tx_nbits_supported;
    snap[3] = cfg->rx_nbits_supported;
    hs_common_virtio_encode_u32(snap + 4, cfg->bits_per_word_mask, legacy_native);
    hs_common_virtio_encode_u32(snap + 8, cfg->mode_func_supported, legacy_native);
    hs_common_virtio_encode_u32(snap + 12, cfg->max_freq_hz, legacy_native);
    hs_common_virtio_encode_u32(snap + 16, cfg->max_word_delay_ns, legacy_native);
    hs_common_virtio_encode_u32(snap + 20, cfg->max_cs_setup_ns, legacy_native);
    hs_common_virtio_encode_u32(snap + 24, cfg->max_cs_hold_ns, legacy_native);
    hs_common_virtio_encode_u32(snap + 28, cfg->max_cs_inactive_ns, legacy_native);
    memcpy(buf, snap + offset, len);
    return true;
}

static bool hs_common_virtio_spi_config_write(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf,
        size_t len, bool legacy_native)
{
    (void)dev;
    (void)offset;
    (void)buf;
    (void)len;
    (void)legacy_native;
    return false;
}

static uint32_t hs_common_virtio_spi_queue_size_max_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? HS_COMMON_VIRTIO_SPI_REQUESTQ_SIZE_MAX : 0u;
}

static uint32_t hs_common_virtio_spi_queue_role_get(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev;
    return index == 0 ? 1u : 0u;
}

static hs_common_virtio_error_t hs_common_virtio_spi_queue_notify(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev;
    (void)notify;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    d->request_work_pending = 1;
    return HS_COMMON_VIRTIO_OK;
}

static hs_common_virtio_error_t hs_common_virtio_spi_queue_reset(hs_common_virtio_device_t *dev, uint32_t queue_index)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(queue_index != 0)
    {
        return HS_COMMON_VIRTIO_ERR_QUEUE;
    }
    if(d->active_ctx.token != 0 && d->active_ctx.state == VIRTIO_SPI_STATE_WAIT &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_spi_ctx_clear(d);
    d->priv_generation++;
    d->request_work_pending = 0;
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_spi_reset(hs_common_virtio_device_t *dev,
        bool legacy)
{
    (void)dev;
    (void)legacy;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 && d->active_ctx.state == VIRTIO_SPI_STATE_WAIT &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_spi_ctx_clear(d);
    d->priv_generation++;
    d->request_work_pending = 0;
}

static hs_common_virtio_error_t hs_common_virtio_spi_loop_internal(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL || dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool active = hs_common_virtio_device_can_process_locked(dev) &&
                  hs_common_virtio_device_config_update_allowed_locked(dev);
    return hs_common_virtio_spi_process_locked(d, active);
}

static hs_common_virtio_suspend_result_t hs_common_virtio_spi_suspend_ready(hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL)
    {
        return HS_COMMON_VIRTIO_SUSPEND_FAILED;
    }
    if(d->active_ctx.state != VIRTIO_SPI_STATE_IDLE)
    {
        return HS_COMMON_VIRTIO_SUSPEND_PENDING;
    }
    if(d->backend_copy.suspend != NULL)
    {
        return d->backend_copy.suspend(d, suspend);
    }
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}

static hs_common_virtio_error_t hs_common_virtio_spi_ops_init(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL || d->backend == NULL || d->backend->transfer == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    const hs_common_virtio_spi_config_t *cfg = &d->backend->config;
    if(cfg->cs_change_supported > 1 ||
       (cfg->tx_nbits_supported & ~0x07u) != 0 ||
       (cfg->rx_nbits_supported & ~0x07u) != 0 ||
       (cfg->mode_func_supported & ~0x7fu) != 0 ||
       (cfg->mode_func_supported & 0x3u) == 0 ||
       ((cfg->mode_func_supported >> 2) & 0x3u) == 0)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(&d->backend_copy, 0, sizeof(d->backend_copy));
    d->backend_copy = *d->backend;
    d->backend = &d->backend_copy;
    d->next_token = 0;
    d->priv_generation = 0;
    d->request_work_pending = 0;
    d->reserved_flags = 0;
    hs_common_virtio_spi_ctx_clear(d);
    return HS_COMMON_VIRTIO_OK;
}

static void hs_common_virtio_spi_ops_deinit(hs_common_virtio_device_t *dev)
{
    (void)dev;
    hs_common_virtio_spi_t *d = (hs_common_virtio_spi_t *)dev;
    if(d == NULL)
    {
        return;
    }
    if(d->active_ctx.token != 0 && d->active_ctx.state == VIRTIO_SPI_STATE_WAIT &&
       d->backend_copy.cancel != NULL)
    {
        d->backend_copy.cancel(d, d->active_ctx.token,
                &d->active_ctx);
    }
    hs_common_virtio_spi_ctx_clear(d);
    if(d->backend != NULL && d->backend->deinit != NULL)
    {
        d->backend->deinit(d);
    }
}

void hs_common_virtio_spi_complete_locked(hs_common_virtio_spi_t *dev, void *ctxp,
        uint64_t token, hs_common_virtio_spi_backend_result_t result)
{
    if(dev == NULL || ctxp != (void *)&dev->active_ctx || token == 0)
    {
        return;
    }
    hs_common_virtio_spi_req_ctx_t *ctx = &dev->active_ctx;
    if(token != ctx->token || ctx->generation != dev->priv_generation ||
       ctx->state != VIRTIO_SPI_STATE_WAIT || !ctx->async_pending || ctx->done)
    {
        return;
    }
    ctx->result = (result == HS_COMMON_VIRTIO_SPI_BACKEND_OK) ?
            HS_COMMON_VIRTIO_SPI_TRANS_OK : HS_COMMON_VIRTIO_SPI_TRANS_ERR;
    ctx->done = 1;
    ctx->async_pending = 0;
}

void hs_common_virtio_spi_complete(hs_common_virtio_spi_t *dev, void *ctx,
        uint64_t token, hs_common_virtio_spi_backend_result_t result)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    hs_common_virtio_spi_complete_locked(dev, ctx, token, result);
    hs_common_virtio_device_unlock(&dev->base);
    hs_common_virtio_device_irq_flush(&dev->base);
}

size_t hs_common_virtio_spi_get_size(void)
{
    return sizeof(hs_common_virtio_spi_t);
}

hs_common_virtio_error_t hs_common_virtio_spi_init(hs_common_virtio_spi_t *dev,
        const hs_common_virtio_spi_backend_t *backend,
        const hs_common_virtio_spi_runtime_t *runtime)
{
    if(dev == NULL || backend == NULL || runtime == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    memset(dev, 0, sizeof(*dev));
    dev->backend = backend;
    hs_common_virtio_device_ops_t *ops = &dev->ops;
    ops->device_id = (uint8_t)HS_COMMON_VIRTIO_DEVICE_ID_SPI;
    ops->vendor_id = HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID;
    ops->supported_versions = HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
            HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT;
    ops->config_size_max = 32;
    ops->queue_count_max = 1;
    ops->get_features = hs_common_virtio_spi_get_features;
    ops->validate_features = hs_common_virtio_spi_validate_features;
    ops->features_commit = NULL;
    ops->config_size_get = hs_common_virtio_spi_config_size_get;
    ops->config_read = hs_common_virtio_spi_config_read;
    ops->config_write = hs_common_virtio_spi_config_write;
    ops->queue_size_max_get = hs_common_virtio_spi_queue_size_max_get;
    ops->queue_role_get = hs_common_virtio_spi_queue_role_get;
    ops->get_shm_region = NULL;
    ops->queue_notify = hs_common_virtio_spi_queue_notify;
    ops->queue_reset = hs_common_virtio_spi_queue_reset;
    ops->suspend_ready = hs_common_virtio_spi_suspend_ready;
    ops->reset = hs_common_virtio_spi_reset;
    ops->loop = hs_common_virtio_spi_loop_internal;
    ops->init = hs_common_virtio_spi_ops_init;
    ops->deinit = hs_common_virtio_spi_ops_deinit;
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.ops = ops;
    cfg.usr = dev;
    cfg.mem = runtime->mem;
    cfg.lock = runtime->lock;
    cfg.irq = runtime->irq;
    cfg.irq_usr = runtime->irq_usr;
    cfg.transport_version = runtime->transport_version;
    hs_common_virtio_error_t err = hs_common_virtio_device_init(&dev->base, &cfg);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        return err;
    }
    err = hs_common_virtio_mmio_init(&dev->mmio, &dev->base, runtime->transport_version);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        hs_common_virtio_device_deinit(&dev->base);
        return err;
    }
    return HS_COMMON_VIRTIO_OK;
}

void hs_common_virtio_spi_deinit(hs_common_virtio_spi_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_mmio_deinit(&dev->mmio);
    hs_common_virtio_device_deinit(&dev->base);
}

hs_common_virtio_error_t hs_common_virtio_spi_loop(hs_common_virtio_spi_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    return hs_common_virtio_mmio_loop(&dev->mmio);
}
