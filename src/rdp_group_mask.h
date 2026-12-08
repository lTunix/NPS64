/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_RDP_GROUP_MASK_H
#define NPS64_RDP_GROUP_MASK_H
#include <stdint.h>
/* Each bit selects 32 primitives. A full 1024-primitive batch needs all
 * 32 bits; shifting a uint32_t by 32 would be undefined. */
static inline uint32_t nps64_rdp_group_mask(unsigned groups)
{
    return groups >= 32 ? UINT32_MAX : (UINT32_C(1) << groups) - 1;
}
#endif
