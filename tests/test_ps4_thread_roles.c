#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <assert.h>
#include <stdio.h>
#include <orbis/libkernel.h>
struct FakeThread {uint64_t mask;int32_t priority;};
static struct FakeThread main_thread={0x3f,700},rdp={0x3f,700},compiler={0x3f,450};static OrbisPthread current=&main_thread;static unsigned changes;
OrbisPthread scePthreadSelf(void){return current;}
int32_t scePthreadGetaffinity(OrbisPthread t,uint64_t*out){*out=t->mask;return 0;}
int32_t scePthreadGetprio(OrbisPthread t,int32_t*out){*out=t->priority;return 0;}
int32_t scePthreadSetprio(OrbisPthread t,int32_t priority){t->priority=priority;changes++;return 0;}
int32_t scePthreadSetaffinity(OrbisPthread t,uint64_t mask){assert(mask&&(mask&~UINT64_C(0x3f))==0);t->mask=mask;changes++;return 0;}
void nps64_log(const char*fmt,...){(void)fmt;}
extern void nps64_game_threads_enter(void),nps64_game_cpu_enter(void),nps64_game_threads_leave(void),nps64_rdp_thread_enter(void),nps64_background_compiler_enter(void);
int main(void){
 nps64_rdp_thread_enter();nps64_background_compiler_enter();assert(!changes);
 nps64_game_threads_enter();assert(!changes&&main_thread.mask==0x3f&&main_thread.priority==700);
 current=&rdp;nps64_rdp_thread_enter();assert(rdp.mask==8&&rdp.priority==450);
 current=&compiler;nps64_background_compiler_enter();assert(compiler.mask==0x30&&compiler.priority==700);
 current=&main_thread;nps64_game_cpu_enter();assert(main_thread.mask==4&&main_thread.priority==450);
 nps64_game_threads_leave();assert(main_thread.mask==0x3f&&main_thread.priority==700);
 unsigned before=changes;nps64_game_threads_leave();nps64_rdp_thread_enter();nps64_background_compiler_enter();assert(changes==before);
 main_thread.mask=3;nps64_game_threads_enter();nps64_game_cpu_enter();assert(changes==before);
 puts("PASS thread roles: driver pools retain full parent mask, distinct emulation/RDP/compiler roles, complete menu restoration, unavailable-core fallback");
}
