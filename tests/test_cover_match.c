#include "cover_match.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
    FILE *f=fopen("assets/cover-catalog.txt","rb");assert(f);char *catalog=calloc(1,256*1024);assert(catalog);assert(fread(catalog,1,256*1024-1,f)>0);fclose(f);
    const char *roms[]={"007 - GoldenEye (USA).n64","Legend of Zelda, The - Ocarina of Time (E) (GC) [!].z64","Legend of Zelda, The - Majora's Mask - Collector's Edition (E) (GC) [!].z64","Mario Kart 64 (E) (V1.0) [!].z64","Mario Tennis (E) (VC).z64","Resident Evil 2 (USA) (Rev A).n64","Super Mario 64 (Europe) (En,Fr,De).n64"};
    for(unsigned i=0;i<sizeof(roms)/sizeof(*roms);i++){char file[256],url[1024];bool ok=cover_match(catalog,roms[i],file,sizeof(file));printf("%s -> %s\n",roms[i],ok?file:"unmatched");assert(ok);if(ok){assert(cover_url(file,url,sizeof(url)));assert(!strchr(url,' '));assert(!strstr(url,"%0D"));assert(strstr(file,i==0||i==5?"(USA)":"(Europe)"));assert(!strstr(file,"(Debug)"));}}
    char result[256];assert(cover_match(catalog,"Wave Race 64 (USA) (Rev A).n64",result,sizeof(result)));assert(!strcmp(result,"Wave Race 64 - Kawasaki Jet Ski (USA).png"));assert(cover_match(catalog,"Wave Race 64 (Europe).z64",result,sizeof(result)));assert(!strcmp(result,"Wave Race 64 - Kawasaki Jet Ski (Europe) (En,De).png"));assert(cover_match(catalog,"1080 TenEighty Snowboarding (Japan, USA) (En,Ja).n64",result,sizeof(result)));assert(!strcmp(result,"1080 Snowboarding (Japan, USA) (En,Ja).png"));cover_title("Legend of Zelda, The (E) [!].n64",result,sizeof(result));assert(!strcmp(result,"The Legend of Zelda"));
    assert(!cover_match(catalog,"Totally Unknown Game (USA).n64",result,sizeof(result)));assert(!cover_url("../escape.png",result,sizeof(result)));assert(!cover_url("folder/file.png",result,sizeof(result)));assert(!cover_url("file.png",result,2));
    const char *regional[][2]={
      {"Super Mario 64 (J).n64","(Japan)"},
      {"スーパーマリオ64 (Japan).z64","(Japan)"},
      {"Biohazard 2 (J).n64","(Japan)"},
      {"Resident Evil 2 (Japan).n64","(Japan)"},
      {"Zelda no Densetsu - Toki no Ocarina (J).n64","(Japan)"},
      {"Pokemon Snap (France).n64","(France)"},
      {"Pokemon Snap (F).n64","(France)"},
      {"Pokemon Snap (Germany).n64","(Germany)"},
      {"Pokemon Snap (G).n64","(Germany)"},
      {"Pokemon Snap (Spain).n64","(Spain)"},
      {"Pokemon Snap (Italy).n64","(Italy)"},
      {"F1 Racing Championship (Brazil).n64","(Brazil)"},
      {"Mario Kart 64 (Europe) (En,Fr,De).n64","(Europe)"}
    };
    for(unsigned i=0;i<sizeof regional/sizeof *regional;i++){assert(cover_match(catalog,regional[i][0],result,sizeof result));assert(strstr(result,regional[i][1]));}
    assert(!cover_match(catalog,"??? (Japan).n64",result,sizeof result));
    assert(!cover_match(catalog,"未知のゲーム (Japan).n64",result,sizeof result));
    const char *unicode_catalog="未知のゲーム (Japan).png\nOther (USA).png\n";
    assert(cover_match(unicode_catalog,"未知のゲーム (Japan).n64",result,sizeof result)&&!strcmp(result,"未知のゲーム (Japan).png"));
    assert(!cover_match(unicode_catalog,"別のゲーム (Japan).n64",result,sizeof result));
    const char *choices="Example (Europe) (De).png\nExample (Europe) (Fr).png\nExample (Europe) (En).png\n";
    assert(cover_match(choices,"Example (Europe) (Fr).n64",result,sizeof result)&&strstr(result,"(Fr)"));
    assert(cover_url_fallback("ポケモン (Japan).png",result,sizeof result));assert(strstr(result,"raw.githubusercontent.com")&&strstr(result,"%E3"));
    const char *index="635a2bff-8b022326-4a|Super Mario 64 (J)\n";
    assert(cover_match_header(catalog,index,"635A2BFF-8B022326-4A",result,sizeof result)&&strstr(result,"(Japan)"));
    assert(!cover_match_header(catalog,index,"rom-635a2bff8b022326",result,sizeof result));
    assert(!cover_match_header(catalog,index,"635a2bff-8b022326-45",result,sizeof result));
    char a[17],b[17];cover_key("Mario.n64",a);cover_key("Mario.n64",b);assert(!strcmp(a,b));cover_key("Mario.z64",b);assert(strcmp(a,b));free(catalog);puts("PASS: cover titles, legacy names, regions, URL escaping, unknown games and stable cache keys");
}
