#include "next_options.h"
#include <assert.h>
int main(void) {
 const char *k="mupen64plus-parallel-rdp-synchronous";
 assert(!strcmp(nps64_next_option_value(k,"enabled"),"True"));
 assert(!strcmp(nps64_next_option_value(k,"disabled"),"False"));
 assert(!strcmp(nps64_next_option_value(k,"True"),"True"));
 assert(!nps64_next_option_value(k,0));
 assert(!strcmp(nps64_next_option_value("mupen64plus-parallel-rdp-downscaling","disable"),"disable"));
 assert(!strcmp(nps64_next_option_value("parallel-n64-parallel-rdp-synchronous","enabled"),"enabled"));
 assert(!strcmp(nps64_next_option_value("mupen64plus-pak1","memory"),"memory"));
 return 0;
}
