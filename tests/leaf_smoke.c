#include "dsp/leaf_adapter.h"
#include "fm1_block.h"

#include <stdint.h>
#include <stdio.h>

int main(void)
{
    int status = techno_leaf_init(FM1_SAMPLE_RATE);
    if (status != 0 || !techno_leaf_ready()) {
        fprintf(stderr, "LEAF init failed: %d\n", status);
        return 1;
    }

    uint32_t used = techno_leaf_pool_used();
    uint32_t size = techno_leaf_pool_size();
    if (!used || used > size) {
        fprintf(stderr, "Invalid LEAF pool accounting: %u/%u\n", used, size);
        return 2;
    }

    int32_t block[FM1_BLOCK_WORDS] = {0};
    techno_leaf_test_enable(1);
    techno_leaf_render_test(block, FM1_BLOCK_FRAMES);

    int64_t peak = 0;
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
        int64_t value = block[i];
        if (value < 0) value = -value;
        if (value > peak) peak = value;
    }
    if (!peak) {
        fprintf(stderr, "LEAF test renderer produced silence\n");
        return 3;
    }

    printf("LEAF %s: pool %u/%u bytes, Q23 peak %lld\n",
           techno_leaf_revision(), used, size, (long long)peak);
    return 0;
}
