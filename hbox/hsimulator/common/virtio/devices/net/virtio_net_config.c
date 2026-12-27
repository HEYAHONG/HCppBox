/***************************************************************
 * Name:      virtio_net_config.c
 * Purpose:   实现virtio-net配置、特性与配置事件
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-26
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#include "virtio_net_internal.h"
#include <string.h>

#define VIRTIO_NET_CONFIG_MAX 28u

bool virtio_net_neg_locked(const hs_common_virtio_net_t *dev, uint32_t bit)
{
    return hs_common_virtio_device_feature_negotiated_locked(&dev->base, bit);
}

bool virtio_net_host_has_cb(const hs_common_virtio_net_t *dev, uint32_t bit)
{
    const hs_common_virtio_features_t *host =
            hs_common_virtio_device_host_features_get_locked(&dev->base);
    return host != NULL && hs_common_virtio_feature_test(host, bit);
}

static bool hs_common_virtio_net_feature_cap_ok(const hs_common_virtio_net_t *dev, uint32_t bit)
{
    uint64_t caps = dev->backend_copy.caps[0];
    switch(bit)
    {
    case HS_COMMON_VIRTIO_NET_F_CSUM:
        return (caps & HS_COMMON_VIRTIO_NET_CAP_TX_CSUM) != 0;
    case HS_COMMON_VIRTIO_NET_F_GUEST_CSUM:
        return (caps & HS_COMMON_VIRTIO_NET_CAP_RX_CSUM) != 0;
    case HS_COMMON_VIRTIO_NET_F_GUEST_TSO4:
    case HS_COMMON_VIRTIO_NET_F_GUEST_TSO6:
    case HS_COMMON_VIRTIO_NET_F_GUEST_ECN:
    case HS_COMMON_VIRTIO_NET_F_GUEST_UFO:
    case HS_COMMON_VIRTIO_NET_F_GUEST_USO4:
    case HS_COMMON_VIRTIO_NET_F_GUEST_USO6:
    case HS_COMMON_VIRTIO_NET_F_RSC_EXT:
        return (caps & HS_COMMON_VIRTIO_NET_CAP_RX_GSO) != 0;
    case HS_COMMON_VIRTIO_NET_F_HOST_TSO4:
    case HS_COMMON_VIRTIO_NET_F_HOST_TSO6:
    case HS_COMMON_VIRTIO_NET_F_HOST_ECN:
    case HS_COMMON_VIRTIO_NET_F_HOST_UFO:
    case HS_COMMON_VIRTIO_NET_F_HOST_USO:
        return (caps & HS_COMMON_VIRTIO_NET_CAP_TX_GSO) != 0;
    case HS_COMMON_VIRTIO_NET_F_HASH_REPORT:
    case HS_COMMON_VIRTIO_NET_F_RSS:
        return (caps & HS_COMMON_VIRTIO_NET_CAP_RX_HASH) != 0;
    case HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL:
        return (caps & (HS_COMMON_VIRTIO_NET_CAP_RX_HASH |
                HS_COMMON_VIRTIO_NET_CAP_HASH_TUNNEL)) ==
                (HS_COMMON_VIRTIO_NET_CAP_RX_HASH |
                 HS_COMMON_VIRTIO_NET_CAP_HASH_TUNNEL);
    case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO:
    case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM:
        return (caps & (HS_COMMON_VIRTIO_NET_CAP_RX_GSO |
                HS_COMMON_VIRTIO_NET_CAP_RX_TUNNEL_GSO)) ==
                (HS_COMMON_VIRTIO_NET_CAP_RX_GSO |
                 HS_COMMON_VIRTIO_NET_CAP_RX_TUNNEL_GSO);
    case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO:
    case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM:
        return (caps & (HS_COMMON_VIRTIO_NET_CAP_TX_GSO |
                HS_COMMON_VIRTIO_NET_CAP_TX_TUNNEL_GSO)) ==
                (HS_COMMON_VIRTIO_NET_CAP_TX_GSO |
                 HS_COMMON_VIRTIO_NET_CAP_TX_TUNNEL_GSO);
    default:
        return true;
    }
}

static bool hs_common_virtio_net_feature_model_supported(uint32_t bit)
{
    switch(bit)
    {
    case HS_COMMON_VIRTIO_NET_F_CSUM:
    case HS_COMMON_VIRTIO_NET_F_GUEST_CSUM:
    case HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS:
    case HS_COMMON_VIRTIO_NET_F_MTU:
    case HS_COMMON_VIRTIO_NET_F_MAC:
    case HS_COMMON_VIRTIO_NET_F_GUEST_TSO4:
    case HS_COMMON_VIRTIO_NET_F_GUEST_TSO6:
    case HS_COMMON_VIRTIO_NET_F_GUEST_ECN:
    case HS_COMMON_VIRTIO_NET_F_GUEST_UFO:
    case HS_COMMON_VIRTIO_NET_F_HOST_TSO4:
    case HS_COMMON_VIRTIO_NET_F_HOST_TSO6:
    case HS_COMMON_VIRTIO_NET_F_HOST_ECN:
    case HS_COMMON_VIRTIO_NET_F_HOST_UFO:
    case HS_COMMON_VIRTIO_NET_F_MRG_RXBUF:
    case HS_COMMON_VIRTIO_NET_F_STATUS:
    case HS_COMMON_VIRTIO_NET_F_CTRL_VQ:
    case HS_COMMON_VIRTIO_NET_F_CTRL_RX:
    case HS_COMMON_VIRTIO_NET_F_CTRL_VLAN:
    case HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA:
    case HS_COMMON_VIRTIO_NET_F_GUEST_ANNOUNCE:
    case HS_COMMON_VIRTIO_NET_F_MQ:
    case HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR:
    case HS_COMMON_VIRTIO_NET_F_DEVICE_STATS:
    case HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL:
    case HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL:
    case HS_COMMON_VIRTIO_NET_F_NOTF_COAL:
    case HS_COMMON_VIRTIO_NET_F_GUEST_USO4:
    case HS_COMMON_VIRTIO_NET_F_GUEST_USO6:
    case HS_COMMON_VIRTIO_NET_F_HOST_USO:
    case HS_COMMON_VIRTIO_NET_F_HASH_REPORT:
    case HS_COMMON_VIRTIO_NET_F_GUEST_HDRLEN:
    case HS_COMMON_VIRTIO_NET_F_RSS:
    case HS_COMMON_VIRTIO_NET_F_RSC_EXT:
    case HS_COMMON_VIRTIO_NET_F_STANDBY:
    case HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX:
    case HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT:
    case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO:
    case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM:
    case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO:
    case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM:
    case HS_COMMON_VIRTIO_NET_F_OUT_NET_HEADER:
        return true;
    default:
        return false;
    }
}

hs_common_virtio_error_t virtio_net_get_features_cb(hs_common_virtio_device_t *dev, hs_common_virtio_features_t *out)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || dev == NULL || out == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    hs_common_virtio_features_zero(out);
    bool legacy = hs_common_virtio_device_is_legacy_locked(dev);
    hs_common_virtio_features_t req = self->params.requested_features;
    for(uint32_t bit = 0; bit < 24u; bit++)
    {
        if(!hs_common_virtio_feature_test(&req, bit) ||
           !hs_common_virtio_net_feature_model_supported(bit) ||
           !hs_common_virtio_net_feature_cap_ok(self, bit))
        {
            continue;
        }
        if(bit == HS_COMMON_VIRTIO_NET_F_STANDBY && !self->params.standby)
        {
            continue;
        }
        hs_common_virtio_feature_set(out, bit);
    }
    if(!legacy)
    {
        for(uint32_t bit = 50u; bit < 71u; bit++)
        {
            if(!hs_common_virtio_feature_test(&req, bit) ||
               !hs_common_virtio_net_feature_model_supported(bit) ||
               !hs_common_virtio_net_feature_cap_ok(self, bit))
            {
                continue;
            }
            if(bit == HS_COMMON_VIRTIO_NET_F_STANDBY && !self->params.standby)
            {
                continue;
            }
            hs_common_virtio_feature_set(out, bit);
        }
    }
    bool changed = true;
    while(changed)
    {
        changed = false;
        const uint32_t bits[] = {
            HS_COMMON_VIRTIO_NET_F_HOST_TSO4, HS_COMMON_VIRTIO_NET_F_HOST_TSO6,
            HS_COMMON_VIRTIO_NET_F_HOST_ECN, HS_COMMON_VIRTIO_NET_F_HOST_UFO,
            HS_COMMON_VIRTIO_NET_F_HOST_USO, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO,
            HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM,
            HS_COMMON_VIRTIO_NET_F_GUEST_TSO4, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6,
            HS_COMMON_VIRTIO_NET_F_GUEST_ECN, HS_COMMON_VIRTIO_NET_F_GUEST_UFO,
            HS_COMMON_VIRTIO_NET_F_GUEST_USO4, HS_COMMON_VIRTIO_NET_F_GUEST_USO6,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO,
            HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM,
            HS_COMMON_VIRTIO_NET_F_RSC_EXT, HS_COMMON_VIRTIO_NET_F_RSS,
            HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT, HS_COMMON_VIRTIO_NET_F_HASH_REPORT,
            HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL, HS_COMMON_VIRTIO_NET_F_CTRL_RX,
            HS_COMMON_VIRTIO_NET_F_CTRL_VLAN, HS_COMMON_VIRTIO_NET_F_CTRL_RX_EXTRA,
            HS_COMMON_VIRTIO_NET_F_GUEST_ANNOUNCE, HS_COMMON_VIRTIO_NET_F_MQ,
            HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR, HS_COMMON_VIRTIO_NET_F_DEVICE_STATS,
            HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL, HS_COMMON_VIRTIO_NET_F_NOTF_COAL,
            HS_COMMON_VIRTIO_NET_F_CTRL_GUEST_OFFLOADS
        };
        for(size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++)
        {
            uint32_t bit = bits[i];
            if(!hs_common_virtio_feature_test(out, bit))
            {
                continue;
            }
            bool ok = true;
            switch(bit)
            {
            case HS_COMMON_VIRTIO_NET_F_HOST_TSO4:
            case HS_COMMON_VIRTIO_NET_F_HOST_TSO6:
            case HS_COMMON_VIRTIO_NET_F_HOST_USO:
            case HS_COMMON_VIRTIO_NET_F_HOST_UFO:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_CSUM);
                break;
            case HS_COMMON_VIRTIO_NET_F_HOST_ECN:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) ||
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO6);
                break;
            case HS_COMMON_VIRTIO_NET_F_GUEST_TSO4:
            case HS_COMMON_VIRTIO_NET_F_GUEST_TSO6:
            case HS_COMMON_VIRTIO_NET_F_GUEST_USO4:
            case HS_COMMON_VIRTIO_NET_F_GUEST_USO6:
            case HS_COMMON_VIRTIO_NET_F_GUEST_UFO:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM);
                break;
            case HS_COMMON_VIRTIO_NET_F_GUEST_ECN:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4) ||
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6);
                break;
            case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_USO4) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_GUEST_USO6);
                break;
            case HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM:
                ok = hs_common_virtio_feature_test(out,
                        HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO);
                break;
            case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO6) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_USO);
                break;
            case HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM:
                ok = hs_common_virtio_feature_test(out,
                        HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO);
                break;
            case HS_COMMON_VIRTIO_NET_F_RSC_EXT:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) ||
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HOST_TSO6);
                break;
            case HS_COMMON_VIRTIO_NET_F_RSS:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_CTRL_VQ);
                break;
            case HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_CTRL_VQ) &&
                     hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_RSS);
                break;
            case HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_CTRL_VQ) &&
                     (hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_RSS) ||
                      hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_HASH_REPORT));
                break;
            default:
                ok = hs_common_virtio_feature_test(out, HS_COMMON_VIRTIO_NET_F_CTRL_VQ);
                break;
            }
            if(!ok)
            {
                hs_common_virtio_feature_clear(out, bit);
                changed = true;
            }
        }
    }
    if(legacy)
    {
        for(uint32_t i = 1; i < HS_COMMON_VIRTIO_FEATURE_WORDS; i++)
        {
            out->word[i] = 0;
        }
        for(uint32_t bit = 32u; bit < HS_COMMON_VIRTIO_FEATURE_BITS; bit++)
        {
            hs_common_virtio_feature_clear(out, bit);
        }
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
    }
    else
    {
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_INDIRECT_DESC);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_EVENT_IDX);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_PACKED);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_IN_ORDER);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_NOTIFICATION_DATA);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_RING_RESET);
        hs_common_virtio_feature_set(out, HS_COMMON_VIRTIO_F_SUSPEND);
    }
    return HS_COMMON_VIRTIO_OK;
}

static bool hs_common_virtio_net_req_host_feature(const hs_common_virtio_features_t *f, uint32_t bit)
{
    return hs_common_virtio_feature_test(f, bit);
}

hs_common_virtio_error_t virtio_net_validate_features_cb(hs_common_virtio_device_t *dev, const hs_common_virtio_features_t *guest)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    (void)dev;
    if(self == NULL || guest == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    bool csum = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_CSUM);
    bool g_csum = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM);
    bool tso4 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_TSO4);
    bool tso6 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_TSO6);
    bool uso = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_USO);
    bool ctrl = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_CTRL_VQ);
    bool guest_tso4 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4);
    bool guest_tso6 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6);
    bool guest_uso4 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_USO4);
    bool guest_uso6 = hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_USO6);
    if((hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_TSO4) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_TSO6) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_UFO) ||
        uso) && !csum)
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_ECN) && !(tso4 || tso6))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if((hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_UFO) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_USO4) ||
        hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_USO6)) && !g_csum)
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_ECN) &&
       !(guest_tso4 || guest_tso6))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO) &&
       !(guest_tso4 && guest_tso6 && guest_uso4 && guest_uso6))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM) &&
       !hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO) &&
       !(tso4 && tso6 && uso))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO_CSUM) &&
       !hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HOST_UDP_TUNNEL_GSO))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    const uint32_t ctrl_dep[] = {
        HS_COMMON_VIRTIO_NET_F_CTRL_RX, HS_COMMON_VIRTIO_NET_F_CTRL_VLAN,
        HS_COMMON_VIRTIO_NET_F_GUEST_ANNOUNCE, HS_COMMON_VIRTIO_NET_F_MQ,
        HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR, HS_COMMON_VIRTIO_NET_F_NOTF_COAL,
        HS_COMMON_VIRTIO_NET_F_VQ_NOTF_COAL, HS_COMMON_VIRTIO_NET_F_RSS
    };
    for(size_t i = 0; i < sizeof(ctrl_dep) / sizeof(ctrl_dep[0]); i++)
    {
        if(hs_common_virtio_net_req_host_feature(guest, ctrl_dep[i]) && !ctrl)
        {
            return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
        }
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL) &&
       !(ctrl && (hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_RSS) ||
                  hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_HASH_REPORT))))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_RSS_CONTEXT) &&
       !(ctrl && hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_RSS)))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    if(hs_common_virtio_net_req_host_feature(guest, HS_COMMON_VIRTIO_NET_F_RSC_EXT) && !(tso4 || tso6))
    {
        return HS_COMMON_VIRTIO_ERR_BAD_FEATURES;
    }
    return HS_COMMON_VIRTIO_OK;
}

static uint64_t hs_common_virtio_net_guest_offload_map_locked(hs_common_virtio_net_t *dev)
{
    uint64_t m = 0;
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_CSUM))
    {
        m |= (1ULL << 1);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO4))
    {
        m |= (1ULL << 7);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_TSO6))
    {
        m |= (1ULL << 8);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_ECN))
    {
        m |= (1ULL << 9);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UFO))
    {
        m |= (1ULL << 10);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO4))
    {
        m |= (1ULL << 54);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_USO6))
    {
        m |= (1ULL << 55);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO))
    {
        m |= (1ULL << 46);
    }
    if(virtio_net_neg_locked(dev, HS_COMMON_VIRTIO_NET_F_GUEST_UDP_TUNNEL_GSO_CSUM))
    {
        m |= (1ULL << 47);
    }
    return m;
}

void virtio_net_features_commit_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    (void)dev;
    (void)legacy;
    if(self == NULL)
    {
        return;
    }
    self->guest_offloads = hs_common_virtio_net_guest_offload_map_locked(self);
    hs_common_virtio_device_queues_refresh_locked(&self->base);
}

uint32_t virtio_net_config_size_cb(hs_common_virtio_device_t *dev)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || dev == NULL)
    {
        return 0;
    }
    uint32_t size = 6;
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_STATUS))
    {
        if(size < 8) size = 8;
    }
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_MQ) ||
       virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        if(size < 10) size = 10;
    }
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_MTU))
    {
        if(size < 12) size = 12;
    }
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX))
    {
        if(size < 17) size = 17;
    }
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_RSS) ||
       virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_HASH_REPORT))
    {
        if(size < 24) size = 24;
    }
    if(virtio_net_host_has_cb(self, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL))
    {
        if(size < 28) size = 28;
    }
    return size;
}

static void hs_common_virtio_net_build_config_image_locked(hs_common_virtio_net_t *dev,
        uint8_t image[VIRTIO_NET_CONFIG_MAX], bool legacy_native)
{
    memset(image, 0, VIRTIO_NET_CONFIG_MAX);
    memcpy(image, dev->mac, 6);
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_STATUS))
    {
        uint16_t v = (dev->link_up ? 1u : 0u) | (dev->announce ? 2u : 0u);
        hs_common_virtio_encode_u16(image + 6, v, legacy_native);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_MQ) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_RSS))
    {
        hs_common_virtio_encode_u16(image + 8, dev->params.max_virtqueue_pairs,
                legacy_native);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_MTU))
    {
        hs_common_virtio_encode_u16(image + 10, dev->mtu, legacy_native);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_SPEED_DUPLEX))
    {
        hs_common_virtio_encode_u32(image + 12, dev->speed, legacy_native);
        image[16] = dev->duplex;
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_RSS) ||
       virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_HASH_REPORT))
    {
        image[17] = dev->params.rss_max_key_size;
        if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_RSS))
        {
            hs_common_virtio_encode_u16(image + 18,
                    dev->params.rss_max_indirection_table_length, legacy_native);
        }
        hs_common_virtio_encode_u32(image + 20, dev->params.supported_hash_types,
                legacy_native);
    }
    if(virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_HASH_TUNNEL))
    {
        hs_common_virtio_encode_u32(image + 24, dev->params.supported_tunnel_types,
                legacy_native);
    }
}

bool virtio_net_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset, uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    if(self == NULL || buf == NULL || len == 0)
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > VIRTIO_NET_CONFIG_MAX)
    {
        return false;
    }
    uint8_t image[VIRTIO_NET_CONFIG_MAX];
    hs_common_virtio_net_build_config_image_locked(self, image, legacy_native);
    memcpy(buf, image + offset, len);
    return true;
}

static bool hs_common_virtio_net_commit_legacy_mac_locked(hs_common_virtio_net_t *dev)
{
    uint8_t old[6];
    memcpy(old, dev->mac, 6);
    memcpy(dev->mac, dev->mac_shadow, 6);
    hs_common_virtio_error_t err =
            hs_common_virtio_device_config_generation_bump_locked(&dev->base);
    if(err != HS_COMMON_VIRTIO_OK)
    {
        memcpy(dev->mac, old, 6);
        dev->mac_shadow_mask = 0;
        return false;
    }
    dev->mac_shadow_mask = 0;
    if(dev->backend_copy.mac_changed != NULL)
    {
        dev->backend_copy.mac_changed(dev, dev->mac);
    }
    return true;
}

bool virtio_net_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset, const uint8_t *buf, size_t len,
        bool legacy_native)
{
    hs_common_virtio_net_t *self = (hs_common_virtio_net_t *)dev;
    (void)legacy_native;
    if(self == NULL || buf == NULL || len == 0)
    {
        return false;
    }
    if((uint64_t)offset + (uint64_t)len > VIRTIO_NET_CONFIG_MAX)
    {
        return false;
    }
    bool legacy = hs_common_virtio_device_is_legacy_locked(&self->base) &&
                  !virtio_net_neg_locked(self,
                          HS_COMMON_VIRTIO_NET_F_CTRL_MAC_ADDR);
    if(!legacy)
    {
        return true;
    }
    bool touched = false;
    for(size_t i = 0; i < len; i++)
    {
        uint64_t pos = (uint64_t)offset + (uint64_t)i;
        if(pos < 6u)
        {
            self->mac_shadow[pos] = buf[i];
            self->mac_shadow_mask |= (1u << pos);
            touched = true;
        }
    }
    if(touched && self->mac_shadow_mask == 0x3fu)
    {
        return hs_common_virtio_net_commit_legacy_mac_locked(self);
    }
    return true;
}

void virtio_net_update_mac_locked(hs_common_virtio_net_t *dev, const uint8_t mac[6],
        bool notify_backend)
{
    if(dev == NULL || mac == NULL)
    {
        return;
    }
    if(memcmp(dev->mac, mac, 6) == 0)
    {
        return;
    }
    uint8_t old[6];
    memcpy(old, dev->mac, 6);
    memcpy(dev->mac, mac, 6);
    if(hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
           HS_COMMON_VIRTIO_OK)
        {
            memcpy(dev->mac, old, 6);
            memcpy(dev->pending_mac, mac, 6);
            dev->pending_mac_valid = 1;
            return;
        }
        if(notify_backend && dev->backend_copy.mac_changed != NULL)
        {
            dev->backend_copy.mac_changed(dev, dev->mac);
        }
        return;
    }
    memcpy(dev->pending_mac, mac, 6);
    dev->pending_mac_valid = 1;
}

hs_common_virtio_error_t virtio_net_pending_events_apply_locked(hs_common_virtio_net_t *dev)
{
    if(dev == NULL)
    {
        return HS_COMMON_VIRTIO_ERR_INVALID_ARG;
    }
    if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base) ||
       !hs_common_virtio_device_can_process_locked(&dev->base))
    {
        return HS_COMMON_VIRTIO_ERR_STATE;
    }
    if(dev->pending_link_valid)
    {
        uint8_t nv = dev->pending_link_up ? 1u : 0u;
        if(dev->link_up != nv)
        {
            uint8_t old = dev->link_up ? 1u : 0u;
            dev->link_up = nv;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->link_up = old;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_link_valid = 0;
        dev->pending_link_up = 0;
    }
    if(dev->pending_announce_valid)
    {
        if(!dev->announce)
        {
            dev->announce = 1;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->announce = 0;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_announce_valid = 0;
    }
    if(dev->pending_mac_valid)
    {
        if(memcmp(dev->mac, dev->pending_mac, 6) != 0)
        {
            uint8_t old[6];
            memcpy(old, dev->mac, 6);
            memcpy(dev->mac, dev->pending_mac, 6);
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                memcpy(dev->mac, old, 6);
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_mac_valid = 0;
    }
    if(dev->pending_speed_valid)
    {
        uint32_t ns = dev->pending_speed;
        uint8_t nd = dev->pending_duplex;
        if(dev->speed != ns || dev->duplex != nd)
        {
            uint32_t old_s = dev->speed;
            uint8_t old_d = dev->duplex;
            dev->speed = ns;
            dev->duplex = nd;
            if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
               HS_COMMON_VIRTIO_OK)
            {
                dev->speed = old_s;
                dev->duplex = old_d;
                return HS_COMMON_VIRTIO_ERR_STATE;
            }
        }
        dev->pending_speed_valid = 0;
    }
    return HS_COMMON_VIRTIO_OK;
}

void virtio_net_apply_config_change_locked(hs_common_virtio_net_t *dev)
{
    if(dev != NULL)
    {
        (void)virtio_net_pending_events_apply_locked(dev);
    }
}

static bool hs_common_virtio_net_speed_valid(uint32_t speed)
{
    return speed <= 0x7fffffffu || speed == 0xffffffffu;
}

static bool hs_common_virtio_net_duplex_valid(uint8_t duplex)
{
    return duplex == 0u || duplex == 1u || duplex == 0xffu;
}

void hs_common_virtio_net_rx_event(hs_common_virtio_net_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    dev->rx_poll_wanted = 1;
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

bool hs_common_virtio_net_link_event(hs_common_virtio_net_t *dev, bool up)
{
    if(dev == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    uint8_t nv = up ? 1u : 0u;
    bool ok = true;
    if(dev->link_up == nv)
    {
        dev->pending_link_valid = 0;
        dev->pending_link_up = 0;
    }
    else if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_link_valid = 1;
        dev->pending_link_up = nv;
    }
    else
    {
        uint8_t old = dev->link_up ? 1u : 0u;
        dev->link_up = nv;
        if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
           HS_COMMON_VIRTIO_OK)
        {
            dev->link_up = old;
            dev->pending_link_valid = 1;
            dev->pending_link_up = nv;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

void hs_common_virtio_net_announce_event(hs_common_virtio_net_t *dev)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    if(dev->announce)
    {
        dev->pending_announce_valid = 0;
    }
    else if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_announce_valid = 1;
    }
    else
    {
        dev->announce = 1;
        if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
           HS_COMMON_VIRTIO_OK)
        {
            dev->announce = 0;
            dev->pending_announce_valid = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}

bool hs_common_virtio_net_mac_event(hs_common_virtio_net_t *dev, const uint8_t mac[6])
{
    if(dev == NULL || mac == NULL)
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    bool ok = false;
    bool all0 = true;
    bool allf = true;
    for(uint32_t i = 0; i < 6; i++)
    {
        if(mac[i] != 0) all0 = false;
        if(mac[i] != 0xff) allf = false;
    }
    if(!virtio_net_host_has_cb(dev, HS_COMMON_VIRTIO_NET_F_MAC) || all0 || allf)
    {
        hs_common_virtio_device_unlock_and_flush(&dev->base);
        return false;
    }
    ok = true;
    if(memcmp(dev->mac, mac, 6) == 0)
    {
        dev->pending_mac_valid = 0;
    }
    else if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        memcpy(dev->pending_mac, mac, 6);
        dev->pending_mac_valid = 1;
    }
    else
    {
        virtio_net_update_mac_locked(dev, mac, false);
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return ok;
}

bool hs_common_virtio_net_speed_duplex_event(hs_common_virtio_net_t *dev,
        uint32_t speed, uint8_t duplex)
{
    if(dev == NULL || !hs_common_virtio_net_speed_valid(speed) || !hs_common_virtio_net_duplex_valid(duplex))
    {
        return false;
    }
    hs_common_virtio_device_lock(&dev->base);
    if(dev->speed == speed && dev->duplex == duplex)
    {
        dev->pending_speed_valid = 0;
    }
    else if(!hs_common_virtio_device_config_update_allowed_locked(&dev->base))
    {
        dev->pending_speed = speed;
        dev->pending_duplex = duplex;
        dev->pending_speed_valid = 1;
    }
    else
    {
        uint32_t old_s = dev->speed;
        uint8_t old_d = dev->duplex;
        dev->speed = speed;
        dev->duplex = duplex;
        if(hs_common_virtio_device_config_changed_locked(&dev->base, true) !=
           HS_COMMON_VIRTIO_OK)
        {
            dev->speed = old_s;
            dev->duplex = old_d;
            dev->pending_speed = speed;
            dev->pending_duplex = duplex;
            dev->pending_speed_valid = 1;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
    return true;
}

void hs_common_virtio_net_speed_drop_event(hs_common_virtio_net_t *dev,
        uint32_t qidx, bool is_rx, uint64_t packets, uint64_t bytes)
{
    if(dev == NULL)
    {
        return;
    }
    hs_common_virtio_device_lock(&dev->base);
    if(qidx < HS_COMMON_VIRTIO_NET_MAX_QUEUES)
    {
        if(is_rx)
        {
            dev->qstate[qidx].rx_packets_allowance_exceeded += packets;
            dev->qstate[qidx].rx_bytes_allowance_exceeded += bytes;
        }
        else
        {
            dev->qstate[qidx].tx_packets_allowance_exceeded += packets;
            dev->qstate[qidx].tx_bytes_allowance_exceeded += bytes;
        }
    }
    hs_common_virtio_device_unlock_and_flush(&dev->base);
}
