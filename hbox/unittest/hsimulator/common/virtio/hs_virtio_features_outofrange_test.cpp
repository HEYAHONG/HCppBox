#include "hs_virtio_test_common.h"

static bool run(void)
{
    hs_common_virtio_features_t f;
    hs_common_virtio_features_zero(&f);
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(&f, 128));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_feature_test(NULL, 0));
    hs_common_virtio_feature_set(&f, 128);
    hs_common_virtio_feature_set(&f, 0xffffffffu);
    HS_VIRTIO_TEST_CHECK(f.word[0] == 0 && f.word[1] == 0 && f.word[2] == 0 && f.word[3] == 0);
    hs_common_virtio_feature_set(&f, 127);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&f, 127));
    hs_common_virtio_feature_clear(&f, 128);
    HS_VIRTIO_TEST_CHECK(hs_common_virtio_feature_test(&f, 127));
    HS_VIRTIO_TEST_CHECK(!hs_common_virtio_features_subset(NULL, &f));
    hs_common_virtio_features_t a, b;
    hs_common_virtio_features_zero(&a);
    hs_common_virtio_features_zero(&b);
    hs_common_virtio_features_and(NULL, &a, &b);
    hs_common_virtio_features_or(&a, NULL, &b);
    return true;
}

int main(void)
{
    return run() ? 0 : 1;
}
