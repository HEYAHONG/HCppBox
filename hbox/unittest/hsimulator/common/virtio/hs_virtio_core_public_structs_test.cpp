#include "hs_virtio_test_common.h"

static uint32_t g_tag = 0x1234u;

static void test_lock_cb(hs_common_virtio_lock_t *lock) { (void)lock; }
static void test_unlock_cb(hs_common_virtio_lock_t *lock) { (void)lock; }
static bool test_mem_read_cb(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, uint8_t *buf, size_t len)
{
    (void)mem; (void)addr; (void)buf; (void)len;
    return true;
}
static bool test_mem_write_cb(hs_common_virtio_guest_mem_t *mem,
        uint64_t addr, const uint8_t *buf, size_t len)
{
    (void)mem; (void)addr; (void)buf; (void)len;
    return true;
}
static void test_irq_cb(hs_common_virtio_device_t *dev, bool level)
{
    (void)dev; (void)level;
}
static bool test_get_shm_cb(hs_common_virtio_device_t *dev, uint32_t shmid,
        uint64_t *base, uint64_t *length)
{
    (void)dev; (void)shmid; (void)base; (void)length;
    return false;
}
static hs_common_virtio_error_t test_init_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return HS_COMMON_VIRTIO_OK;
}
static void test_deinit_cb(hs_common_virtio_device_t *dev) { (void)dev; }
static void test_reset_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev; (void)legacy;
}
static hs_common_virtio_error_t test_loop_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return HS_COMMON_VIRTIO_OK;
}
static hs_common_virtio_suspend_result_t test_suspend_cb(
        hs_common_virtio_device_t *dev, bool suspend)
{
    (void)dev; (void)suspend;
    return HS_COMMON_VIRTIO_SUSPEND_READY;
}
static hs_common_virtio_error_t test_get_features_cb(hs_common_virtio_device_t *dev,
        hs_common_virtio_features_t *out)
{
    (void)dev;
    hs_common_virtio_features_zero(out);
    return HS_COMMON_VIRTIO_OK;
}
static hs_common_virtio_error_t test_validate_cb(hs_common_virtio_device_t *dev,
        const hs_common_virtio_features_t *guest)
{
    (void)dev; (void)guest;
    return HS_COMMON_VIRTIO_OK;
}
static void test_commit_cb(hs_common_virtio_device_t *dev, bool legacy)
{
    (void)dev; (void)legacy;
}
static uint32_t test_config_size_cb(hs_common_virtio_device_t *dev)
{
    (void)dev;
    return 0;
}
static bool test_config_read_cb(hs_common_virtio_device_t *dev, uint32_t offset,
        uint8_t *buf, size_t len, bool legacy_native)
{
    (void)dev; (void)offset; (void)buf; (void)len; (void)legacy_native;
    return true;
}
static bool test_config_write_cb(hs_common_virtio_device_t *dev, uint32_t offset,
        const uint8_t *buf, size_t len, bool legacy_native)
{
    (void)dev; (void)offset; (void)buf; (void)len; (void)legacy_native;
    return true;
}
static uint32_t test_qsize_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev; (void)index;
    return 0;
}
static uint32_t test_qrole_cb(hs_common_virtio_device_t *dev, uint32_t index)
{
    (void)dev; (void)index;
    return 0;
}
static hs_common_virtio_error_t test_notify_cb(hs_common_virtio_device_t *dev,
        uint32_t queue_index, const hs_common_virtio_notify_data_t *notify)
{
    (void)dev; (void)queue_index; (void)notify;
    return HS_COMMON_VIRTIO_OK;
}
static hs_common_virtio_error_t test_qreset_cb(hs_common_virtio_device_t *dev,
        uint32_t queue_index)
{
    (void)dev; (void)queue_index;
    return HS_COMMON_VIRTIO_OK;
}

static bool test_lock_helpers(void)
{
    hs_common_virtio_lock_t lock;
    memset(&lock, 0xAA, sizeof(lock));
    hs_common_virtio_lock_init(&lock);
    HS_VIRTIO_TEST_CHECK(lock.lock == NULL && lock.unlock == NULL && lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_lock_get_usr(&lock) == NULL);
    void (*lc)(hs_common_virtio_lock_t *) = test_unlock_cb;
    void (*uc)(hs_common_virtio_lock_t *) = test_lock_cb;
    hs_common_virtio_lock_get_callbacks(&lock, &lc, &uc);
    HS_VIRTIO_TEST_CHECK(lc == NULL && uc == NULL);
    hs_common_virtio_lock_set_callbacks(&lock, test_lock_cb, test_unlock_cb, &g_tag);
    HS_VIRTIO_TEST_CHECK(lock.lock == test_lock_cb && lock.unlock == test_unlock_cb &&
                         lock.usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_lock_get_usr(&lock) == &g_tag);
    hs_common_virtio_lock_get_callbacks(&lock, &lc, &uc);
    HS_VIRTIO_TEST_CHECK(lc == test_lock_cb && uc == test_unlock_cb);
    hs_common_virtio_lock_set_callbacks(&lock, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(lock.lock == NULL && lock.unlock == NULL && lock.usr == NULL);
    hs_common_virtio_lock_get_callbacks(NULL, &lc, &uc);
    HS_VIRTIO_TEST_CHECK(lc == NULL && uc == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_lock_get_usr(NULL) == NULL);
    hs_common_virtio_lock_init(NULL);
    hs_common_virtio_lock_set_callbacks(NULL, test_lock_cb, test_unlock_cb, &g_tag);
    return true;
}

static bool test_guest_mem_helpers(void)
{
    hs_common_virtio_guest_mem_t mem;
    memset(&mem, 0xAA, sizeof(mem));
    hs_common_virtio_guest_mem_init(&mem);
    HS_VIRTIO_TEST_CHECK(mem.read == NULL && mem.write == NULL && mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_get_usr(&mem) == NULL);
    hs_common_virtio_guest_mem_read_callback_t r = test_mem_read_cb;
    hs_common_virtio_guest_mem_write_callback_t w = test_mem_write_cb;
    hs_common_virtio_guest_mem_get_callbacks(&mem, &r, &w);
    HS_VIRTIO_TEST_CHECK(r == NULL && w == NULL);
    hs_common_virtio_guest_mem_set_callbacks(&mem, test_mem_read_cb, test_mem_write_cb, &g_tag);
    HS_VIRTIO_TEST_CHECK(mem.read == test_mem_read_cb && mem.write == test_mem_write_cb &&
                         mem.usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_get_usr(&mem) == &g_tag);
    hs_common_virtio_guest_mem_get_callbacks(&mem, &r, &w);
    HS_VIRTIO_TEST_CHECK(r == test_mem_read_cb && w == test_mem_write_cb);
    hs_common_virtio_guest_mem_set_callbacks(&mem, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(mem.read == NULL && mem.write == NULL && mem.usr == NULL);
    hs_common_virtio_guest_mem_get_callbacks(NULL, &r, &w);
    HS_VIRTIO_TEST_CHECK(r == NULL && w == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_guest_mem_get_usr(NULL) == NULL);
    hs_common_virtio_guest_mem_init(NULL);
    hs_common_virtio_guest_mem_set_callbacks(NULL, test_mem_read_cb, test_mem_write_cb, &g_tag);
    return true;
}

static bool test_shm_region_helpers(void)
{
    hs_common_virtio_shm_region_t region;
    memset(&region, 0xAA, sizeof(region));
    hs_common_virtio_shm_region_init(&region);
    HS_VIRTIO_TEST_CHECK(region.id == 0 && region.base == 0 && region.length == 0);
    hs_common_virtio_shm_region_set(&region, 7, 0x123456789ULL, 0x456ULL);
    HS_VIRTIO_TEST_CHECK(region.id == 7 && region.base == 0x123456789ULL && region.length == 0x456ULL);
    uint32_t id = 99;
    uint64_t base = 99;
    uint64_t length = 99;
    hs_common_virtio_shm_region_get(&region, &id, &base, &length);
    HS_VIRTIO_TEST_CHECK(id == 7 && base == 0x123456789ULL && length == 0x456ULL);
    hs_common_virtio_shm_region_get(&region, NULL, NULL, NULL);
    hs_common_virtio_shm_region_get(NULL, &id, &base, &length);
    HS_VIRTIO_TEST_CHECK(id == 0 && base == 0 && length == 0);
    hs_common_virtio_shm_region_init(NULL);
    hs_common_virtio_shm_region_set(NULL, 1, 2, 3);
    return true;
}

static bool test_device_ops_helpers(void)
{
    hs_common_virtio_device_ops_t ops;
    memset(&ops, 0xAA, sizeof(ops));
    hs_common_virtio_device_ops_init(&ops);
    HS_VIRTIO_TEST_CHECK(ops.device_id == 0);
    HS_VIRTIO_TEST_CHECK(ops.vendor_id == HS_COMMON_VIRTIO_DEFAULT_VENDOR_ID);
    HS_VIRTIO_TEST_CHECK(ops.supported_versions ==
            (HS_COMMON_VIRTIO_MMIO_VERSION_V1_BIT |
             HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT |
             HS_COMMON_VIRTIO_MMIO_VERSION_V3_BIT));
    HS_VIRTIO_TEST_CHECK(ops.config_size_max == 0 && ops.queue_count_max == 0 &&
                         ops.queue_max_sizes == NULL);
    HS_VIRTIO_TEST_CHECK(ops.shm_regions == NULL && ops.shm_count == 0);
    HS_VIRTIO_TEST_CHECK(ops.init == NULL && ops.deinit == NULL && ops.get_features == NULL &&
                         ops.validate_features == NULL && ops.features_commit == NULL &&
                         ops.config_size_get == NULL && ops.config_read == NULL &&
                         ops.config_write == NULL && ops.queue_size_max_get == NULL &&
                         ops.queue_role_get == NULL && ops.get_shm_region == NULL &&
                         ops.queue_notify == NULL && ops.queue_reset == NULL &&
                         ops.suspend_ready == NULL && ops.reset == NULL && ops.loop == NULL);
    hs_common_virtio_features_t feat;
    hs_common_virtio_device_ops_get_features(&ops, &feat);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_host_features_get(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(feat.word[0] == 0 && feat.word[1] == 0 &&
                         feat.word[2] == 0 && feat.word[3] == 0);

    /* 默认 ops/config 可直接初始化设备 */
    hs_common_virtio_device_t dev;
    hs_common_virtio_device_config_t cfg;
    hs_common_virtio_device_config_init(&cfg);
    hs_common_virtio_device_config_set_ops(&cfg, &ops, NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_init(&dev, &cfg) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(dev.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(dev.queue_count_max == 0);
    hs_common_virtio_device_deinit(&dev);

    hs_common_virtio_device_ops_t before;
    static const uint32_t sizes[2] = { 8, 16 };
    static const hs_common_virtio_shm_region_t regions[2] = {
        { 1, 0x1000, 0x100 },
        { 2, 0x2000, 0x200 },
    };
    hs_common_virtio_device_ops_set_identity(&ops, HS_COMMON_VIRTIO_DEVICE_ID_BLK,
            0x12345678u, HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT);
    uint8_t id = 0;
    uint32_t vendor = 0;
    uint32_t versions = 0;
    hs_common_virtio_device_ops_get_identity(&ops, &id, &vendor, &versions);
    HS_VIRTIO_TEST_CHECK(id == HS_COMMON_VIRTIO_DEVICE_ID_BLK && vendor == 0x12345678u &&
                         versions == HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_device_id(&ops) == HS_COMMON_VIRTIO_DEVICE_ID_BLK);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_vendor_id(&ops) == 0x12345678u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_supported_versions(&ops) ==
                         HS_COMMON_VIRTIO_MMIO_VERSION_V2_BIT);
    HS_VIRTIO_TEST_CHECK(ops.config_size_max == 0 && ops.queue_count_max == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_device_id(NULL) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_vendor_id(NULL) == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_ops_get_supported_versions(NULL) == 0);
    hs_common_virtio_device_ops_get_identity(NULL, &id, &vendor, &versions);
    HS_VIRTIO_TEST_CHECK(id == 0 && vendor == 0 && versions == 0);

    before = ops;
    hs_common_virtio_device_ops_set_capacity(&ops, 32, 2, sizes);
    uint32_t cfg_max = 0, qcnt = 0;
    const uint32_t *qsizes = NULL;
    hs_common_virtio_device_ops_get_capacity(&ops, &cfg_max, &qcnt, &qsizes);
    HS_VIRTIO_TEST_CHECK(cfg_max == 32 && qcnt == 2 && qsizes == sizes);
    HS_VIRTIO_TEST_CHECK(ops.device_id == before.device_id && ops.vendor_id == before.vendor_id &&
                         ops.supported_versions == before.supported_versions &&
                         ops.queue_max_sizes == sizes);
    HS_VIRTIO_TEST_CHECK(ops.device_features.word[0] == 0 && ops.shm_regions == NULL &&
                         ops.init == NULL);
    hs_common_virtio_device_ops_get_capacity(NULL, &cfg_max, &qcnt, &qsizes);
    HS_VIRTIO_TEST_CHECK(cfg_max == 0 && qcnt == 0 && qsizes == NULL);

    before = ops;
    hs_common_virtio_features_t f;
    hs_common_virtio_features_init(&f);
    hs_common_virtio_feature_set(&f, 1);
    hs_common_virtio_feature_set(&f, 70);
    hs_common_virtio_device_ops_set_features(&ops, &f);
    hs_common_virtio_features_t out;
    hs_common_virtio_device_ops_get_features(&ops, &out);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_features_equal(&f, &out));
    HS_VIRTIO_TEST_CHECK(ops.config_size_max == before.config_size_max &&
                         ops.queue_count_max == before.queue_count_max &&
                         ops.queue_max_sizes == before.queue_max_sizes &&
                         ops.shm_regions == before.shm_regions);
    hs_common_virtio_device_ops_set_features(&ops, NULL);
    hs_common_virtio_device_ops_get_features(&ops, &out);
    HS_VIRTIO_TEST_CHECK(out.word[0] == 0 && out.word[1] == 0 && out.word[2] == 0 && out.word[3] == 0);

    before = ops;
    hs_common_virtio_device_ops_set_shm(&ops, regions, 2, test_get_shm_cb);
    const hs_common_virtio_shm_region_t *rptr = NULL;
    uint32_t rcnt = 0;
    bool (*rget)(hs_common_virtio_device_t *, uint32_t, uint64_t *, uint64_t *) = NULL;
    hs_common_virtio_device_ops_get_shm(&ops, &rptr, &rcnt, &rget);
    HS_VIRTIO_TEST_CHECK(rptr == regions && rcnt == 2 && rget == test_get_shm_cb);
    HS_VIRTIO_TEST_CHECK(ops.device_id == before.device_id && ops.vendor_id == before.vendor_id &&
                         ops.config_size_max == before.config_size_max &&
                         ops.queue_count_max == before.queue_count_max &&
                         ops.device_features.word[0] == before.device_features.word[0]);
    hs_common_virtio_device_ops_get_shm(NULL, &rptr, &rcnt, &rget);
    HS_VIRTIO_TEST_CHECK(rptr == NULL && rcnt == 0 && rget == NULL);

    hs_common_virtio_device_ops_set_feature_callbacks(&ops,
            test_get_features_cb, test_validate_cb, test_commit_cb);
    HS_VIRTIO_TEST_CHECK(ops.get_features == test_get_features_cb &&
                         ops.validate_features == test_validate_cb &&
                         ops.features_commit == test_commit_cb);
    HS_VIRTIO_TEST_CHECK(ops.config_read == NULL && ops.queue_notify == NULL && ops.init == NULL);
    HS_VIRTIO_TEST_CHECK(ops.device_id == before.device_id && ops.shm_regions == regions &&
                         ops.shm_count == 2 && ops.get_shm_region == test_get_shm_cb);

    hs_common_virtio_device_ops_set_config_callbacks(&ops,
            test_config_size_cb, test_config_read_cb, test_config_write_cb);
    HS_VIRTIO_TEST_CHECK(ops.config_size_get == test_config_size_cb &&
                         ops.config_read == test_config_read_cb &&
                         ops.config_write == test_config_write_cb);
    HS_VIRTIO_TEST_CHECK(ops.get_features == test_get_features_cb &&
                         ops.queue_size_max_get == NULL && ops.init == NULL);

    hs_common_virtio_device_ops_set_queue_callbacks(&ops,
            test_qsize_cb, test_qrole_cb, test_notify_cb, test_qreset_cb);
    HS_VIRTIO_TEST_CHECK(ops.queue_size_max_get == test_qsize_cb &&
                         ops.queue_role_get == test_qrole_cb &&
                         ops.queue_notify == test_notify_cb &&
                         ops.queue_reset == test_qreset_cb);
    HS_VIRTIO_TEST_CHECK(ops.config_read == test_config_read_cb &&
                         ops.features_commit == test_commit_cb &&
                         ops.init == NULL && ops.loop == NULL);

    hs_common_virtio_device_ops_set_lifecycle_callbacks(&ops,
            test_init_cb, test_deinit_cb, test_reset_cb, test_loop_cb, test_suspend_cb);
    HS_VIRTIO_TEST_CHECK(ops.init == test_init_cb && ops.deinit == test_deinit_cb &&
                         ops.reset == test_reset_cb && ops.loop == test_loop_cb &&
                         ops.suspend_ready == test_suspend_cb);
    HS_VIRTIO_TEST_CHECK(ops.get_features == test_get_features_cb &&
                         ops.config_size_get == test_config_size_cb &&
                         ops.queue_reset == test_qreset_cb &&
                         ops.device_id == before.device_id && ops.queue_max_sizes == sizes);

    /* 清空回调组与空指针安全 */
    hs_common_virtio_device_ops_set_lifecycle_callbacks(&ops, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_feature_callbacks(&ops, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_config_callbacks(&ops, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_queue_callbacks(&ops, NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_shm(&ops, NULL, 0, NULL);
    HS_VIRTIO_TEST_CHECK(ops.init == NULL && ops.get_features == NULL && ops.config_read == NULL &&
                         ops.queue_notify == NULL && ops.shm_regions == NULL && ops.shm_count == 0);
    HS_VIRTIO_TEST_CHECK(ops.device_id == before.device_id && ops.config_size_max == 32 &&
                         ops.queue_count_max == 2 && ops.queue_max_sizes == sizes);
    hs_common_virtio_device_ops_init(NULL);
    hs_common_virtio_device_ops_set_identity(NULL, 1, 2, 3);
    hs_common_virtio_device_ops_set_capacity(NULL, 1, 2, NULL);
    hs_common_virtio_device_ops_set_features(NULL, &f);
    hs_common_virtio_device_ops_set_shm(NULL, regions, 2, test_get_shm_cb);
    hs_common_virtio_device_ops_set_lifecycle_callbacks(NULL, NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_feature_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_config_callbacks(NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_set_queue_callbacks(NULL, NULL, NULL, NULL, NULL);
    hs_common_virtio_device_ops_get_features(NULL, &out);
    HS_VIRTIO_TEST_CHECK(out.word[0] == 0 && out.word[1] == 0 && out.word[2] == 0 && out.word[3] == 0);
    return true;
}

static bool test_device_config_helpers(void)
{
    hs_common_virtio_device_config_t cfg;
    memset(&cfg, 0xAA, sizeof(cfg));
    hs_common_virtio_device_config_init(&cfg);
    HS_VIRTIO_TEST_CHECK(cfg.ops == NULL && cfg.usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(cfg.mem.read == NULL && cfg.mem.write == NULL && cfg.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.lock.lock == NULL && cfg.lock.unlock == NULL && cfg.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.irq == NULL && cfg.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_ops(&cfg) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_usr(&cfg) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_transport_version(&cfg) == 3);

    hs_common_virtio_device_ops_t ops;
    hs_common_virtio_device_ops_init(&ops);
    hs_common_virtio_device_config_set_ops(&cfg, &ops, &g_tag);
    HS_VIRTIO_TEST_CHECK(cfg.ops == &ops && cfg.usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_ops(&cfg) == &ops);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_usr(&cfg) == &g_tag);
    HS_VIRTIO_TEST_CHECK(cfg.transport_version == 3 && cfg.mem.read == NULL && cfg.irq == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_ops(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_transport_version(NULL) == 0);

    hs_common_virtio_guest_mem_t mem;
    hs_common_virtio_lock_t lock;
    hs_common_virtio_guest_mem_init(&mem);
    hs_common_virtio_guest_mem_set_callbacks(&mem, test_mem_read_cb, test_mem_write_cb, &g_tag);
    hs_common_virtio_lock_init(&lock);
    hs_common_virtio_lock_set_callbacks(&lock, test_lock_cb, test_unlock_cb, &g_tag);
    hs_common_virtio_device_config_set_io(&cfg, &mem, &lock, test_irq_cb, &g_tag);
    hs_common_virtio_guest_mem_t omem;
    hs_common_virtio_lock_t olock;
    hs_common_virtio_irq_callback_t oirq = NULL;
    void *oirq_usr = NULL;
    hs_common_virtio_device_config_get_io(&cfg, &omem, &olock, &oirq, &oirq_usr);
    HS_VIRTIO_TEST_CHECK(omem.read == test_mem_read_cb && omem.write == test_mem_write_cb &&
                         omem.usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(olock.lock == test_lock_cb && olock.unlock == test_unlock_cb &&
                         olock.usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(oirq == test_irq_cb && oirq_usr == &g_tag);
    HS_VIRTIO_TEST_CHECK(cfg.ops == &ops && cfg.usr == &g_tag && cfg.transport_version == 3);

    hs_common_virtio_device_config_set_transport_version(&cfg, HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(cfg.transport_version == 1);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_device_config_get_transport_version(&cfg) == 1);
    HS_VIRTIO_TEST_CHECK(cfg.ops == &ops && cfg.usr == &g_tag && cfg.irq == test_irq_cb &&
                         cfg.irq_usr == &g_tag && cfg.mem.read == test_mem_read_cb &&
                         cfg.lock.unlock == test_unlock_cb);

    hs_common_virtio_device_config_set_io(&cfg, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(cfg.mem.read == NULL && cfg.mem.write == NULL && cfg.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.lock.lock == NULL && cfg.lock.unlock == NULL && cfg.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.irq == NULL && cfg.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(cfg.ops == &ops && cfg.usr == &g_tag && cfg.transport_version == 1);

    hs_common_virtio_device_config_get_io(NULL, &omem, &olock, &oirq, &oirq_usr);
    HS_VIRTIO_TEST_CHECK(omem.read == NULL && omem.write == NULL && omem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(olock.lock == NULL && olock.unlock == NULL && olock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(oirq == NULL && oirq_usr == NULL);
    hs_common_virtio_device_config_init(NULL);
    hs_common_virtio_device_config_set_ops(NULL, &ops, &g_tag);
    hs_common_virtio_device_config_set_io(NULL, &mem, &lock, test_irq_cb, &g_tag);
    hs_common_virtio_device_config_set_transport_version(NULL, 1);
    hs_common_virtio_device_config_get_io(&cfg, NULL, NULL, NULL, NULL);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_lock_helpers());
    HS_VIRTIO_TEST_CHECK(test_guest_mem_helpers());
    HS_VIRTIO_TEST_CHECK(test_shm_region_helpers());
    HS_VIRTIO_TEST_CHECK(test_device_ops_helpers());
    HS_VIRTIO_TEST_CHECK(test_device_config_helpers());
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
