#!/usr/bin/env python3
"""Run HLE graphics display-list processing asynchronously on a dedicated worker
thread (Core 1 on PS4, alongside vtx_worker on Core 0) so Ari64 on Core 2
overlaps N64 CPU execution with F3DEX2/S2DEX/CBFD display-list processing."""
from pathlib import Path


def _patch_parallel_hle(core: Path) -> None:
    p = core / 'mupen64plus-video-paraLLEl/parallel_hle.cpp'
    s = p.read_text()
    if 'nps64_gfx_hle_wait' in s:
        return
    old_hdr = '#include "rdp.hpp"'
    assert s.count(old_hdr) == 1
    new_hdr = '''#include <atomic>
#include <cstdlib>
#include <pthread.h>
#include "rdp.hpp"'''
    s = s.replace(old_hdr, new_hdr, 1)

    old_tail = '''/* Called from parallelProcessDList() (parallel.cpp). */
void parallel_hle_process_dlist(void)
{
    rdp_emit_set_backend(&par_hle_backend);
    rdp_emit_hle_process_dlist();
}'''
    assert s.count(old_tail) == 1
    new_tail = '''extern "C" void nps64_cpu_worker_enter(unsigned lane) __attribute__((weak));

static pthread_t s_gfx_thread;
static pthread_mutex_t s_gfx_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_gfx_cond = PTHREAD_COND_INITIALIZER;
static pthread_cond_t s_gfx_done_cond = PTHREAD_COND_INITIALIZER;
static std::atomic<int> s_gfx_state{0};     /* 0=idle, 1=busy, 2=shutdown */
static std::atomic<int> s_gfx_sleeping{0};
static std::atomic<int> s_gfx_waiter_sleeping{0};
static int s_gfx_started = 0;
static int s_gfx_armed = 0;
static int s_gfx_pending = 0;
static int s_gfx_dp_intr = 0;
static int s_gfx_enabled = -1;
static unsigned s_gfx_delay = 400000u;

static void nps64_gfx_hle_init_env(void)
{
    if (s_gfx_enabled >= 0)
        return;
    const char *env = std::getenv("NPS64_ASYNC_GFX_HLE");
    s_gfx_enabled = (env && env[0] == '0' && env[1] == '\\0') ? 0 : 1;
    const char *delay_env = std::getenv("NPS64_ASYNC_GFX_DELAY");
    if (delay_env && delay_env[0]) {
        unsigned long v = std::strtoul(delay_env, nullptr, 10);
        if (v >= 1000ul && v <= 2000000ul)
            s_gfx_delay = static_cast<unsigned>(v);
    }
}

static void *nps64_gfx_hle_worker(void *)
{
    if (nps64_cpu_worker_enter)
        nps64_cpu_worker_enter(42u);
    for (;;) {
        int st = 0;
        for (int spin = 0; spin < 4096; ++spin) {
            st = s_gfx_state.load(std::memory_order_acquire);
            if (st != 0)
                break;
            __builtin_ia32_pause();
        }
        if (st == 0) {
            pthread_mutex_lock(&s_gfx_mutex);
            s_gfx_sleeping.store(1, std::memory_order_seq_cst);
            st = s_gfx_state.load(std::memory_order_seq_cst);
            while (st == 0) {
                pthread_cond_wait(&s_gfx_cond, &s_gfx_mutex);
                st = s_gfx_state.load(std::memory_order_seq_cst);
            }
            s_gfx_sleeping.store(0, std::memory_order_relaxed);
            pthread_mutex_unlock(&s_gfx_mutex);
        }
        if (st == 2)
            break;
        rdp_emit_set_backend(&par_hle_backend);
        rdp_emit_hle_process_dlist();
        s_gfx_state.store(0, std::memory_order_seq_cst);
        if (s_gfx_waiter_sleeping.load(std::memory_order_seq_cst)) {
            pthread_mutex_lock(&s_gfx_mutex);
            pthread_cond_signal(&s_gfx_done_cond);
            pthread_mutex_unlock(&s_gfx_mutex);
        }
    }
    return nullptr;
}

extern "C" void nps64_gfx_hle_arm(int armed)
{
    s_gfx_armed = armed;
}

extern "C" int nps64_gfx_hle_pending(void)
{
    return s_gfx_pending;
}

extern "C" unsigned nps64_gfx_hle_delay(void)
{
    nps64_gfx_hle_init_env();
    return s_gfx_delay;
}

extern "C" int nps64_gfx_hle_in_worker(void)
{
    return s_gfx_started && pthread_equal(pthread_self(), s_gfx_thread);
}

extern "C" void nps64_gfx_hle_mark_dp_intr(void)
{
    s_gfx_dp_intr = 1;
}

extern "C" int nps64_gfx_hle_wait(void)
{
    if (!s_gfx_pending)
        return 0;
    int spin = 0;
    while (spin < 512 && s_gfx_state.load(std::memory_order_acquire) == 1) {
        __builtin_ia32_pause();
        ++spin;
    }
    if (s_gfx_state.load(std::memory_order_acquire) == 1) {
        pthread_mutex_lock(&s_gfx_mutex);
        s_gfx_waiter_sleeping.store(1, std::memory_order_seq_cst);
        while (s_gfx_state.load(std::memory_order_seq_cst) == 1)
            pthread_cond_wait(&s_gfx_done_cond, &s_gfx_mutex);
        s_gfx_waiter_sleeping.store(0, std::memory_order_relaxed);
        pthread_mutex_unlock(&s_gfx_mutex);
    }
    s_gfx_pending = 0;
    int dp = s_gfx_dp_intr;
    s_gfx_dp_intr = 0;
    return dp;
}

extern "C" void nps64_gfx_hle_shutdown(void)
{
    nps64_gfx_hle_wait();
    if (!s_gfx_started)
        return;
    pthread_mutex_lock(&s_gfx_mutex);
    s_gfx_state.store(2, std::memory_order_seq_cst);
    pthread_cond_signal(&s_gfx_cond);
    pthread_mutex_unlock(&s_gfx_mutex);
    pthread_join(s_gfx_thread, nullptr);
    s_gfx_started = 0;
    s_gfx_state.store(0, std::memory_order_relaxed);
}

/* Called from parallelProcessDList() (parallel.cpp). */
void parallel_hle_process_dlist(void)
{
    nps64_gfx_hle_init_env();
    if (s_gfx_armed && s_gfx_enabled) {
        if (!s_gfx_started) {
            pthread_attr_t attr;
            if (pthread_attr_init(&attr) == 0) {
                pthread_attr_setstacksize(&attr, 512u * 1024u);
                if (pthread_create(&s_gfx_thread, &attr, nps64_gfx_hle_worker, nullptr) == 0)
                    s_gfx_started = 1;
                pthread_attr_destroy(&attr);
            }
        }
        if (s_gfx_started) {
            s_gfx_dp_intr = 0;
            s_gfx_pending = 1;
            s_gfx_state.store(1, std::memory_order_seq_cst);
            if (s_gfx_sleeping.load(std::memory_order_seq_cst)) {
                pthread_mutex_lock(&s_gfx_mutex);
                pthread_cond_signal(&s_gfx_cond);
                pthread_mutex_unlock(&s_gfx_mutex);
            }
            return;
        }
    }
    rdp_emit_set_backend(&par_hle_backend);
    rdp_emit_hle_process_dlist();
}'''
    s = s.replace(old_tail, new_tail, 1)
    p.write_text(s)


def _patch_rdp_cpp(core: Path) -> None:
    p = core / 'mupen64plus-video-paraLLEl/rdp.cpp'
    s = p.read_text()
    if 'nps64_gfx_hle_in_worker' in s:
        return
    old_hdr = '#include "rdp.hpp"'
    assert s.count(old_hdr) == 1
    s = s.replace(
        old_hdr,
        old_hdr + '\nextern "C" int nps64_gfx_hle_in_worker(void);\nextern "C" void nps64_gfx_hle_mark_dp_intr(void);',
        1,
    )
    old = '''\t\tif (RDP::Op(command) == RDP::Op::SyncFull)
\t\t{
\t\t\t// For synchronous RDP:
\t\t\tif (synchronous && frontend)
\t\t\t\tfrontend->wait_for_timeline(frontend->signal_timeline());
\t\t\t*gfx_info.MI_INTR_REG |= DP_INTERRUPT;
\t\t\tgfx_info.CheckInterrupts();
\t\t}'''
    assert s.count(old) == 1
    new = '''\t\tif (RDP::Op(command) == RDP::Op::SyncFull)
\t\t{
\t\t\t// For synchronous RDP:
\t\t\tif (synchronous && frontend)
\t\t\t\tfrontend->wait_for_timeline(frontend->signal_timeline());
\t\t\tif (nps64_gfx_hle_in_worker()) {
\t\t\t\tnps64_gfx_hle_mark_dp_intr();
\t\t\t} else {
\t\t\t\t*gfx_info.MI_INTR_REG |= DP_INTERRUPT;
\t\t\t\tgfx_info.CheckInterrupts();
\t\t\t}
\t\t}'''
    s = s.replace(old, new, 1)
    old_hle = '''\t\t\tbool from_hle = (hle_cmd_buf != nullptr
\t\t\t                 && DP_CURRENT >= hle_cmd_base
\t\t\t                 && (DP_CURRENT - hle_cmd_base) < hle_cmd_len);
\t\t\tdo'''
    new_hle = '''\t\t\tbool from_hle = (hle_cmd_buf != nullptr
\t\t\t                 && DP_CURRENT >= hle_cmd_base
\t\t\t                 && (DP_CURRENT - hle_cmd_base) < hle_cmd_len);
\t\t\tif (from_hle && cmd_cur == cmd_ptr)
\t\t\t{
\t\t\t\tuint32_t rel = offset - hle_cmd_base;
\t\t\t\tint avail = int((hle_cmd_len - rel) >> 3);
\t\t\t\tint n64_words = length < avail ? length : avail;
\t\t\t\tconst uint32_t *hle_words = reinterpret_cast<const uint32_t *>(hle_cmd_buf + rel);
\t\t\t\tint pos = 0;
\t\t\t\twhile (pos < n64_words)
\t\t\t\t{
\t\t\t\t\tuint32_t w1 = hle_words[2 * pos];
\t\t\t\t\tuint32_t command = (w1 >> 24) & 63;
\t\t\t\t\tint cmd_length = cmd_len_lut[command];
\t\t\t\t\tif (pos + cmd_length > n64_words)
\t\t\t\t\t{
\t\t\t\t\t\twhile (pos < n64_words)
\t\t\t\t\t\t{
\t\t\t\t\t\t\tcmd_data[2 * cmd_ptr + 0] = hle_words[2 * pos + 0];
\t\t\t\t\t\t\tcmd_data[2 * cmd_ptr + 1] = hle_words[2 * pos + 1];
\t\t\t\t\t\t\tcmd_ptr++;
\t\t\t\t\t\t\tpos++;
\t\t\t\t\t\t}
\t\t\t\t\t\tbreak;
\t\t\t\t\t}
\t\t\t\t\tif (command >= 8 && frontend)
\t\t\t\t\t\tfrontend->enqueue_command(cmd_length * 2, hle_words + 2 * pos);
\t\t\t\t\tif (RDP::Op(command) == RDP::Op::SyncFull)
\t\t\t\t\t{
\t\t\t\t\t\tif (synchronous && frontend)
\t\t\t\t\t\t\tfrontend->wait_for_timeline(frontend->signal_timeline());
\t\t\t\t\t\tif (nps64_gfx_hle_in_worker()) {
\t\t\t\t\t\t\tnps64_gfx_hle_mark_dp_intr();
\t\t\t\t\t\t} else {
\t\t\t\t\t\t\t*gfx_info.MI_INTR_REG |= DP_INTERRUPT;
\t\t\t\t\t\t\tgfx_info.CheckInterrupts();
\t\t\t\t\t\t}
\t\t\t\t\t}
\t\t\t\t\tpos += cmd_length;
\t\t\t\t}
\t\t\t\tif (cmd_cur == cmd_ptr)
\t\t\t\t{
\t\t\t\t\t*GET_GFX_INFO(DPC_START_REG) = *GET_GFX_INFO(DPC_CURRENT_REG) = *GET_GFX_INFO(DPC_END_REG);
\t\t\t\t\treturn;
\t\t\t\t}
\t\t\t}
\t\t\telse do'''
    assert s.count(old_hle) == 1
    s = s.replace(old_hle, new_hle, 1)
    p.write_text(s)


def _patch_rsp_core(core: Path) -> None:
    p = core / 'mupen64plus-core/src/device/rcp/rsp/rsp_core.c'
    s = p.read_text()
    if 'nps64_gfx_hle_finish' in s:
        return

    anchor_hdr = '#include "api/callbacks.h"\n'
    assert s.count(anchor_hdr) == 1
    helper = '''#include "api/callbacks.h"

void nps64_gfx_hle_arm(int armed);
int nps64_gfx_hle_pending(void);
unsigned nps64_gfx_hle_delay(void);
int nps64_gfx_hle_wait(void);

static struct rsp_core* s_async_gfx_sp = NULL;

void nps64_gfx_hle_finish(struct rsp_core* sp)
{
    if (!nps64_gfx_hle_pending())
        return;
    int dp_intr = nps64_gfx_hle_wait();
    if (!sp)
        sp = s_async_gfx_sp;
    s_async_gfx_sp = NULL;
    if (sp)
    {
        if (dp_intr)
            sp->mi->regs[MI_INTR_REG] |= MI_INTR_DP;
        if (sp->mi->regs[MI_INTR_REG] & MI_INTR_DP)
        {
            sp->mi->regs[MI_INTR_REG] &= ~MI_INTR_DP;
            if (sp->dp->dpc_regs[DPC_STATUS_REG] & DPC_STATUS_FREEZE) {
                sp->dp->do_on_unfreeze |= DELAY_DP_INT;
            } else {
                unsigned int dp_delay = 3000;
                const uint32_t* sp_evt = get_event(&sp->mi->r4300->cp0.q, SP_INT);
                cp0_update_count(sp->mi->r4300);
                if (sp_evt) {
                    int32_t rem = (int32_t)(*sp_evt - r4300_cp0_regs(&sp->mi->r4300->cp0)[CP0_COUNT_REG]);
                    if (rem > 0)
                        dp_delay = (unsigned int)rem + 3000;
                }
                add_interrupt_event(&sp->mi->r4300->cp0, DP_INT, dp_delay);
            }
        }
        protect_framebuffers(&sp->dp->fb);
    }
}
'''
    s = s.replace(anchor_hdr, helper, 1)

    replacements = [
        (
            'void poweron_rsp(struct rsp_core* sp)\n{\n    memset(sp->mem, 0, SP_MEM_SIZE);',
            'void poweron_rsp(struct rsp_core* sp)\n{\n    nps64_gfx_hle_finish(sp);\n    memset(sp->mem, 0, SP_MEM_SIZE);',
        ),
        (
            'void read_rsp_mem(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void read_rsp_mem(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void write_rsp_mem(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void write_rsp_mem(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void read_rsp_regs(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void read_rsp_regs(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void write_rsp_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void write_rsp_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void read_rsp_regs2(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void read_rsp_regs2(void* opaque, uint32_t address, uint32_t* value)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void write_rsp_regs2(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void write_rsp_regs2(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
        (
            'void do_SP_Task(struct rsp_core* sp)\n{\n    uint32_t save_pc = sp->regs2[SP_PC_REG] & ~0xfff;',
            'void do_SP_Task(struct rsp_core* sp)\n{\n    nps64_gfx_hle_finish(sp);\n    uint32_t save_pc = sp->regs2[SP_PC_REG] & ~0xfff;',
        ),
        (
            '''        rsp.doRspCycles(0xffffffff);
#if defined(PROFILE)
        timed_section_end(TIMED_SECTION_GFX);
#endif
        sp->regs2[SP_PC_REG] |= save_pc;
        new_frame();

        if (sp->mi->regs[MI_INTR_REG] & MI_INTR_DP)
        {
            sp->mi->regs[MI_INTR_REG] &= ~MI_INTR_DP;
            if (sp->dp->dpc_regs[DPC_STATUS_REG] & DPC_STATUS_FREEZE) {
                sp->dp->do_on_unfreeze |= DELAY_DP_INT;
            } else {
                cp0_update_count(sp->mi->r4300);
                add_interrupt_event(&sp->mi->r4300->cp0, DP_INT, 4000);
            }
        }
        sp_delay_time = 1000;

        protect_framebuffers(&sp->dp->fb);''',
            '''        nps64_gfx_hle_arm(1);
        rsp.doRspCycles(0xffffffff);
        nps64_gfx_hle_arm(0);
#if defined(PROFILE)
        timed_section_end(TIMED_SECTION_GFX);
#endif
        sp->regs2[SP_PC_REG] |= save_pc;
        new_frame();

        if (nps64_gfx_hle_pending())
        {
            s_async_gfx_sp = sp;
            sp_delay_time = nps64_gfx_hle_delay();
        }
        else
        {
            if (sp->mi->regs[MI_INTR_REG] & MI_INTR_DP)
            {
                sp->mi->regs[MI_INTR_REG] &= ~MI_INTR_DP;
                if (sp->dp->dpc_regs[DPC_STATUS_REG] & DPC_STATUS_FREEZE) {
                    sp->dp->do_on_unfreeze |= DELAY_DP_INT;
                } else {
                    cp0_update_count(sp->mi->r4300);
                    add_interrupt_event(&sp->mi->r4300->cp0, DP_INT, 4000);
                }
            }
            sp_delay_time = 1000;

            protect_framebuffers(&sp->dp->fb);
        }''',
        ),
        (
            'void rsp_interrupt_event(void* opaque)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;',
            'void rsp_interrupt_event(void* opaque)\n{\n    struct rsp_core* sp = (struct rsp_core*)opaque;\n    nps64_gfx_hle_finish(sp);',
        ),
    ]
    for old, new in replacements:
        assert s.count(old) == 1, f'Missing anchor in rsp_core.c: {old[:60]!r}'
        s = s.replace(old, new, 1)
    p.write_text(s)


def _patch_rdp_and_vi_and_libretro(core: Path) -> None:
    rdp_core = core / 'mupen64plus-core/src/device/rcp/rdp/rdp_core.c'
    s = rdp_core.read_text()
    if 'nps64_gfx_hle_finish' not in s:
        s = s.replace(
            '#include "plugin/plugin.h"\n',
            '#include "plugin/plugin.h"\nvoid nps64_gfx_hle_finish(struct rsp_core* sp);\n',
            1,
        )
        for old, new in [
            ('void poweron_rdp(struct rdp_core* dp)\n{', 'void poweron_rdp(struct rdp_core* dp)\n{\n    nps64_gfx_hle_finish(NULL);'),
            ('void read_dpc_regs(void* opaque, uint32_t address, uint32_t* value)\n{', 'void read_dpc_regs(void* opaque, uint32_t address, uint32_t* value)\n{\n    nps64_gfx_hle_finish(NULL);'),
            ('void write_dpc_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{', 'void write_dpc_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    nps64_gfx_hle_finish(NULL);'),
            ('void read_dps_regs(void* opaque, uint32_t address, uint32_t* value)\n{', 'void read_dps_regs(void* opaque, uint32_t address, uint32_t* value)\n{\n    nps64_gfx_hle_finish(NULL);'),
            ('void write_dps_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{', 'void write_dps_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)\n{\n    nps64_gfx_hle_finish(NULL);'),
            ('void rdp_interrupt_event(void* opaque)\n{', 'void rdp_interrupt_event(void* opaque)\n{\n    nps64_gfx_hle_finish(NULL);'),
        ]:
            assert s.count(old) == 1
            s = s.replace(old, new, 1)
        rdp_core.write_text(s)

    vi = core / 'mupen64plus-core/src/device/rcp/vi/vi_controller.c'
    s = vi.read_text()
    if 'nps64_gfx_hle_finish' not in s:
        s = s.replace(
            '#include "vi_controller.h"\n',
            '#include "vi_controller.h"\nstruct rsp_core;\nvoid nps64_gfx_hle_finish(struct rsp_core* sp);\n',
            1,
        )
        old = 'void vi_vertical_interrupt_event(void* opaque)\n{'
        assert s.count(old) == 1
        s = s.replace(old, 'void vi_vertical_interrupt_event(void* opaque)\n{\n    nps64_gfx_hle_finish(NULL);', 1)
        vi.write_text(s)

    libretro = core / 'libretro/libretro.c'
    s = libretro.read_text()
    if 'nps64_gfx_hle_shutdown' not in s:
        s = s.replace(
            'void retro_unload_game(void)\n{',
            'struct rsp_core;\nvoid nps64_gfx_hle_finish(struct rsp_core* sp);\nvoid nps64_gfx_hle_shutdown(void);\n\nvoid retro_unload_game(void)\n{\n    nps64_gfx_hle_finish(NULL);\n    nps64_gfx_hle_shutdown();',
            1,
        )
        s = s.replace(
            'void retro_reset (void)\n{',
            'void retro_reset (void)\n{\n    nps64_gfx_hle_finish(NULL);',
            1,
        )
        s = s.replace(
            'bool retro_serialize(void *data, size_t size)\n{',
            'bool retro_serialize(void *data, size_t size)\n{\n    nps64_gfx_hle_finish(NULL);',
            1,
        )
        libretro.write_text(s)


def patch(core):
    core = Path(core)
    _patch_parallel_hle(core)
    _patch_rdp_cpp(core)
    _patch_rsp_core(core)
    _patch_rdp_and_vi_and_libretro(core)
