#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t a, b, out;
    hs_common_virtio_features_zero(&a);
    hs_common_virtio_feature_set(&a, 4);
    hs_common_virtio_feature_set(&a, 40);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&a, 4));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&a, 40));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&a, 5));
    b = a;
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_features_equal(&a, &b));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_features_subset(&a, &b));
    hs_common_virtio_feature_clear(&b, 4);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_features_subset(&a, &b));
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_features_subset(&b, &a));
    hs_common_virtio_features_and(&out, &a, &b);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&out, 40) && !hs_common_virtio_feature_test(&out, 4));
    hs_common_virtio_features_or(&out, &a, &b);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&out, 40) && hs_common_virtio_feature_test(&out, 4));
    hs_common_virtio_features_zero(&out);
    HS_VIRTIO_TEST_CHECK(out.word[0] == 0 && out.word[1] == 0 && out.word[2] == 0 && out.word[3] == 0);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
