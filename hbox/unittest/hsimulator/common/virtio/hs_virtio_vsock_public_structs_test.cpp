#include "hs_virtio_vsock_test_common.h"

static uint32_t g_tag = 0x1234u;

static bool test_params_helpers(void)
{
    hs_common_virtio_vsock_params_t params;
    memset(&params, 0xAA, sizeof(params));
    hs_common_virtio_vsock_params_init(&params);
    HS_VIRTIO_TEST_CHECK(params.guest_cid == 3u && params.features == 0u &&
                         params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_cid(&params) == 3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_features(&params) == 0u);
    uint32_t max_conns = 99, buf_alloc = 99;
    hs_common_virtio_vsock_params_get_limits(&params, &max_conns, &buf_alloc);
    HS_VIRTIO_TEST_CHECK(max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);

    hs_common_virtio_vsock_params_set_cid(&params, 42u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_cid(&params) == 42u);
    HS_VIRTIO_TEST_CHECK(params.features == 0u &&
                         params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);

    hs_common_virtio_vsock_params_set_features(&params, 0x3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_features(&params) == 0x3u);
    HS_VIRTIO_TEST_CHECK(params.guest_cid == 42u &&
                         params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);

    hs_common_virtio_vsock_params_set_limits(&params, 8u, 4096u);
    hs_common_virtio_vsock_params_get_limits(&params, &max_conns, &buf_alloc);
    HS_VIRTIO_TEST_CHECK(max_conns == 8u && buf_alloc == 4096u);
    HS_VIRTIO_TEST_CHECK(params.guest_cid == 42u && params.features == 0x3u);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_cid(NULL) == 0u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_params_get_features(NULL) == 0u);
    max_conns = 99;
    buf_alloc = 99;
    hs_common_virtio_vsock_params_get_limits(NULL, &max_conns, &buf_alloc);
    HS_VIRTIO_TEST_CHECK(max_conns == 0u && buf_alloc == 0u);
    hs_common_virtio_vsock_params_get_limits(&params, NULL, NULL);

    hs_common_virtio_vsock_params_init(NULL);
    hs_common_virtio_vsock_params_set_cid(NULL, 3u);
    hs_common_virtio_vsock_params_set_features(NULL, 1u);
    hs_common_virtio_vsock_params_set_limits(NULL, 1u, 2u);
    return true;
}

static bool test_connect_req_helpers(void)
{
    hs_common_virtio_vsock_connect_req_t req;
    memset(&req, 0xAA, sizeof(req));
    hs_common_virtio_vsock_connect_req_init(&req);
    HS_VIRTIO_TEST_CHECK(req.src_cid == 0 && req.dst_cid == 0 && req.src_port == 0 &&
                         req.dst_port == 0 && req.type == 0 && req.reserved == 0);

    uint64_t src_cid = 99, dst_cid = 99;
    uint32_t src_port = 99, dst_port = 99;
    hs_common_virtio_vsock_connect_req_get_source(&req, &src_cid, &src_port);
    hs_common_virtio_vsock_connect_req_get_destination(&req, &dst_cid, &dst_port);
    HS_VIRTIO_TEST_CHECK(src_cid == 0 && src_port == 0 && dst_cid == 0 && dst_port == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_connect_req_get_type(&req) == 0);

    hs_common_virtio_vsock_connect_req_set_source(&req, 0x100000003ULL, 200u);
    hs_common_virtio_vsock_connect_req_get_source(&req, &src_cid, &src_port);
    HS_VIRTIO_TEST_CHECK(src_cid == 0x100000003ULL && src_port == 200u);
    HS_VIRTIO_TEST_CHECK(req.dst_cid == 0 && req.dst_port == 0 && req.type == 0);

    hs_common_virtio_vsock_connect_req_set_destination(&req, 2u, 100u);
    hs_common_virtio_vsock_connect_req_get_destination(&req, &dst_cid, &dst_port);
    HS_VIRTIO_TEST_CHECK(dst_cid == 2u && dst_port == 100u);
    HS_VIRTIO_TEST_CHECK(req.src_cid == 0x100000003ULL && req.src_port == 200u &&
                         req.type == 0);

    hs_common_virtio_vsock_connect_req_set_type(&req, 2u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_connect_req_get_type(&req) == 2u);
    HS_VIRTIO_TEST_CHECK(req.src_cid == 0x100000003ULL && req.src_port == 200u &&
                         req.dst_cid == 2u && req.dst_port == 100u);

    src_cid = 99;
    src_port = 99;
    dst_cid = 99;
    dst_port = 99;
    hs_common_virtio_vsock_connect_req_get_source(NULL, &src_cid, &src_port);
    hs_common_virtio_vsock_connect_req_get_destination(NULL, &dst_cid, &dst_port);
    HS_VIRTIO_TEST_CHECK(src_cid == 0 && src_port == 0 && dst_cid == 0 && dst_port == 0);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_connect_req_get_type(NULL) == 0);
    hs_common_virtio_vsock_connect_req_get_source(&req, NULL, NULL);
    hs_common_virtio_vsock_connect_req_get_destination(&req, NULL, NULL);

    hs_common_virtio_vsock_connect_req_init(NULL);
    hs_common_virtio_vsock_connect_req_set_source(NULL, 1, 2);
    hs_common_virtio_vsock_connect_req_set_destination(NULL, 1, 2);
    hs_common_virtio_vsock_connect_req_set_type(NULL, 1);
    return true;
}

static bool test_completion_helpers(void)
{
    hs_common_virtio_vsock_completion_t comp;
    memset(&comp, 0xAA, sizeof(comp));
    hs_common_virtio_vsock_completion_init(&comp);
    HS_VIRTIO_TEST_CHECK(comp.token == 0 && comp.ctx == NULL && comp.op == 0 &&
                         comp.status == 0 && comp.consumed == 0 && comp.reserved == 0);

    uint64_t token = 99;
    void *ctx = &g_tag;
    uint32_t op = 99, status = 99, consumed = 99;
    hs_common_virtio_vsock_completion_get_token(&comp, &token, &ctx);
    HS_VIRTIO_TEST_CHECK(token == 0 && ctx == NULL);
    hs_common_virtio_vsock_completion_get_result(&comp, &op, &status, &consumed);
    HS_VIRTIO_TEST_CHECK(op == 0 && status == 0 && consumed == 0);

    hs_common_virtio_vsock_completion_set_token(&comp, 0xFEDCBA9876543210ULL, &g_tag);
    hs_common_virtio_vsock_completion_get_token(&comp, &token, &ctx);
    HS_VIRTIO_TEST_CHECK(token == 0xFEDCBA9876543210ULL && ctx == &g_tag);
    HS_VIRTIO_TEST_CHECK(comp.op == 0 && comp.status == 0 && comp.consumed == 0);

    hs_common_virtio_vsock_completion_set_result(&comp, 5u, 4u, 1024u);
    hs_common_virtio_vsock_completion_get_result(&comp, &op, &status, &consumed);
    HS_VIRTIO_TEST_CHECK(op == 5u && status == 4u && consumed == 1024u);
    HS_VIRTIO_TEST_CHECK(comp.token == 0xFEDCBA9876543210ULL && comp.ctx == &g_tag &&
                         comp.reserved == 0);

    token = 99;
    ctx = &g_tag;
    op = 99;
    status = 99;
    consumed = 99;
    hs_common_virtio_vsock_completion_get_token(NULL, &token, &ctx);
    hs_common_virtio_vsock_completion_get_result(NULL, &op, &status, &consumed);
    HS_VIRTIO_TEST_CHECK(token == 0 && ctx == NULL && op == 0 && status == 0 &&
                         consumed == 0);
    hs_common_virtio_vsock_completion_get_token(&comp, NULL, NULL);
    hs_common_virtio_vsock_completion_get_result(&comp, NULL, NULL, NULL);

    hs_common_virtio_vsock_completion_init(NULL);
    hs_common_virtio_vsock_completion_set_token(NULL, 1, &g_tag);
    hs_common_virtio_vsock_completion_set_result(NULL, 1, 2, 3);
    return true;
}

static bool test_ctrl_out_helpers(void)
{
    hs_common_virtio_vsock_ctrl_out_t ctrl;
    memset(&ctrl, 0xAA, sizeof(ctrl));
    hs_common_virtio_vsock_ctrl_out_init(&ctrl);
    HS_VIRTIO_TEST_CHECK(ctrl.src_cid == 0 && ctrl.dst_cid == 0 && ctrl.src_port == 0 &&
                         ctrl.dst_port == 0 && ctrl.len == 0 && ctrl.type == 0 &&
                         ctrl.op == 0 && ctrl.flags == 0 && ctrl.conn_slot == -1 &&
                         ctrl.conn_generation == 0 && ctrl.use_conn == 0 &&
                         ctrl.fill_credit == 0 && ctrl.release_on_send == 0 &&
                         ctrl.reserved_bits == 0);

    uint64_t src_cid = 99, dst_cid = 99;
    uint32_t src_port = 99, dst_port = 99, flags = 99;
    uint16_t len = 99, type = 99, op = 99;
    int32_t conn_slot = 99;
    uint32_t conn_generation = 99;
    bool use_conn = true, fill_credit = true, release_on_send = true;
    hs_common_virtio_vsock_ctrl_out_get_address(&ctrl, &src_cid, &dst_cid, &src_port,
            &dst_port);
    hs_common_virtio_vsock_ctrl_out_get_packet(&ctrl, &len, &type, &op, &flags);
    hs_common_virtio_vsock_ctrl_out_get_conn(&ctrl, &conn_slot, &conn_generation);
    hs_common_virtio_vsock_ctrl_out_get_flags(&ctrl, &use_conn, &fill_credit,
            &release_on_send);
    HS_VIRTIO_TEST_CHECK(src_cid == 0 && dst_cid == 0 && src_port == 0 && dst_port == 0);
    HS_VIRTIO_TEST_CHECK(len == 0 && type == 0 && op == 0 && flags == 0);
    HS_VIRTIO_TEST_CHECK(conn_slot == -1 && conn_generation == 0);
    HS_VIRTIO_TEST_CHECK(!use_conn && !fill_credit && !release_on_send);

    hs_common_virtio_vsock_ctrl_out_set_address(&ctrl, 3u, 2u, 200u, 100u);
    hs_common_virtio_vsock_ctrl_out_get_address(&ctrl, &src_cid, &dst_cid, &src_port,
            &dst_port);
    HS_VIRTIO_TEST_CHECK(src_cid == 3u && dst_cid == 2u && src_port == 200u &&
                         dst_port == 100u);
    HS_VIRTIO_TEST_CHECK(ctrl.len == 0 && ctrl.type == 0 && ctrl.op == 0 &&
                         ctrl.flags == 0 && ctrl.conn_slot == -1);

    hs_common_virtio_vsock_ctrl_out_set_packet(&ctrl, 44u, 1u, 2u, 0x80u);
    hs_common_virtio_vsock_ctrl_out_get_packet(&ctrl, &len, &type, &op, &flags);
    HS_VIRTIO_TEST_CHECK(len == 44u && type == 1u && op == 2u && flags == 0x80u);
    HS_VIRTIO_TEST_CHECK(ctrl.src_cid == 3u && ctrl.dst_cid == 2u &&
                         ctrl.src_port == 200u && ctrl.dst_port == 100u &&
                         ctrl.conn_slot == -1);

    hs_common_virtio_vsock_ctrl_out_set_conn(&ctrl, 5, 0x1234u);
    hs_common_virtio_vsock_ctrl_out_get_conn(&ctrl, &conn_slot, &conn_generation);
    HS_VIRTIO_TEST_CHECK(conn_slot == 5 && conn_generation == 0x1234u);
    HS_VIRTIO_TEST_CHECK(ctrl.len == 44u && ctrl.type == 1u && ctrl.op == 2u &&
                         ctrl.flags == 0x80u);

    hs_common_virtio_vsock_ctrl_out_set_flags(&ctrl, true, false, true);
    hs_common_virtio_vsock_ctrl_out_get_flags(&ctrl, &use_conn, &fill_credit,
            &release_on_send);
    HS_VIRTIO_TEST_CHECK(use_conn && !fill_credit && release_on_send);
    HS_VIRTIO_TEST_CHECK(ctrl.conn_slot == 5 && ctrl.conn_generation == 0x1234u &&
                         ctrl.len == 44u);

    src_cid = 99;
    dst_cid = 99;
    src_port = 99;
    dst_port = 99;
    flags = 99;
    len = 99;
    type = 99;
    op = 99;
    conn_slot = 99;
    conn_generation = 99;
    use_conn = true;
    fill_credit = true;
    release_on_send = true;
    hs_common_virtio_vsock_ctrl_out_get_address(NULL, &src_cid, &dst_cid, &src_port,
            &dst_port);
    hs_common_virtio_vsock_ctrl_out_get_packet(NULL, &len, &type, &op, &flags);
    hs_common_virtio_vsock_ctrl_out_get_conn(NULL, &conn_slot, &conn_generation);
    hs_common_virtio_vsock_ctrl_out_get_flags(NULL, &use_conn, &fill_credit,
            &release_on_send);
    HS_VIRTIO_TEST_CHECK(src_cid == 0 && dst_cid == 0 && src_port == 0 && dst_port == 0);
    HS_VIRTIO_TEST_CHECK(len == 0 && type == 0 && op == 0 && flags == 0);
    HS_VIRTIO_TEST_CHECK(conn_slot == 0 && conn_generation == 0);
    HS_VIRTIO_TEST_CHECK(!use_conn && !fill_credit && !release_on_send);
    hs_common_virtio_vsock_ctrl_out_get_address(&ctrl, NULL, NULL, NULL, NULL);
    hs_common_virtio_vsock_ctrl_out_get_packet(&ctrl, NULL, NULL, NULL, NULL);
    hs_common_virtio_vsock_ctrl_out_get_conn(&ctrl, NULL, NULL);
    hs_common_virtio_vsock_ctrl_out_get_flags(&ctrl, NULL, NULL, NULL);

    hs_common_virtio_vsock_ctrl_out_init(NULL);
    hs_common_virtio_vsock_ctrl_out_set_address(NULL, 1, 2, 3, 4);
    hs_common_virtio_vsock_ctrl_out_set_packet(NULL, 1, 2, 3, 4);
    hs_common_virtio_vsock_ctrl_out_set_conn(NULL, 1, 2);
    hs_common_virtio_vsock_ctrl_out_set_flags(NULL, true, true, true);
    return true;
}

static bool test_backend_helpers(void)
{
    hs_common_virtio_vsock_backend_t backend;
    memset(&backend, 0xAA, sizeof(backend));
    hs_common_virtio_vsock_backend_init(&backend);
    HS_VIRTIO_TEST_CHECK(backend.usr == NULL && backend.caps == 0);
    HS_VIRTIO_TEST_CHECK(backend.params.guest_cid == 3u && backend.params.features == 0u &&
                         backend.params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         backend.params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);
    HS_VIRTIO_TEST_CHECK(backend.request_connect == NULL && backend.tx_data == NULL &&
                         backend.cancel == NULL && backend.poll_completion == NULL &&
                         backend.connected == NULL && backend.shutdown == NULL &&
                         backend.peer_rst == NULL && backend.credit_changed == NULL &&
                         backend.closed == NULL && backend.rx_poll == NULL &&
                         backend.rx_consume == NULL && backend.time_us == NULL &&
                         backend.queue_reset == NULL && backend.stop == NULL &&
                         backend.reset == NULL);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_usr(&backend) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_caps(&backend) == 0);
    hs_common_virtio_vsock_backend_set_usr(&backend, &g_tag);
    hs_common_virtio_vsock_backend_set_caps(&backend, 0x3u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_usr(&backend) == &g_tag);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_caps(&backend) == 0x3u);
    HS_VIRTIO_TEST_CHECK(backend.params.guest_cid == 3u && backend.tx_data == NULL);

    hs_common_virtio_vsock_params_t params;
    hs_common_virtio_vsock_params_init(&params);
    hs_common_virtio_vsock_params_set_cid(&params, 7u);
    hs_common_virtio_vsock_params_set_features(&params, 0x1u);
    hs_common_virtio_vsock_params_set_limits(&params, 4u, 8192u);
    hs_common_virtio_vsock_backend_set_params(&backend, &params);
    hs_common_virtio_vsock_params_t out_params;
    hs_common_virtio_vsock_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.guest_cid == 7u && out_params.features == 0x1u &&
                         out_params.max_conns == 4u && out_params.buf_alloc == 8192u);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_usr(&backend) == &g_tag &&
                         hs_common_virtio_vsock_backend_get_caps(&backend) == 0x3u);
    hs_common_virtio_vsock_backend_set_params(&backend, NULL);
    hs_common_virtio_vsock_backend_get_params(&backend, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.guest_cid == 3u && out_params.features == 0u &&
                         out_params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         out_params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);
    hs_common_virtio_vsock_backend_get_params(NULL, &out_params);
    HS_VIRTIO_TEST_CHECK(out_params.guest_cid == 3u &&
                         out_params.max_conns == HS_COMMON_VIRTIO_VSOCK_MAX_CONNS &&
                         out_params.buf_alloc == HS_COMMON_VIRTIO_VSOCK_BUF_ALLOC);

    hs_common_virtio_vsock_res_t (*req_cb)(hs_common_virtio_vsock_t *,
            const hs_common_virtio_vsock_connect_req_t *, uint64_t, void *,
            uint32_t *) = NULL;
    void (*connected_cb)(hs_common_virtio_vsock_t *, uint32_t) = NULL;
    void (*shutdown_cb)(hs_common_virtio_vsock_t *, uint32_t, uint32_t) = NULL;
    void (*peer_rst_cb)(hs_common_virtio_vsock_t *, uint32_t) = NULL;
    void (*credit_cb)(hs_common_virtio_vsock_t *, uint32_t, uint32_t, uint32_t) = NULL;
    void (*closed_cb)(hs_common_virtio_vsock_t *, uint32_t) = NULL;
    hs_common_virtio_vsock_res_t (*tx_cb)(hs_common_virtio_vsock_t *, uint32_t,
            const uint8_t *, size_t, uint32_t, uint64_t, void *, size_t *) = NULL;
    void (*cancel_cb)(hs_common_virtio_vsock_t *, uint64_t, void *) = NULL;
    int (*rx_poll_cb)(hs_common_virtio_vsock_t *, uint32_t, const uint8_t **,
            size_t *, uint32_t *) = NULL;
    void (*rx_consume_cb)(hs_common_virtio_vsock_t *, uint32_t, size_t) = NULL;
    bool (*completion_cb)(hs_common_virtio_vsock_t *,
            hs_common_virtio_vsock_completion_t *) = NULL;
    uint64_t (*time_cb)(hs_common_virtio_vsock_t *) = NULL;
    void (*qreset_cb)(hs_common_virtio_vsock_t *, uint16_t) = NULL;
    void (*stop_cb)(hs_common_virtio_vsock_t *) = NULL;
    void (*reset_cb)(hs_common_virtio_vsock_t *) = NULL;

    hs_common_virtio_vsock_backend_get_connection_callbacks(&backend, &req_cb,
            &connected_cb, &shutdown_cb, &peer_rst_cb, &credit_cb, &closed_cb);
    HS_VIRTIO_TEST_CHECK(req_cb == NULL && connected_cb == NULL && shutdown_cb == NULL &&
                         peer_rst_cb == NULL && credit_cb == NULL && closed_cb == NULL);
    hs_common_virtio_vsock_backend_get_tx_callbacks(&backend, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && cancel_cb == NULL);
    hs_common_virtio_vsock_backend_get_rx_callbacks(&backend, &rx_poll_cb,
            &rx_consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && rx_consume_cb == NULL);
    hs_common_virtio_vsock_backend_get_completion_callback(&backend, &completion_cb);
    HS_VIRTIO_TEST_CHECK(completion_cb == NULL);
    hs_common_virtio_vsock_backend_get_time_callback(&backend, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == NULL);
    hs_common_virtio_vsock_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && stop_cb == NULL && reset_cb == NULL);

    hs_common_virtio_vsock_backend_set_connection_callbacks(&backend,
            hs_vsock_mock_request_connect, hs_vsock_mock_connected,
            hs_vsock_mock_shutdown, hs_vsock_mock_peer_rst,
            hs_vsock_mock_credit_changed, hs_vsock_mock_closed);
    hs_common_virtio_vsock_backend_get_connection_callbacks(&backend, &req_cb,
            &connected_cb, &shutdown_cb, &peer_rst_cb, &credit_cb, &closed_cb);
    HS_VIRTIO_TEST_CHECK(req_cb == hs_vsock_mock_request_connect &&
                         connected_cb == hs_vsock_mock_connected &&
                         shutdown_cb == hs_vsock_mock_shutdown &&
                         peer_rst_cb == hs_vsock_mock_peer_rst &&
                         credit_cb == hs_vsock_mock_credit_changed &&
                         closed_cb == hs_vsock_mock_closed);
    HS_VIRTIO_TEST_CHECK(backend.tx_data == NULL && backend.rx_poll == NULL &&
                         backend.poll_completion == NULL && backend.time_us == NULL &&
                         backend.queue_reset == NULL);

    hs_common_virtio_vsock_backend_set_tx_callbacks(&backend,
            hs_vsock_mock_tx_data, hs_vsock_mock_cancel);
    hs_common_virtio_vsock_backend_get_tx_callbacks(&backend, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == hs_vsock_mock_tx_data &&
                         cancel_cb == hs_vsock_mock_cancel);
    HS_VIRTIO_TEST_CHECK(backend.request_connect == hs_vsock_mock_request_connect &&
                         backend.rx_poll == NULL && backend.stop == NULL);

    hs_common_virtio_vsock_backend_set_rx_callbacks(&backend,
            hs_vsock_mock_rx_poll, hs_vsock_mock_rx_consume);
    hs_common_virtio_vsock_backend_get_rx_callbacks(&backend, &rx_poll_cb,
            &rx_consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == hs_vsock_mock_rx_poll &&
                         rx_consume_cb == hs_vsock_mock_rx_consume);
    HS_VIRTIO_TEST_CHECK(backend.tx_data == hs_vsock_mock_tx_data &&
                         backend.credit_changed == hs_vsock_mock_credit_changed &&
                         backend.poll_completion == NULL);

    hs_common_virtio_vsock_backend_set_completion_callback(&backend,
            hs_vsock_mock_poll_completion);
    hs_common_virtio_vsock_backend_get_completion_callback(&backend, &completion_cb);
    HS_VIRTIO_TEST_CHECK(completion_cb == hs_vsock_mock_poll_completion);
    HS_VIRTIO_TEST_CHECK(backend.rx_poll == hs_vsock_mock_rx_poll &&
                         backend.time_us == NULL && backend.reset == NULL);

    hs_common_virtio_vsock_backend_set_time_callback(&backend, hs_vsock_mock_time);
    hs_common_virtio_vsock_backend_get_time_callback(&backend, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == hs_vsock_mock_time);
    HS_VIRTIO_TEST_CHECK(backend.closed == hs_vsock_mock_closed &&
                         backend.poll_completion == hs_vsock_mock_poll_completion &&
                         backend.queue_reset == NULL);

    hs_common_virtio_vsock_backend_set_lifecycle_callbacks(&backend,
            hs_vsock_mock_queue_reset, hs_vsock_mock_stop, hs_vsock_mock_reset);
    hs_common_virtio_vsock_backend_get_lifecycle_callbacks(&backend, &qreset_cb,
            &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == hs_vsock_mock_queue_reset &&
                         stop_cb == hs_vsock_mock_stop &&
                         reset_cb == hs_vsock_mock_reset);
    HS_VIRTIO_TEST_CHECK(backend.time_us == hs_vsock_mock_time &&
                         backend.rx_poll == hs_vsock_mock_rx_poll &&
                         backend.shutdown == hs_vsock_mock_shutdown);

    hs_common_virtio_vsock_backend_set_tx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_vsock_backend_get_tx_callbacks(&backend, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && cancel_cb == NULL);
    HS_VIRTIO_TEST_CHECK(backend.rx_poll == hs_vsock_mock_rx_poll &&
                         backend.stop == hs_vsock_mock_stop);

    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_usr(NULL) == NULL);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_vsock_backend_get_caps(NULL) == 0);
    req_cb = hs_vsock_mock_request_connect;
    connected_cb = hs_vsock_mock_connected;
    shutdown_cb = hs_vsock_mock_shutdown;
    peer_rst_cb = hs_vsock_mock_peer_rst;
    credit_cb = hs_vsock_mock_credit_changed;
    closed_cb = hs_vsock_mock_closed;
    hs_common_virtio_vsock_backend_get_connection_callbacks(NULL, &req_cb,
            &connected_cb, &shutdown_cb, &peer_rst_cb, &credit_cb, &closed_cb);
    HS_VIRTIO_TEST_CHECK(req_cb == NULL && connected_cb == NULL && shutdown_cb == NULL &&
                         peer_rst_cb == NULL && credit_cb == NULL && closed_cb == NULL);
    tx_cb = hs_vsock_mock_tx_data;
    cancel_cb = hs_vsock_mock_cancel;
    hs_common_virtio_vsock_backend_get_tx_callbacks(NULL, &tx_cb, &cancel_cb);
    HS_VIRTIO_TEST_CHECK(tx_cb == NULL && cancel_cb == NULL);
    rx_poll_cb = hs_vsock_mock_rx_poll;
    rx_consume_cb = hs_vsock_mock_rx_consume;
    hs_common_virtio_vsock_backend_get_rx_callbacks(NULL, &rx_poll_cb, &rx_consume_cb);
    HS_VIRTIO_TEST_CHECK(rx_poll_cb == NULL && rx_consume_cb == NULL);
    completion_cb = hs_vsock_mock_poll_completion;
    hs_common_virtio_vsock_backend_get_completion_callback(NULL, &completion_cb);
    HS_VIRTIO_TEST_CHECK(completion_cb == NULL);
    time_cb = hs_vsock_mock_time;
    hs_common_virtio_vsock_backend_get_time_callback(NULL, &time_cb);
    HS_VIRTIO_TEST_CHECK(time_cb == NULL);
    qreset_cb = hs_vsock_mock_queue_reset;
    stop_cb = hs_vsock_mock_stop;
    reset_cb = hs_vsock_mock_reset;
    hs_common_virtio_vsock_backend_get_lifecycle_callbacks(NULL, &qreset_cb,
            &stop_cb, &reset_cb);
    HS_VIRTIO_TEST_CHECK(qreset_cb == NULL && stop_cb == NULL && reset_cb == NULL);
    hs_common_virtio_vsock_backend_get_connection_callbacks(&backend, NULL, NULL,
            NULL, NULL, NULL, NULL);
    hs_common_virtio_vsock_backend_get_tx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_vsock_backend_get_rx_callbacks(&backend, NULL, NULL);
    hs_common_virtio_vsock_backend_get_completion_callback(&backend, NULL);
    hs_common_virtio_vsock_backend_get_time_callback(&backend, NULL);
    hs_common_virtio_vsock_backend_get_lifecycle_callbacks(&backend, NULL, NULL, NULL);

    hs_common_virtio_vsock_backend_init(NULL);
    hs_common_virtio_vsock_backend_set_usr(NULL, &g_tag);
    hs_common_virtio_vsock_backend_set_caps(NULL, 1u);
    hs_common_virtio_vsock_backend_set_params(NULL, &params);
    hs_common_virtio_vsock_backend_set_connection_callbacks(NULL,
            hs_vsock_mock_request_connect, hs_vsock_mock_connected,
            hs_vsock_mock_shutdown, hs_vsock_mock_peer_rst,
            hs_vsock_mock_credit_changed, hs_vsock_mock_closed);
    hs_common_virtio_vsock_backend_set_tx_callbacks(NULL,
            hs_vsock_mock_tx_data, hs_vsock_mock_cancel);
    hs_common_virtio_vsock_backend_set_rx_callbacks(NULL,
            hs_vsock_mock_rx_poll, hs_vsock_mock_rx_consume);
    hs_common_virtio_vsock_backend_set_completion_callback(NULL,
            hs_vsock_mock_poll_completion);
    hs_common_virtio_vsock_backend_set_time_callback(NULL, hs_vsock_mock_time);
    hs_common_virtio_vsock_backend_set_lifecycle_callbacks(NULL,
            hs_vsock_mock_queue_reset, hs_vsock_mock_stop, hs_vsock_mock_reset);
    return true;
}

static bool test_runtime_helpers(void)
{
    hs_vt_env_t env;
    hs_vt_env_init(&env);
    hs_common_virtio_guest_mem_t mem = hs_vt_mem_get(&env.mem);
    hs_common_virtio_lock_t lock = hs_vt_lock_get(&env.lock);

    hs_common_virtio_vsock_runtime_t runtime;
    memset(&runtime, 0xAA, sizeof(runtime));
    hs_common_virtio_vsock_runtime_init(&runtime);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == HS_COMMON_VIRTIO_MMIO_VERSION_3);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 3u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_vsock_runtime_get_transport_version(&runtime) == 3u);

    hs_common_virtio_vsock_runtime_set_transport_version(&runtime, 2u);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_vsock_runtime_get_transport_version(&runtime) == 2u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.irq == NULL);

    hs_common_virtio_vsock_runtime_set_io(&runtime, &mem, &lock,
            hs_virtio_test_irq_cb, &env.irq);
    hs_common_virtio_guest_mem_t out_mem;
    hs_common_virtio_lock_t out_lock;
    hs_common_virtio_irq_callback_t out_irq = NULL;
    void *out_irq_usr = NULL;
    hs_common_virtio_vsock_runtime_get_io(&runtime, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == hs_virtio_test_mem_read_cb &&
                         out_mem.write == hs_virtio_test_mem_write_cb &&
                         out_mem.usr == &env.mem);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == hs_virtio_test_lock_cb &&
                         out_lock.unlock == hs_virtio_test_unlock_cb &&
                         out_lock.usr == &env.lock);
    HS_VIRTIO_TEST_CHECK(out_irq == hs_virtio_test_irq_cb && out_irq_usr == &env.irq);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 2u);

    hs_common_virtio_vsock_runtime_set_transport_version(&runtime,
            HS_COMMON_VIRTIO_MMIO_VERSION_1);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_vsock_runtime_get_transport_version(&runtime) == 1u);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == hs_virtio_test_mem_read_cb &&
                         runtime.mem.usr == &env.mem &&
                         runtime.lock.lock == hs_virtio_test_lock_cb &&
                         runtime.irq == hs_virtio_test_irq_cb &&
                         runtime.irq_usr == &env.irq);

    hs_common_virtio_vsock_runtime_set_io(&runtime, NULL, NULL, NULL, NULL);
    HS_VIRTIO_TEST_CHECK(runtime.mem.read == NULL && runtime.mem.write == NULL &&
                         runtime.mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.lock.lock == NULL && runtime.lock.unlock == NULL &&
                         runtime.lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.irq == NULL && runtime.irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(runtime.transport_version == 1u);

    hs_common_virtio_vsock_runtime_get_io(NULL, &out_mem, &out_lock, &out_irq,
            &out_irq_usr);
    HS_VIRTIO_TEST_CHECK(out_mem.read == NULL && out_mem.write == NULL &&
                         out_mem.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_lock.lock == NULL && out_lock.unlock == NULL &&
                         out_lock.usr == NULL);
    HS_VIRTIO_TEST_CHECK(out_irq == NULL && out_irq_usr == NULL);
    HS_VIRTIO_TEST_CHECK(
            hs_common_virtio_vsock_runtime_get_transport_version(NULL) == 0u);
    hs_common_virtio_vsock_runtime_get_io(&runtime, NULL, NULL, NULL, NULL);

    hs_common_virtio_vsock_runtime_init(NULL);
    hs_common_virtio_vsock_runtime_set_io(NULL, &mem, &lock, hs_virtio_test_irq_cb,
            &env.irq);
    hs_common_virtio_vsock_runtime_set_transport_version(NULL, 1u);
    return true;
}

static bool run(void)
{
    HS_VIRTIO_TEST_CHECK(test_params_helpers());
    HS_VIRTIO_TEST_CHECK(test_connect_req_helpers());
    HS_VIRTIO_TEST_CHECK(test_completion_helpers());
    HS_VIRTIO_TEST_CHECK(test_ctrl_out_helpers());
    HS_VIRTIO_TEST_CHECK(test_backend_helpers());
    HS_VIRTIO_TEST_CHECK(test_runtime_helpers());
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
