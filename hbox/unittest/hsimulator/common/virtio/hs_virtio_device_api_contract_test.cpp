#include "hs_virtio_test_common.h"

typedef hs_common_virtio_error_t (*dev_init_fn_t)(hs_common_virtio_device_t *,
        const hs_common_virtio_device_config_t *);
typedef void (*dev_deinit_fn_t)(hs_common_virtio_device_t *);
typedef hs_common_virtio_error_t (*dev_status_write_fn_t)(hs_common_virtio_device_t *, uint8_t);
typedef hs_common_virtio_error_t (*dev_cfg_read_fn_t)(hs_common_virtio_device_t *, uint32_t,
        uint8_t *, size_t, bool);
typedef hs_common_virtio_error_t (*q_pop_fn_t)(hs_common_virtio_queue_t *, hs_common_virtio_chain_t *);
typedef hs_common_virtio_error_t (*q_complete_batch_fn_t)(hs_common_virtio_queue_t *,
        const hs_common_virtio_completion_t *, uint32_t, bool, bool *);
typedef void (*mmio_bus_write_fn_t)(hs_common_virtio_mmio_t *, uint32_t,
        uint8_t, uint32_t);
typedef uint32_t (*mmio_bus_read_fn_t)(hs_common_virtio_mmio_t *, uint32_t, uint8_t);
typedef hs_common_virtio_error_t (*backend_enqueue_fn_t)(hs_common_virtio_backend_t *,
        hs_common_virtio_queue_t *, const hs_common_virtio_chain_t *, void *, uint32_t *, uint64_t *);

static bool run(void)
{
    dev_init_fn_t f_init = hs_common_virtio_device_init;
    dev_deinit_fn_t f_deinit = hs_common_virtio_device_deinit;
    dev_status_write_fn_t f_status = hs_common_virtio_device_status_write;
    dev_cfg_read_fn_t f_cfg = hs_common_virtio_device_config_read;
    q_pop_fn_t f_pop = hs_common_virtio_queue_pop_locked;
    q_complete_batch_fn_t f_batch = hs_common_virtio_queue_complete_batch_locked;
    mmio_bus_write_fn_t f_mw = hs_common_virtio_mmio_bus_write;
    mmio_bus_read_fn_t f_mr = hs_common_virtio_mmio_bus_read;
    backend_enqueue_fn_t f_enq = hs_common_virtio_backend_enqueue_locked;
    HS_VIRTIO_TEST_CHECK(f_init != NULL && f_deinit != NULL && f_status != NULL && f_cfg != NULL);
    HS_VIRTIO_TEST_CHECK(f_pop != NULL && f_batch != NULL && f_mw != NULL && f_mr != NULL && f_enq != NULL);
    hs_common_virtio_notify_data_t nd;
    memset(&nd, 0, sizeof(nd));
    nd.vq_index = 7;
    nd.next_off = 3;
    nd.next_wrap = 1;
    HS_VIRTIO_TEST_CHECK(sizeof(nd.vq_index) == 2 && sizeof(nd.next_off) == 2);
    HS_VIRTIO_TEST_CHECK(nd.vq_index == 7 && nd.next_off == 3 && nd.next_wrap == 1);
    hs_common_virtio_features_t features;
    HS_VIRTIO_TEST_CHECK(sizeof(features.word) == HS_COMMON_VIRTIO_FEATURE_WORDS * sizeof(uint32_t));
    HS_VIRTIO_TEST_CHECK(HS_COMMON_VIRTIO_FEATURE_WORDS == 4 && HS_COMMON_VIRTIO_FEATURE_BITS == 128);
    HS_VIRTIO_TEST_CHECK(sizeof(hs_common_virtio_le16_t) == 2 && sizeof(hs_common_virtio_le32_t) == 4);
    HS_VIRTIO_TEST_CHECK(sizeof(hs_common_virtio_le64_t) == 8);
    HS_VIRTIO_TEST_CHECK(sizeof(hs_common_virtio_suspend_result_t) == sizeof(int));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_get_size() == sizeof(hs_common_virtio_device_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_queue_get_size() == sizeof(hs_common_virtio_queue_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_mmio_get_size() == sizeof(hs_common_virtio_mmio_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_backend_get_size() == sizeof(hs_common_virtio_backend_t));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_transport_version_get(NULL) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_interrupt_status_get_locked(NULL) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_generation_get(NULL) == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
