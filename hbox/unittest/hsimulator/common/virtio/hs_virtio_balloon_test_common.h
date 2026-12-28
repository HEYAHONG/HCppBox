#ifndef __HS_VIRTIO_BALLOON_TEST_COMMON_H__
#define __HS_VIRTIO_BALLOON_TEST_COMMON_H__
#include "hs_virtio_device_test_common.h"

typedef struct hs_balloon_test_mock
{
    uint32_t inflate_calls;
    uint32_t deflate_calls;
    uint32_t inflate_pfns[32];
    uint32_t deflate_pfns[32];
    uint32_t fail_pfn;
    uint32_t inflate_fail_enabled;
    uint32_t stats_begin_calls;
    uint32_t stats_commit_calls;
    uint32_t stats_tag_calls;
    uint16_t stats_tags[32];
    uint64_t stats_vals[32];
    uint32_t stats_poll_result;
    uint32_t stats_poll_calls;
    uint32_t stats_reset_calls;
    uint32_t hint_calls;
    uint32_t hint_result;
    uint64_t last_hint_token;
    hs_common_virtio_balloon_page_ctx_t *last_hint_ctx;
    uint32_t last_hint_cmd;
    uint32_t last_hint_gen;
    hs_common_virtio_balloon_pages_t hint_pages;
    uint32_t hint_access_ok;
    uint32_t hint_access_fail;
    uint32_t report_calls;
    uint32_t report_result;
    uint32_t report_action;
    uint32_t report_access_ok;
    uint32_t report_access_fail;
    uint64_t last_report_token;
    hs_common_virtio_balloon_page_ctx_t *last_report_ctx;
    uint32_t last_report_gen;
    uint32_t last_report_poison_neg;
    uint32_t last_report_poison_val;
    hs_common_virtio_balloon_pages_t report_pages;
    uint32_t cancel_calls;
    uint64_t last_cancel_token;
    hs_common_virtio_balloon_page_ctx_t *last_cancel_ctx;
    uint32_t suspend_calls;
    uint32_t last_suspend_flag;
    uint32_t actual_changed_calls;
    uint32_t last_actual;
    uint32_t poison_changed_calls;
    uint32_t last_poison;
    uint32_t reset_calls;
    uint32_t deinit_calls;
    hs_common_virtio_suspend_result_t suspend_result;
} hs_balloon_test_mock_t;

static inline bool hs_balloon_mock_inflate_pfn(hs_common_virtio_balloon_t *dev, uint32_t pfn)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    if(m->inflate_calls < 32) m->inflate_pfns[m->inflate_calls] = pfn;
    m->inflate_calls++;
    if(m->inflate_fail_enabled && pfn == m->fail_pfn) return false;
    return true;
}

static inline bool hs_balloon_mock_deflate_pfn(hs_common_virtio_balloon_t *dev, uint32_t pfn)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    if(m->deflate_calls < 32) m->deflate_pfns[m->deflate_calls] = pfn;
    m->deflate_calls++;
    if(m->inflate_fail_enabled && pfn == m->fail_pfn) return false;
    return true;
}

static inline void hs_balloon_mock_stats_begin(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->stats_begin_calls++;
}

static inline void hs_balloon_mock_stats_tag(hs_common_virtio_balloon_t *dev, uint16_t tag, uint64_t val)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    if(m->stats_tag_calls < 32)
    {
        m->stats_tags[m->stats_tag_calls] = tag;
        m->stats_vals[m->stats_tag_calls] = val;
    }
    m->stats_tag_calls++;
}

static inline void hs_balloon_mock_stats_commit(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->stats_commit_calls++;
}

static inline bool hs_balloon_mock_stats_poll(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->stats_poll_calls++;
    return m->stats_poll_result != 0;
}

static inline void hs_balloon_mock_stats_reset(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->stats_reset_calls++;
}

static inline void hs_balloon_mock_pages_action(
        hs_balloon_test_mock_t *m, const hs_common_virtio_balloon_pages_t *pages,
        hs_common_virtio_balloon_page_ctx_t *ctx, uint64_t token, uint32_t gen,
        uint32_t action, bool poison_neg, uint32_t poison_val, uint32_t *ok,
        uint32_t *fail)
{
    (void)m;
    if(action == 0 || pages == NULL || pages->get == NULL || pages->write == NULL ||
       pages->count == 0)
    {
        return;
    }
    uint64_t gpa = 0;
    size_t len = 0;
    if(!pages->get(ctx, token, gen, 0, &gpa, &len) || len == 0)
    {
        (*fail)++;
        return;
    }
    size_t n = len < 4 ? len : 4;
    uint8_t data[4];
    for(size_t k = 0; k < n; k++)
    {
        if(action == 1)
        {
            data[k] = (uint8_t)(0x40 + k);
        }
        else if(action == 2)
        {
            data[k] = poison_neg ? (uint8_t)((poison_val >>
                    (8u * ((uint32_t)((gpa + k) & 3u)))) & 0xffu) : (uint8_t)(0x20 + k);
        }
        else
        {
            data[k] = 0x00;
        }
    }
    if(pages->write(ctx, token, gen, 0, 0, data, n))
    {
        (*ok)++;
    }
    else
    {
        (*fail)++;
    }
}

static inline hs_common_virtio_balloon_backend_result_t hs_balloon_mock_hint(
        hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx, uint32_t cmd_id,
        const hs_common_virtio_balloon_pages_t *pages)
{
    hs_common_virtio_balloon_page_ctx_t *pctx =
            (hs_common_virtio_balloon_page_ctx_t *)ctx;
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->hint_calls++;
    m->last_hint_token = token;
    m->last_hint_ctx = pctx;
    m->last_hint_cmd = cmd_id;
    m->last_hint_gen = pctx->generation;
    if(pages != NULL) m->hint_pages = *pages;
    hs_balloon_mock_pages_action(m, pages, pctx, token, m->last_hint_gen,
            m->hint_result == 3 ? 1u : 0u, false, 0,
            &m->hint_access_ok, &m->hint_access_fail);
    if(m->hint_result == 2) return HS_COMMON_VIRTIO_BALLOON_BACKEND_PENDING;
    if(m->hint_result == 1) return HS_COMMON_VIRTIO_BALLOON_BACKEND_ERROR;
    return HS_COMMON_VIRTIO_BALLOON_BACKEND_OK;
}

static inline hs_common_virtio_balloon_backend_result_t hs_balloon_mock_report(
        hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx,
        const hs_common_virtio_balloon_pages_t *pages, bool poison_negotiated,
        uint32_t poison_val)
{
    hs_common_virtio_balloon_page_ctx_t *pctx =
            (hs_common_virtio_balloon_page_ctx_t *)ctx;
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->report_calls++;
    m->last_report_token = token;
    m->last_report_ctx = pctx;
    m->last_report_gen = pctx->generation;
    m->last_report_poison_neg = poison_negotiated ? 1u : 0u;
    m->last_report_poison_val = poison_val;
    if(pages != NULL) m->report_pages = *pages;
    hs_balloon_mock_pages_action(m, pages, pctx, token, m->last_report_gen,
            m->report_action, poison_negotiated, poison_val,
            &m->report_access_ok, &m->report_access_fail);
    if(m->report_result == 2) return HS_COMMON_VIRTIO_BALLOON_BACKEND_PENDING;
    if(m->report_result == 1) return HS_COMMON_VIRTIO_BALLOON_BACKEND_ERROR;
    return HS_COMMON_VIRTIO_BALLOON_BACKEND_OK;
}

static inline void hs_balloon_mock_cancel(hs_common_virtio_balloon_t *dev, uint64_t token, void *ctx)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->cancel_calls++;
    m->last_cancel_token = token;
    m->last_cancel_ctx = (hs_common_virtio_balloon_page_ctx_t *)ctx;
}

static inline void hs_balloon_mock_actual_changed(hs_common_virtio_balloon_t *dev, uint32_t actual)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->actual_changed_calls++;
    m->last_actual = actual;
}

static inline void hs_balloon_mock_poison_changed(hs_common_virtio_balloon_t *dev, uint32_t poison_val)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->poison_changed_calls++;
    m->last_poison = poison_val;
}

static inline hs_common_virtio_suspend_result_t hs_balloon_mock_suspend(hs_common_virtio_balloon_t *dev,
        bool suspend)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->suspend_calls++;
    m->last_suspend_flag = suspend ? 1u : 0u;
    return m->suspend_result;
}

static inline void hs_balloon_mock_reset(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->reset_calls++;
}

static inline void hs_balloon_mock_deinit(hs_common_virtio_balloon_t *dev)
{
    hs_balloon_test_mock_t *m = (hs_balloon_test_mock_t *)dev->backend_copy.usr;
    m->deinit_calls++;
}

static inline hs_common_virtio_error_t hs_balloon_setup(
        hs_common_virtio_balloon_t *dev, hs_vt_env_t *env,
        hs_balloon_test_mock_t *mock, hs_common_virtio_balloon_backend_t *backend,
        uint32_t version, uint32_t caps, bool require_must_tell,
        bool reporting_requires_poison)
{
    hs_vt_env_init(env);
    memset(mock, 0, sizeof(*mock));
    mock->suspend_result = HS_COMMON_VIRTIO_SUSPEND_READY;
    hs_common_virtio_balloon_backend_init(backend);
    hs_common_virtio_balloon_backend_set_usr(backend, mock);
    hs_common_virtio_balloon_backend_set_policy(backend, caps,
            require_must_tell, reporting_requires_poison);
    hs_common_virtio_balloon_backend_set_page_callbacks(backend,
            hs_balloon_mock_inflate_pfn, hs_balloon_mock_deflate_pfn);
    hs_common_virtio_balloon_backend_set_stats_callbacks(backend,
            hs_balloon_mock_stats_begin, hs_balloon_mock_stats_tag,
            hs_balloon_mock_stats_commit, hs_balloon_mock_stats_poll,
            hs_balloon_mock_stats_reset);
    hs_common_virtio_balloon_backend_set_request_callbacks(backend,
            hs_balloon_mock_hint, hs_balloon_mock_report, hs_balloon_mock_cancel);
    hs_common_virtio_balloon_backend_set_config_callbacks(backend,
            hs_balloon_mock_actual_changed, hs_balloon_mock_poison_changed);
    hs_common_virtio_balloon_backend_set_lifecycle(backend,
            hs_balloon_mock_suspend, hs_balloon_mock_reset,
            hs_balloon_mock_deinit);
    hs_common_virtio_balloon_runtime_t rt;
    hs_common_virtio_balloon_runtime_init(&rt);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env->mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env->lock);
    hs_common_virtio_balloon_runtime_set_io(&rt, &mem, &lock,
            hs_virtio_test_irq_cb, &env->irq);
    hs_common_virtio_balloon_runtime_set_transport_version(&rt, version);
    return hs_common_virtio_balloon_init(dev, backend, &rt);
}

#endif // __HS_VIRTIO_BALLOON_TEST_COMMON_H__
