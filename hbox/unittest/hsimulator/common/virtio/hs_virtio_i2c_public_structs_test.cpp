#include "hs_virtio_i2c_test_common.h"

static bool dummy_read(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
        uint32_t generation, size_t off, uint8_t *data, size_t len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool dummy_write(hs_common_virtio_i2c_req_ctx_t *ctx, uint64_t token,
        uint32_t generation, size_t off, const uint8_t *data, size_t len)
{
    (void)ctx;
    (void)token;
    (void)generation;
    (void)off;
    (void)data;
    (void)len;
    return false;
}

static bool run(void)
{
    static int mem_tag;
    static int lock_tag;
    static int irq_tag;
    hs_common_virtio_i2c_runtime_t rt;
    memset(&rt, 0xa5, sizeof(rt));
    hs_common_virtio_i2c_runtime_init(&rt);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_3);
    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    memset(&mem, 0, sizeof(mem));
    memset(&lock, 0, sizeof(lock));
    mem.read = hs_virtio_test_mem_read_cb;
    mem.write = hs_virtio_test_mem_write_cb;
    mem.usr = &mem_tag;
    lock.lock = hs_virtio_test_lock_cb;
    lock.unlock = hs_virtio_test_unlock_cb;
    lock.usr = &lock_tag;
    hs_common_virtio_i2c_runtime_set_io(&rt, &mem, &lock, hs_virtio_test_irq_cb,
            &irq_tag);
    hs_common_virtio_guest_mem_t mem2;
    hs_common_virtio_lock_t lock2;
    hs_common_virtio_irq_callback_t irq2 = NULL;
    void *irq_usr2 = NULL;
    hs_common_virtio_i2c_runtime_get_io(&rt, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(memcmp(&mem2, &mem, sizeof(mem)) == 0);
    HS_VIRTIO_TEST_CHECK(memcmp(&lock2, &lock, sizeof(lock)) == 0);
    HS_VIRTIO_TEST_CHECK(irq2 == hs_virtio_test_irq_cb && irq_usr2 == &irq_tag);
    hs_common_virtio_i2c_runtime_set_transport_version(&rt,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_runtime_get_transport_version(&rt) ==
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(rt.mem.usr == &mem_tag);
    hs_common_virtio_i2c_runtime_set_io(&rt, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(rt.mem.read == NULL && rt.lock.lock == NULL &&
            rt.irq == NULL && rt.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(rt.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_1);
    hs_common_virtio_i2c_runtime_get_io(NULL, &mem2, &lock2, &irq2, &irq_usr2);
    HS_VIRTIO_TEST_CHECK(mem2.read == NULL && lock2.lock == NULL &&
            irq2 == NULL && irq_usr2 == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_runtime_get_transport_version(NULL) == 0);
    hs_common_virtio_i2c_runtime_init(NULL);
    hs_common_virtio_i2c_runtime_set_io(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_i2c_runtime_set_transport_version(NULL, 2);
    hs_common_virtio_i2c_runtime_get_io(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_i2c_req_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    hs_common_virtio_i2c_buf_t buf;
    memset(&buf, 0xa5, sizeof(buf));
    hs_common_virtio_i2c_buf_init(&buf);
    hs_common_virtio_i2c_buf_t buf_zero;
    memset(&buf_zero, 0, sizeof(buf_zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&buf, &buf_zero, sizeof(buf)) == 0);
    hs_common_virtio_i2c_buf_set_accessor(&buf, &ctx, 17, dummy_read, dummy_write);
    hs_common_virtio_i2c_req_ctx_t *ctx_out = NULL;
    size_t len_out = 0;
    decltype(dummy_read) *read_out = NULL;
    decltype(dummy_write) *write_out = NULL;
    hs_common_virtio_i2c_buf_get_accessor(&buf, &ctx_out, &len_out, &read_out,
            &write_out);
    HS_VIRTIO_TEST_CHECK(ctx_out == &ctx && len_out == 17);
    HS_VIRTIO_TEST_CHECK(read_out == dummy_read && write_out == dummy_write);
    hs_common_virtio_i2c_buf_get_accessor(NULL, &ctx_out, &len_out, &read_out,
            &write_out);
    HS_VIRTIO_TEST_CHECK(ctx_out == NULL && len_out == 0 &&
            read_out == NULL && write_out == NULL);
    hs_common_virtio_i2c_buf_init(NULL);
    hs_common_virtio_i2c_buf_set_accessor(NULL, NULL, 0, NULL, NULL);
    hs_common_virtio_i2c_buf_get_accessor(NULL, NULL, NULL, NULL, NULL);

    hs_common_virtio_i2c_backend_t backend;
    memset(&backend, 0xa5, sizeof(backend));
    hs_common_virtio_i2c_backend_init(&backend);
    hs_common_virtio_i2c_backend_t zero;
    memset(&zero, 0, sizeof(zero));
    HS_VIRTIO_TEST_CHECK(memcmp(&backend, &zero, sizeof(backend)) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_backend_get_usr(NULL) == NULL);
    hs_common_virtio_i2c_backend_set_usr(&backend, &mem_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_i2c_backend_set_callbacks(&backend, hs_i2c_mock_xfer);
    decltype(hs_i2c_mock_xfer) *xfer = NULL;
    hs_common_virtio_i2c_backend_get_callbacks(&backend, &xfer);
    HS_VIRTIO_TEST_CHECK(xfer == hs_i2c_mock_xfer);
    HS_VIRTIO_TEST_CHECK(backend.cancel == NULL && backend.suspend == NULL &&
            backend.deinit == NULL);
    hs_common_virtio_i2c_backend_set_lifecycle(&backend, hs_i2c_mock_cancel,
            hs_i2c_mock_suspend, hs_i2c_mock_deinit);
    decltype(hs_i2c_mock_cancel) *cancel = NULL;
    decltype(hs_i2c_mock_suspend) *suspend = NULL;
    decltype(hs_i2c_mock_deinit) *deinit = NULL;
    hs_common_virtio_i2c_backend_get_lifecycle(&backend, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == hs_i2c_mock_cancel);
    HS_VIRTIO_TEST_CHECK(suspend == hs_i2c_mock_suspend);
    HS_VIRTIO_TEST_CHECK(deinit == hs_i2c_mock_deinit);
    HS_VIRTIO_TEST_CHECK(backend.xfer == hs_i2c_mock_xfer);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_i2c_backend_get_usr(&backend) == &mem_tag);
    hs_common_virtio_i2c_backend_get_callbacks(NULL, &xfer);
    HS_VIRTIO_TEST_CHECK(xfer == NULL);
    hs_common_virtio_i2c_backend_get_lifecycle(NULL, &cancel, &suspend, &deinit);
    HS_VIRTIO_TEST_CHECK(cancel == NULL && suspend == NULL && deinit == NULL);
    hs_common_virtio_i2c_backend_init(NULL);
    hs_common_virtio_i2c_backend_set_usr(NULL, NULL);
    hs_common_virtio_i2c_backend_set_callbacks(NULL, NULL);
    hs_common_virtio_i2c_backend_set_lifecycle(NULL, NULL, NULL, NULL);
    hs_common_virtio_i2c_backend_get_callbacks(NULL, NULL);
    hs_common_virtio_i2c_backend_get_lifecycle(NULL, NULL, NULL, NULL);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
