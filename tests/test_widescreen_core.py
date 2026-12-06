"""Exercise actual patched VI application/restoration with both projection profiles."""
from pathlib import Path
s=Path('build/gpu-game-test/core/mupen64plus-core/src/main/cheat.c').read_text()
definitions=s[s.index('typedef struct cheat_code'):s.index('/* private functions */')]
helpers=s[s.index('static uint16_t read_address_16bit'):s.index('static cheat_t *find_or_create_cheat')]
apply=s[s.index('void cheat_apply_cheats('):s.index('void cheat_delete_all(')]
prefix=r'''
#include "widescreen.h"
#include <stdlib.h>
#include <assert.h>
#include "main/list.h"
#define S8 3
#define S16 2
#define CHEAT_CODE_MAGIC_VALUE UINT32_C(0xdead0000)
#define ENTRY_BOOT 0
#define ENTRY_VI 1
struct ram {void *dram;size_t dram_size;};
struct r4300_core {struct ram *rdram;};
struct cheat_ctx {struct list_head active_cheats;};
static unsigned invalidates;
static void invalidate_r4300_cached_code(struct r4300_core*c,uint32_t a,unsigned n){(void)c;(void)a;(void)n;invalidates++;}
static int event_gameshark_active(void){return 0;}
'''
suffix=r'''
int main(void){
 struct ram ram={calloc(1,8*1024*1024),8*1024*1024};assert(ram.dram);struct r4300_core cpu={&ram};
 for(unsigned p=0;p<2;p++){
  memset(ram.dram,0,ram.dram_size);struct cheat_ctx ctx;INIT_LIST_HEAD(&ctx.active_cheats);
  cheat_t wide={.name="cheat_4096",.enabled=1};INIT_LIST_HEAD(&wide.cheat_codes);list_add_tail(&wide.list,&ctx.active_cheats);
  cheat_code_t codes[16]={0};uint16_t original[16]={0};unsigned n=0;const char*text=nps64_wide_profiles[p].code;
  while(*text){unsigned a,v;int used=0;assert(sscanf(text,"%x %x %n",&a,&v,&used)==2&&used>0&&n<16);text+=used;codes[n].address=a;codes[n].value=v;codes[n].old_value=CHEAT_CODE_MAGIC_VALUE;list_add_tail(&codes[n].list,&wide.cheat_codes);n++;}
  /* A selected profile must not capture uninitialized zero memory at startup. */
  cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  for(unsigned i=0;i<n;i++)assert(codes[i].old_value==CHEAT_CODE_MAGIC_VALUE);
  for(unsigned i=0;i<n;i++)if((codes[i].address>>24)==0x81)update_address_16bit(&cpu,codes[i].address,(uint16_t)(0x3faa+i));
  for(unsigned i=0;i<n;i++)if((codes[i].address>>24)==0xd1)update_address_16bit(&cpu,codes[i].address,codes[i].value);
  for(unsigned i=0;i<n;i++)original[i]=read_address_16bit(&cpu,codes[i].address);
  for(unsigned repeat=0;repeat<20;repeat++){
   wide.enabled=1;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
   for(unsigned i=0;i<n;i++)if((codes[i].address>>24)==0x81)assert(read_address_16bit(&cpu,codes[i].address)==(uint16_t)codes[i].value);
   /* Toggle repeatedly while paused: no VI and no loss of originals. */
   wide.enabled=0;wide.enabled=1;wide.enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
   for(unsigned i=0;i<n;i++)assert(read_address_16bit(&cpu,codes[i].address)==original[i]);
  }
  wide.enabled=1;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  update_address_16bit(&cpu,codes[0].address,0x1234);wide.enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  assert(read_address_16bit(&cpu,codes[0].address)==0x1234);
  wide.enabled=1;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);assert(read_address_16bit(&cpu,codes[0].address)==0x1234);
  /* An unpatched state can be patched again; a patched state retains its originals. */
  update_address_16bit(&cpu,codes[0].address,original[0]);cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  wide.enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);assert(read_address_16bit(&cpu,codes[0].address)==original[0]);
  list_del(&wide.list);
 }
 /* Regression: the old angle multiplier hid objects at the mansion's 60 FOV.
  * Exercise real zero instructions, a legacy state and a first-loaded new
  * state. No pre-existing restore cache may be required. */
 {
  static const uint32_t sites[]={0x27d55c,0x27d560,0x27d58c,0x27d590,0x27d594,0x27d5b0,0x27bd20,0x27bd24};
  static const uint32_t original[]={0x3c014700,0x44819000,0x00000000,0xa7a9000c,0x97aa000c,0x46002187,0x8fa70034,0x46809120};
  static const uint32_t patched[]={0x3c014700,0x44819000,0x3c01bfe3,0x312affff,0x44819000,0x46122182,0x3c073fe3,0x46809120};
  memset(ram.dram,0,ram.dram_size);
  struct cheat_ctx ctx;INIT_LIST_HEAD(&ctx.active_cheats);
  cheat_t wide={.name="cheat_4096",.enabled=1};INIT_LIST_HEAD(&wide.cheat_codes);list_add_tail(&wide.list,&ctx.active_cheats);
  cheat_code_t codes[16]={0};unsigned n=0;const char *text=nps64_wide_profiles[0].code;
  while(*text){unsigned a,v;int used=0;assert(sscanf(text,"%x %x %n",&a,&v,&used)==2&&used>0&&n<16);text+=used;codes[n].address=a;codes[n].value=v;codes[n].old_value=CHEAT_CODE_MAGIC_VALUE;list_add_tail(&codes[n].list,&wide.cheat_codes);n++;}
  cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  for(unsigned i=0;i<n;i++)assert(codes[i].old_value==CHEAT_CODE_MAGIC_VALUE);
  for(unsigned i=0;i<8;i++)memcpy((char*)ram.dram+sites[i],&original[i],4);
  update_address_16bit(&cpu,0x8127d55e,0x47e0);
  update_address_16bit(&cpu,0x8127bd20,0x3c07);update_address_16bit(&cpu,0x8127bd22,0x3fe3);
  wide.enabled=0;wide.was_enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  for(unsigned i=0;i<8;i++){uint32_t actual;memcpy(&actual,(char*)ram.dram+sites[i],4);assert(actual==original[i]);}
  for(unsigned repeat=0;repeat<20;repeat++){
   wide.enabled=1;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
   for(unsigned i=0;i<8;i++){uint32_t actual;memcpy(&actual,(char*)ram.dram+sites[i],4);assert(actual==patched[i]);}
   wide.enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
   for(unsigned i=0;i<8;i++){uint32_t actual;memcpy(&actual,(char*)ram.dram+sites[i],4);assert(actual==original[i]);}
  }
  for(unsigned i=0;i<8;i++)memcpy((char*)ram.dram+sites[i],&patched[i],4);
  for(unsigned i=0;i<n;i++)codes[i].old_value=CHEAT_CODE_MAGIC_VALUE;
  wide.was_enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  for(unsigned i=0;i<8;i++){uint32_t actual;memcpy(&actual,(char*)ram.dram+sites[i],4);assert(actual==original[i]);}
  wide.enabled=1;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  uint32_t replacement=0x12345678;memcpy((char*)ram.dram+0x27d590,&replacement,4);
  cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);wide.enabled=0;cheat_apply_cheats(&ctx,&cpu,ENTRY_VI);
  uint32_t actual;memcpy(&actual,(char*)ram.dram+0x27d590,4);assert(actual==replacement);
 }
 assert(invalidates>0);free(ram.dram);puts("PASS live widescreen core: both profiles, mansion NOPs, legacy/patched states, live restore and overlay replacement");
}
'''
Path('build/widescreen-36/test-core.c').write_text(prefix+definitions+helpers+apply+suffix)
