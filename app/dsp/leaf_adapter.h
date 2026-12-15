/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_LEAF_ADAPTER_H
#define TECHNO_LEAF_ADAPTER_H

#include <stdint.h>

int techno_leaf_init(uint32_t sample_rate);
int techno_leaf_ready(void);
struct LEAF *techno_leaf_instance(void);
void techno_leaf_refresh_pool_stats(void);
int techno_leaf_init_status(void);
uint32_t techno_leaf_pool_used(void);
uint32_t techno_leaf_pool_size(void);
const char *techno_leaf_revision(void);

/* Debug-only signal path. Disabled by default; may be enabled from the control task. */
void techno_leaf_test_enable(int enabled);
void techno_leaf_render_test(int32_t *q23_stereo, unsigned frames);

#endif
