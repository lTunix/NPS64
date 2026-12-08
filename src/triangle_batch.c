/* Streaming, bounded CPU jobs for the exact CBFD mode-15 triangle writer.
 * The producer never shares live GSP/RDRAM pointers with a worker.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "triangle_batch.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define SLOTS 2048u
#define CHUNK 16u
#define TOKEN UINT32_C(0xc17a4b19)
#define GUARD UINT32_C(0x4e505354)
typedef struct {
    Nps64TriangleInput input;
    int32_t output[44];
    uint64_t sequence;
    unsigned words;
    atomic_int state; /* 0 queued, 1 complete, 2 consumed */
} Job;
static Job jobs[SLOTS];
static atomic_uint_fast64_t published,claimed;
static uint64_t retired,total_jobs,total_flushes,total_waits;
static atomic_int stopping,waiting_completed,tri_waiters;
static pthread_mutex_t mutex;
static pthread_cond_t work_ready,completed;
static pthread_t threads[3];
static unsigned workers;
static int attempted,initialized;
extern void nps64_cpu_worker_enter(unsigned) __attribute__((weak));
static Nps64VertexRangeFn vtx_fn;
static void *vtx_ctx;
static int vtx_begin,vtx_end;
static atomic_int vtx_state,vtx_sleeping; /* 0 idle, 1 work */
static pthread_t vtx_thread;
static pthread_mutex_t vtx_mutex;
static pthread_cond_t vtx_cond;
static int vtx_initialized,vtx_active;
static void *vtx_worker_main(void *unused)
{
    (void)unused;
    if(nps64_cpu_worker_enter)nps64_cpu_worker_enter(41u);
    for(;;) {
        int spins=0;
        while(atomic_load_explicit(&vtx_state,memory_order_acquire)!=1) {
            if(atomic_load_explicit(&stopping,memory_order_acquire))return NULL;
            if(++spins>=512) {
                pthread_mutex_lock(&vtx_mutex);
                atomic_store_explicit(&vtx_sleeping,1,memory_order_seq_cst);
                while(!atomic_load_explicit(&stopping,memory_order_acquire) &&
                      atomic_load_explicit(&vtx_state,memory_order_seq_cst)!=1)
                    pthread_cond_wait(&vtx_cond,&vtx_mutex);
                atomic_store_explicit(&vtx_sleeping,0,memory_order_relaxed);
                pthread_mutex_unlock(&vtx_mutex);
                spins=0;
            } else {
                __builtin_ia32_pause();
            }
        }
        if(atomic_load_explicit(&stopping,memory_order_acquire))break;
        vtx_fn(vtx_ctx,vtx_begin,vtx_end);
        atomic_store_explicit(&vtx_state,0,memory_order_release);
    }
    return NULL;
}
int nps64_vertex_dispatch(Nps64VertexRangeFn fn,void *ctx,int begin,int end)
{
    if(!vtx_active)return 0;
    vtx_fn=fn;vtx_ctx=ctx;vtx_begin=begin;vtx_end=end;
    atomic_store_explicit(&vtx_state,1,memory_order_seq_cst);
    if(atomic_load_explicit(&vtx_sleeping,memory_order_seq_cst)) {
        pthread_mutex_lock(&vtx_mutex);
        pthread_cond_signal(&vtx_cond);
        pthread_mutex_unlock(&vtx_mutex);
    }
    return 1;
}
void nps64_vertex_wait(void)
{
    while(atomic_load_explicit(&vtx_state,memory_order_acquire)!=0)
        __builtin_ia32_pause();
}
static int run_chunk(void)
{
    uint64_t first=atomic_load_explicit(&claimed,memory_order_relaxed),last,end,i;
    do {
        last=atomic_load_explicit(&published,memory_order_acquire);
        if(first>=last)return 0;
        end=first+CHUNK;if(end>last)end=last;
    } while(!atomic_compare_exchange_weak_explicit(&claimed,&first,end,memory_order_acq_rel,memory_order_relaxed));
    for(i=first;i<end;i++) {
        Job *j=&jobs[i%SLOTS];
        int n=nps64_triangle_compute(j->output,&j->input);
        /* Mode 15 emits exactly one 44-word triangle or rejects it. */
        if(n!=0 && n!=44)abort();
        j->words=(unsigned)n;
        atomic_store_explicit(&j->state,1,memory_order_seq_cst);
    }
    if(atomic_load_explicit(&waiting_completed,memory_order_seq_cst)) {
        pthread_mutex_lock(&mutex);pthread_cond_broadcast(&completed);pthread_mutex_unlock(&mutex);
    }
    return 1;
}
static void *worker_main(void *arg)
{
    unsigned idx=(unsigned)(uintptr_t)arg;
    if(nps64_cpu_worker_enter)nps64_cpu_worker_enter(idx==0u?40u:(42u+idx));
    for(;;) {
        int spins=0;
        if(atomic_load_explicit(&stopping,memory_order_acquire))break;
        if(run_chunk())continue;
        while(++spins<=1024) {
            if(atomic_load_explicit(&stopping,memory_order_acquire))break;
            if(atomic_load_explicit(&claimed,memory_order_relaxed)<atomic_load_explicit(&published,memory_order_acquire))break;
            __builtin_ia32_pause();
        }
        if(atomic_load_explicit(&stopping,memory_order_acquire))break;
        if(run_chunk())continue;
        pthread_mutex_lock(&mutex);
        atomic_fetch_add_explicit(&tri_waiters,1,memory_order_seq_cst);
        while(!atomic_load_explicit(&stopping,memory_order_acquire) &&
              atomic_load_explicit(&claimed,memory_order_relaxed)>=atomic_load_explicit(&published,memory_order_seq_cst))
            pthread_cond_wait(&work_ready,&mutex);
        atomic_fetch_sub_explicit(&tri_waiters,1,memory_order_relaxed);
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}
static int prepare(void)
{
    const char *value;long requested;pthread_attr_t attr;unsigned i;int start_vtx;
    if(attempted)return workers!=0;
    attempted=1;value=getenv("NPS64_TRIANGLE_WORKERS");
#ifdef __ORBIS__
    requested=value?strtol(value,NULL,10):1;
    start_vtx=1;
#else
    requested=value?strtol(value,NULL,10):0;
    start_vtx=(requested>=1 && requested<=3);
#endif
    if((requested<1||requested>3)&&!start_vtx)return 0;
    if(pthread_attr_init(&attr))return 0;
    if(pthread_attr_setstacksize(&attr,512u*1024u)){pthread_attr_destroy(&attr);return 0;}
    if(requested>=1 && requested<=3) {
        if(pthread_mutex_init(&mutex,NULL)){pthread_attr_destroy(&attr);return 0;}
        if(pthread_cond_init(&work_ready,NULL)){pthread_mutex_destroy(&mutex);pthread_attr_destroy(&attr);return 0;}
        if(pthread_cond_init(&completed,NULL)){pthread_cond_destroy(&work_ready);pthread_mutex_destroy(&mutex);pthread_attr_destroy(&attr);return 0;}
        initialized=1;
        for(i=0;i<(unsigned)requested;i++) {
            if(pthread_create(&threads[workers],&attr,worker_main,(void *)(uintptr_t)workers))break;
            ++workers;
        }
    }
    if(start_vtx && !pthread_mutex_init(&vtx_mutex,NULL)) {
        if(!pthread_cond_init(&vtx_cond,NULL)) {
            vtx_initialized=1;
            atomic_store(&vtx_state,0);
            if(!pthread_create(&vtx_thread,&attr,vtx_worker_main,NULL))vtx_active=1;
        } else {
            pthread_mutex_destroy(&vtx_mutex);
        }
    }
    pthread_attr_destroy(&attr);return workers!=0;
}
Nps64TriangleInput *nps64_triangle_begin(uint64_t *seq_out)
{
    uint64_t seq;
    if(!prepare())return NULL;
    seq=atomic_load_explicit(&published,memory_order_relaxed);
    /* A FIFO holds <745 tokens; the extra slots cover a not-yet-appended
     * clipped fan when rdp_fifo_append drains the preceding FIFO. */
    if(seq-retired>=SLOTS)return NULL;
    *seq_out=seq;
    return &jobs[seq%SLOTS].input;
}
void nps64_triangle_commit(int32_t *output,uint64_t seq)
{
    Job *j=&jobs[seq%SLOTS];
    uint64_t id=seq+1;
    j->sequence=seq;
    atomic_store_explicit(&j->state,0,memory_order_relaxed);
    atomic_store_explicit(&published,id,memory_order_seq_cst);
    output[0]=(int32_t)TOKEN;output[1]=(int32_t)(uint32_t)id;
    output[2]=(int32_t)(uint32_t)(id>>32);output[3]=(int32_t)GUARD;
    ++total_jobs;
    if(!(id&7u) && atomic_load_explicit(&tri_waiters,memory_order_seq_cst)>0) {
        if(atomic_load_explicit(&tri_waiters,memory_order_seq_cst)) {
        pthread_mutex_lock(&mutex);pthread_cond_broadcast(&work_ready);pthread_mutex_unlock(&mutex);
    }
    }
}
int nps64_triangle_enqueue(int32_t *output,const Nps64TriangleInput *input)
{
    uint64_t seq;Nps64TriangleInput *dst=nps64_triangle_begin(&seq);
    if(!dst)return 0;
    *dst=*input;
    nps64_triangle_commit(output,seq);
    return 1;
}
static unsigned command_words(uint32_t w)
{
    static const unsigned triangle[8]={8,12,24,28,24,28,40,44};
    unsigned op=(w>>24)&63u;
    return op>=8&&op<=15?triangle[op-8]:op==0x24||op==0x25?4u:2u;
}
static int token(const uint32_t *p,unsigned remaining,uint64_t *seq)
{
    uint64_t id;
    if(p[0]!=TOKEN)return 0;
    if(remaining<44 || p[3]!=GUARD)return -1;
    id=(uint64_t)p[1]|((uint64_t)p[2]<<32);
    if(!id)return -1;
    *seq=id-1;
    if(*seq<retired || *seq>=atomic_load_explicit(&published,memory_order_acquire) || jobs[*seq%SLOTS].sequence!=*seq)return -1;
    return 1;
}
int nps64_triangle_resolve(unsigned char *storage,unsigned *bytes)
{
    uint32_t *words=(uint32_t *)storage;unsigned count=*bytes/4u,pos=0,dst=0,n;uint64_t seq=0,last_seq=0;int t,seen=0;
    if(!workers)return 1;
    if(*bytes%8u || *bytes>128u*1024u)return 0;
    /* Validate before changing any FIFO byte. No token reaches the RDP. */
    while(pos<count) {
        t=token(words+pos,count-pos,&seq);if(t<0)return 0;
        if(t) {if(seen && seq<=last_seq)return 0;last_seq=seq;seen=1;}
        n=t?44:command_words(words[pos]);if(n>count-pos)return 0;
        pos+=n;
    }
    if(atomic_load_explicit(&tri_waiters,memory_order_seq_cst)) {
        pthread_mutex_lock(&mutex);pthread_cond_broadcast(&work_ready);pthread_mutex_unlock(&mutex);
    }
    while(run_chunk()){} /* Main thread helps with the remaining tail. */
    pos=0;
    while(pos<count) {
        t=token(words+pos,count-pos,&seq);
        if(t<0)abort();
        if(t) {
            Job *j=&jobs[seq%SLOTS];
            if(atomic_load_explicit(&j->state,memory_order_acquire)!=1) {
                ++total_waits;pthread_mutex_lock(&mutex);
                atomic_store_explicit(&waiting_completed,1,memory_order_seq_cst);
                while(atomic_load_explicit(&j->state,memory_order_seq_cst)!=1)pthread_cond_wait(&completed,&mutex);
                atomic_store_explicit(&waiting_completed,0,memory_order_relaxed);
                pthread_mutex_unlock(&mutex);
            }
            if(j->words)memcpy(words+dst,j->output,j->words*4u);
            dst+=j->words;pos+=44;
            atomic_store_explicit(&j->state,2,memory_order_release);
            /* Do not release jobs already produced for the next FIFO. */
            while(retired<atomic_load_explicit(&published,memory_order_acquire) &&
                  atomic_load_explicit(&jobs[retired%SLOTS].state,memory_order_acquire)==2)++retired;
        } else {
            unsigned run_start=pos;
            do {
                pos+=command_words(words[pos]);
            } while(pos<count && token(words+pos,count-pos,&seq)==0);
            n=pos-run_start;
            if(dst!=run_start)memmove(words+dst,words+run_start,n*4u);
            dst+=n;
        }
    }
    *bytes=dst*4u;++total_flushes;return 1;
}
void nps64_triangle_stats(uint64_t *a,uint64_t *b,uint64_t *c)
{
    *a=total_jobs;*b=total_flushes;*c=total_waits;
    total_jobs=total_flushes=total_waits=0;
}
void nps64_triangle_shutdown(void)
{
    unsigned i;
    if(initialized || vtx_active)
        atomic_store_explicit(&stopping,1,memory_order_release);
    if(initialized) {
        if(atomic_load_explicit(&tri_waiters,memory_order_seq_cst)) {
        pthread_mutex_lock(&mutex);pthread_cond_broadcast(&work_ready);pthread_mutex_unlock(&mutex);
    }
        for(i=0;i<workers;i++)if(pthread_join(threads[i],NULL))abort();
        pthread_cond_destroy(&completed);pthread_cond_destroy(&work_ready);pthread_mutex_destroy(&mutex);
    }
    if(vtx_active) {
        pthread_mutex_lock(&vtx_mutex);pthread_cond_broadcast(&vtx_cond);pthread_mutex_unlock(&vtx_mutex);
        if(pthread_join(vtx_thread,NULL))abort();
        vtx_active=0;
    }
    if(vtx_initialized) {
        pthread_cond_destroy(&vtx_cond);pthread_mutex_destroy(&vtx_mutex);vtx_initialized=0;
    }
    atomic_store(&vtx_state,0);
    /* Keep session IDs distinct so an old FIFO cannot alias a new job. */
    uint64_t next=atomic_load(&published)+SLOTS;
    initialized=attempted=0;workers=0;retired=next;
    atomic_store(&published,next);atomic_store(&claimed,next);atomic_store(&stopping,0);
    total_jobs=total_flushes=total_waits=0;
}
