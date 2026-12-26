#include "hs_virtio_input_test_common.h"
static hs_common_virtio_input_t g_dev; static hs_vt_env_t g_env;
static hs_input_test_mock_t g_mock; static hs_common_virtio_input_backend_t g_backend;
static bool init_dev(void)
{
    hs_input_test_prepare(&g_mock, &g_backend, NULL, 0);
    HS_VIRTIO_TEST_CHECK(hs_input_test_init(&g_dev, &g_env, &g_backend,
            HS_COMMON_VIRTIO_MMIO_VERSION_2) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_negotiate(&g_dev, {}) == HS_COMMON_VIRTIO_OK);
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 0, 8));
    HS_VIRTIO_TEST_CHECK(hs_input_setup_q(&g_dev, 1, 16));
    return true;
}
static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(init_dev());
    const uint64_t sbase = HS_INPUT_TEST_STATUSQ_ADDR;
    /* 多段链跨描述符拼接前8字节 LE 解码+回调 */
    hs_input_store_event(&g_env.mem, sbase, 0x0123u, 0x4567u, 0xdeadbeefu);
    uint64_t dbase = hs_vt_q_base(1, 0);
    hs_vt_split_desc(&g_env.mem, dbase, 0, sbase + 0, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 1);
    hs_vt_split_desc(&g_env.mem, dbase, 1, sbase + 4, 4,
            HS_COMMON_VIRTIO_DESC_F_NEXT, 2);
    hs_vt_split_desc(&g_env.mem, dbase, 2, sbase + 8, 4, 0, 0);
    hs_vt_split_publish(&g_env.mem, hs_vt_q_base(1, 1), hs_vt_q_base(1, 2),
            0, 0, 1);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(g_mock.last_status.type == 0x0123u &&
            g_mock.last_status.code == 0x4567u &&
            g_mock.last_status.value == 0xdeadbeefu);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 短链<8 忽略事件仍 complete used0 */
    hs_input_store_event(&g_env.mem, sbase + 64u, 1, 30, 1);
    hs_input_publish(&g_dev, 1, 3, sbase + 64u, 7, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 1);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 2);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 顺序：多缓冲依次处理回调 */
    for(uint32_t i = 0; i < 3u; i++)
    {
        uint64_t addr = sbase + 128u + (uint64_t)i * 16u;
        hs_input_store_event(&g_env.mem, addr, 1, (uint16_t)(30u + i), (uint32_t)(100u + i));
        hs_input_publish(&g_dev, 1, 4u + i, addr, 8, false, 0, 0);
    }
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 4);
    HS_VIRTIO_TEST_CHECK(g_mock.status_log_count == 4);
    for(uint32_t i = 0; i < 3u; i++)
    {
        const hs_common_virtio_input_event_t *lev = &g_mock.status_log[1u + i];
        HS_VIRTIO_TEST_CHECK(lev->type == 1 && lev->code == (uint16_t)(30u + i) &&
                lev->value == (uint32_t)(100u + i));
    }
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 5);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    /* 后端 status NULL：不崩溃且仍 complete */
    g_dev.backend_copy.status = NULL;
    hs_input_store_event(&g_env.mem, sbase + 256u, 7, 8, 9);
    hs_input_publish(&g_dev, 1, 7, sbase + 256u, 8, false, 0, 0);
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 4);
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 6);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_input_deinit(&g_dev);

    /* 多缓冲循环：一次 notify 公平处理16个缓冲 */
    HS_VIRTIO_TEST_CHECK(init_dev());
    for(uint32_t i = 0; i < 16u; i++)
    {
        uint64_t addr = sbase + (uint64_t)i * 16u;
        hs_input_store_event(&g_env.mem, addr, 1, (uint16_t)(200u + i), i);
        hs_input_publish(&g_dev, 1, i, addr, 8, false, 0, 0);
    }
    hs_vt_notify(&g_dev.base, 1);
    HS_VIRTIO_TEST_CHECK(g_mock.status_calls == 16 && g_mock.status_log_count == 16);
    for(uint32_t i = 0; i < 16u; i++)
    {
        HS_VIRTIO_TEST_CHECK(g_mock.status_log[i].code == (uint16_t)(200u + i) &&
                g_mock.status_log[i].value == i);
    }
    HS_VIRTIO_TEST_CHECK(hs_input_used_idx(&g_dev, 1) == 16);
    HS_VIRTIO_TEST_CHECK(hs_input_last_used_len(&g_dev, 1) == 0);
    hs_common_virtio_input_deinit(&g_dev);
    return true;
}
int main(void){ return run()?0:1; }
