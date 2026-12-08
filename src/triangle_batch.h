/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_TRIANGLE_BATCH_H
#define NPS64_TRIANGLE_BATCH_H
#include <stdint.h>
#include "rdp_emit_rsp.h"
typedef struct {
    RspTriVtx vertex[3];
    int tile,level;
    int32_t dx,idy,frac,bound;
} Nps64TriangleInput;
/* The compute callback is the exact, stateless standard mode-15 writer. */
int nps64_triangle_compute(int32_t *,const Nps64TriangleInput *);
int nps64_triangle_standard(void);
int nps64_triangle_enqueue(int32_t *,const Nps64TriangleInput *);
Nps64TriangleInput *nps64_triangle_begin(uint64_t *seq_out);
void nps64_triangle_commit(int32_t *output,uint64_t seq);
int nps64_triangle_resolve(unsigned char *,unsigned *);
void nps64_triangle_shutdown(void);
void nps64_triangle_stats(uint64_t *,uint64_t *,uint64_t *);
typedef void (*Nps64VertexRangeFn)(void *,int,int);
int nps64_vertex_dispatch(Nps64VertexRangeFn,void *,int,int);
void nps64_vertex_wait(void);
#endif
