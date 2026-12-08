/* Experimental Conker thread placement; caller enables it only for that ROM.
 * Audio priority stays ahead; restore the menu thread when the session ends. */
#include <orbis/libkernel.h>
#include <stdint.h>
#include <stdbool.h>
#include "log.h"
/* The SDK's scePthreadSetaffinity declaration omits its return type/arguments. */
extern int32_t nps64_get_thread_affinity(OrbisPthread,uint64_t*) __asm__("scePthreadGetaffinity");
extern int32_t nps64_set_thread_affinity(OrbisPthread,uint64_t) __asm__("scePthreadSetaffinity");
static uint64_t original_mask;
static int32_t original_priority;
static bool active;
static void assign(const char *role,uint64_t mask,int32_t priority){
    OrbisPthread self=scePthreadSelf();uint64_t after_mask=0;int32_t after_priority=-1;
    int32_t affinity=mask?nps64_set_thread_affinity(self,mask):0;
    int32_t scheduling=scePthreadSetprio(self,priority);
    nps64_get_thread_affinity(self,&after_mask);scePthreadGetprio(self,&after_priority);
    nps64_log("[thread-role] role=%s requested_mask=0x%llx actual_mask=0x%llx priority=%d affinity_result=%d priority_result=%d\n",role,(unsigned long long)mask,(unsigned long long)after_mask,after_priority,affinity,scheduling);
}
void nps64_game_threads_enter(void){
    OrbisPthread self=scePthreadSelf();
    if(__atomic_load_n(&active,__ATOMIC_ACQUIRE))return;
    if(nps64_get_thread_affinity(self,&original_mask)||scePthreadGetprio(self,&original_priority))return;
    if(!(original_mask&(UINT64_C(1)<<2))||!(original_mask&(UINT64_C(1)<<3)))return;
    __atomic_store_n(&active,true,__ATOMIC_RELEASE);
    /* Prepare role policy before GPU creation, while its parent still has
     * the full mask. Pin emulation only after driver/helper pools exist. */
}
void nps64_game_cpu_enter(void){
    if(__atomic_load_n(&active,__ATOMIC_ACQUIRE))assign("emulation",UINT64_C(1)<<2,original_priority<450?original_priority:450);
}
void nps64_game_threads_leave(void){
    if(!__atomic_exchange_n(&active,false,__ATOMIC_ACQ_REL))return;
    assign("restore-menu",original_mask,original_priority);
}
void nps64_rdp_thread_enter(void){
    if(__atomic_load_n(&active,__ATOMIC_ACQUIRE))assign("rdp",UINT64_C(1)<<3,450);
}
void nps64_background_compiler_enter(void){
    if(__atomic_load_n(&active,__ATOMIC_ACQUIRE)){
        /* Keep LLVM/ACO's working set on the other Jaguar L2 cluster. */
        uint64_t mask=original_mask&UINT64_C(0x30);
        if(!mask)mask=original_mask&~UINT64_C(0x0c);
        assign("shader-compiler",mask,700);
    }
}
void nps64_triangle_worker_enter(unsigned index){
    if(__atomic_load_n(&active,__ATOMIC_ACQUIRE)){
        /* Core 1: gfx_hle (2), Core 0: vtx_worker (1),
         * Core 4: triangle_batch 0 (0) so none contend with Core 2/3. */
        uint64_t preferred=index==2?UINT64_C(0x02):(index==1?UINT64_C(0x01):(index==0?UINT64_C(0x10):UINT64_C(0x20)));
        uint64_t mask=original_mask&preferred;
        if(!mask)mask=original_mask&UINT64_C(0x03);
        if(!mask)mask=original_mask&~UINT64_C(0x0c);
        assign("triangle-worker",mask,450);
    }
}
