#include "ui_font.h"
#include "i18n.h"
#include <assert.h>
static void decode(const char *s,unsigned expected){const char *start=s;assert(nps64_utf8_next(&s)==expected);assert(s>start);}
int main(void){
 decode("日",0x65e5);decode("ç",0xe7);decode("😀",0x1f600);
 decode("\xc0\xaf",'?');decode("\xe3",'?');decode("\xe3\x81",'?');decode("\xed\xa0\x80",'?');decode("\xf4\x90\x80\x80",'?');
 unsigned char *font=nps64_font_load("build/stage/ui-font.bin");assert(font);
 for(unsigned lang=0;lang<NPS64_LANGUAGE_COUNT;lang++){
  nps64_language_set(lang);assert(nps64_language()==lang);
  assert(nps64_language_name(lang)[0]);
  const char *p=nps64_tr("Configuracion");
  while(*p){unsigned c=nps64_utf8_next(&p);assert(nps64_font_u32(nps64_font_record(font,c))==c);}
 }
 static const struct {const char *es,*en,*ja,*fr,*de,*pt;} rows[]={
#include "i18n_strings.inc"
 };
 for(unsigned i=0;i<sizeof rows/sizeof *rows;i++)for(unsigned lang=0;lang<6;lang++){
  const char *texts[]={rows[i].es,rows[i].en,rows[i].ja,rows[i].fr,rows[i].de,rows[i].pt};
  const char *p=texts[lang];
  while(*p){unsigned c=nps64_utf8_next(&p);assert(nps64_font_u32(nps64_font_record(font,c))==c);}
 }
 nps64_language_set(999);assert(nps64_language()==NPS64_LANG_ENGLISH);
 assert(!strcmp(nps64_tr_language("Configuracion",999),"Settings"));
 assert(!strcmp(nps64_tr("Unknown ROM name"),"Unknown ROM name"));
 /* Truncated, legacy and unsorted atlases must fall back safely. */
 FILE *f=fopen("build/test-invalid-font.bin","wb");assert(f);fwrite("UIF1",1,4,f);fclose(f);assert(!nps64_font_load("build/test-invalid-font.bin"));
 f=fopen("build/test-invalid-font.bin","wb");assert(f);fwrite(font,1,32,f);fclose(f);assert(!nps64_font_load("build/test-invalid-font.bin"));
 remove("build/test-invalid-font.bin");free(font);
 puts("PASS UTF-8 decoding, six locale glyph coverage, language fallback, truncated atlas rejection");return 0;
}
