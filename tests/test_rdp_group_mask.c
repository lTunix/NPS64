#include "rdp_group_mask.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
int main(void){
    assert(nps64_rdp_group_mask(0)==0);
    for(unsigned n=1;n<32;n++){
        uint32_t mask=nps64_rdp_group_mask(n);
        assert(mask==((UINT32_C(1)<<n)-1));
        for(unsigned bit=0;bit<32;bit++)assert(!!(mask&(UINT32_C(1)<<bit))==(bit<n));
    }
    assert(nps64_rdp_group_mask(16)==0xffff);
    assert(nps64_rdp_group_mask(31)==0x7fffffff);
    assert(nps64_rdp_group_mask(32)==UINT32_MAX);
    assert(nps64_rdp_group_mask(33)==UINT32_MAX);
    assert(nps64_rdp_group_mask(UINT_MAX)==UINT32_MAX);
    puts("PASS RDP group masks: original batches identical; full 1024-primitive batch selects all 32 groups without undefined shifts");
    return 0;
}
