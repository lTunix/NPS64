#include "cover_match.h"
#include "utf8.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <ctype.h>
#include <stdint.h>
void cover_title(const char *rom,char *out,size_t cap) {
    if(!cap)return;size_t n=strcspn(rom,"([");const char *dot=strrchr(rom,'.');
    if(dot&&(size_t)(dot-rom)<n)n=(size_t)(dot-rom);
    while(n&&rom[n-1]==' ')n--;if(n>=cap)n=cap-1;memcpy(out,rom,n);out[n]=0;
    char *article=strstr(out,", The");if(article&&(article[5]==0||article[5]==' ')){memmove(article,article+5,strlen(article+5)+1);char tmp[256];snprintf(tmp,sizeof(tmp),"The %s",out);snprintf(out,cap,"%s",tmp);}
}
static unsigned latin(unsigned c){
    if(c>=0xc0&&c<=0xc5)return 'a';if(c>=0xe0&&c<=0xe5)return 'a';
    if(c==0xc7||c==0xe7)return 'c';
    if((c>=0xc8&&c<=0xcb)||(c>=0xe8&&c<=0xeb))return 'e';
    if((c>=0xcc&&c<=0xcf)||(c>=0xec&&c<=0xef))return 'i';
    if(c==0xd1||c==0xf1)return 'n';
    if((c>=0xd2&&c<=0xd6)||(c>=0xf2&&c<=0xf6))return 'o';
    if((c>=0xd9&&c<=0xdc)||(c>=0xf9&&c<=0xfc))return 'u';
    return c;
}
static void normalized(const char *name,char out[256]) {
    char title[256];cover_title(name,title,sizeof(title));char *edition=strstr(title," - Collector's Edition");if(edition)*edition=0;
    size_t n=0;const char *p=title;
    while(*p&&n<255){
        const char *start=p;unsigned c=latin(nps64_utf8_next(&p));
        if(c<128){
            if(!isalnum((unsigned char)c))continue;
            if(tolower((unsigned char)c)=='t'&&(start==title||!isalnum((unsigned char)start[-1]))&&!strncasecmp(start,"the",3)&&!isalnum((unsigned char)start[3])){p=start+3;continue;}
            if((c=='a'||c=='A')&&!isalnum((unsigned char)*p))continue;
            out[n++]=(char)tolower((unsigned char)c);
        }else if(c>=0x3040&&c<=0x9fff&&c!=0x30fb){
            size_t bytes=(size_t)(p-start);if(bytes>255-n)break;memcpy(out+n,start,bytes);n+=bytes;
        }
    }
    out[n]=0;
    static const struct {const char *from,*to;} aliases[]={
{"waverace64kawasakijetski","waverace64"},
{"1080teneightysnowboarding","1080snowboarding"},
{"007goldeneye","goldeneye"},{"goldeneye007","goldeneye"},
{"dobutsunomori","doubutsunomori"},{"animalforest","doubutsunomori"},
{"スーパーマリオ64","supermario64"},
{"supermario64shindouedition","supermario64"},
{"mariostory","papermario"},{"マリオストーリー","papermario"},
{"biohazard2","residentevil2"},{"バイオハザード2","residentevil2"},
{"blastdozer","blastcorps"},{"ブラストドーザー","blastcorps"},
{"bombermanheromirianoujoosukue","bombermanhero"},
{"banjotokazooienodaibouken","banjokazooie"},
{"banjotokazooienodaibouken2","banjotooie"},
{"akumajoudraculamokushirokurealactionadventure","castlevania"},
{"akumajoudraculamokushirokugaidenlegendofcornell","castlevanialegacyofdarkness"},
{"zeldanodensetsutokinoocarina","legendofzeldaocarinaoftime"},
{"ゼルダの伝説時のオカリナ","legendofzeldaocarinaoftime"},
{"zeldanodensetsumujuranokamen","legendofzeldamajorasmask"},
{"zeldanodensetsu2mujuranokamen","legendofzeldamajorasmask"},
{"ゼルダの伝説ムジュラの仮面","legendofzeldamajorasmask"},
    };
    for(unsigned i=0;i<sizeof aliases/sizeof *aliases;i++)if(!strcmp(out,aliases[i].from)){snprintf(out,256,"%s",aliases[i].to);break;}
}
enum {US=1,EU=2,JP=4,FR=8,DE=16,ES=32,IT=64,BR=128,AU=256,CA=512,CN=1024,KR=2048,NL=4096,SE=8192};
static bool token(const char *p,size_t n,const char *name){while(n&&*p==' '){p++;n--;}while(n&&p[n-1]==' ')n--;return strlen(name)==n&&!strncasecmp(p,name,n);}
static unsigned regions(const char *name){
    static const struct {const char *name;unsigned mask;} tags[]={
        {"USA",US},{"U",US},{"Europe",EU},{"E",EU},{"Japan",JP},{"J",JP},{"JU",JP|US},
        {"France",FR},{"F",FR},{"Germany",DE},{"G",DE},{"D",DE},{"Spain",ES},{"S",ES},
        {"Italy",IT},{"I",IT},{"Brazil",BR},{"Brasil",BR},{"B",BR},{"Australia",AU},{"A",AU},
        {"Canada",CA},{"China",CN},{"Korea",KR},{"Netherlands",NL},{"Sweden",SE},{"World",US|EU|JP}
    };
    unsigned mask=0;
    for(const char *p=name;*p;p++)if(*p=='('||*p=='['){
        char close=*p=='('?')':']';const char *end=strchr(p+1,close);if(!end)break;const char *part=p+1;
        while(part<end){const char *comma=memchr(part,',',(size_t)(end-part));const char *stop=comma?comma:end;
            for(unsigned i=0;i<sizeof tags/sizeof *tags;i++)if(token(part,(size_t)(stop-part),tags[i].name))mask|=tags[i].mask;
            if(!comma)break;part=comma+1;
        }p=end;
    }
    return mask;
}
static unsigned languages(const char *name){
    static const char *tags[]={"En","Es","Ja","Fr","De","Pt","It","Nl","Sv","Zh","Ko"};unsigned bits=0;
    for(const char *p=name;*p;p++)if(*p=='('){const char *end=strchr(p+1,')');if(!end)break;const char *part=p+1;
        while(part<end){const char *comma=memchr(part,',',(size_t)(end-part));const char *stop=comma?comma:end;
            for(unsigned i=0;i<sizeof tags/sizeof *tags;i++)if(token(part,(size_t)(stop-part),tags[i]))bits|=1u<<i;
            if(!comma)break;part=comma+1;
        }p=end;
    }
    return bits;
}
static unsigned country(unsigned code){switch(code){case 'J':return JP;case 'F':return FR;case 'D':return DE;case 'S':return ES;case 'I':return IT;case 'B':return BR;case 'U':return AU;case 'P':case 'X':case 'Y':return EU;case 'E':return US;case 'K':return KR;case 'W':return SE;default:return 0;}}
static unsigned inferred_language(unsigned r){if(r&JP)return 4;if(r&FR)return 8;if(r&DE)return 16;if(r&ES)return 2;if(r&BR)return 32;if(r&IT)return 64;if(r&(US|AU|CA))return 1;return 0;}
static bool match_region(const char *catalog,const char *rom,unsigned wanted,char *filename,size_t cap){
    if(!catalog||!rom||!filename||!cap)return false;char target[256];normalized(rom,target);if(!*target)return false;
    int best=-1;unsigned requested_languages=languages(rom);if(!requested_languages)requested_languages=inferred_language(wanted);
    const unsigned european=EU|FR|DE|ES|IT|NL|SE;
    for(const char *p=catalog;*p;){
        const char *end=strchr(p,'\n');size_t n=end?(size_t)(end-p):strlen(p);while(n&&p[n-1]=='\r')n--;char line[256],key[256];
        if(n>0&&n<sizeof line&&n<cap){memcpy(line,p,n);line[n]=0;normalized(line,key);
            if(!strstr(line,"(Debug")&&!strstr(line,"(Beta")&&!strstr(line,"(Proto")&&!strstr(line,"(Demo)")&&!strstr(line,"(Kiosk)" )&&!strcmp(target,key)){
                unsigned r=regions(line),lang=languages(line);if(!lang)lang=inferred_language(r);
                int score=(r&US?100:r&EU?90:r&JP?50:0)+(strstr(line,"(Rev")?0:2);
                if(strstr(line,"(GameCube)")||strstr(line,"(Wii Virtual Console)"))score-=200;
                if(wanted&&r==wanted)score+=1000;else if(r&wanted)score+=900;
                else if((wanted&european)&&(r&european))score+=((wanted&~EU)&&(r&EU))?700:300;
                if((wanted&AU)&&(r&EU))score+=500;
                for(unsigned bit=0;bit<11;bit++)if((requested_languages&lang)&(1u<<bit))score+=40;
                if(strstr(rom,"Shindou")&&strstr(line,"Shindou"))score+=200;
                if(score>best){best=score;snprintf(filename,cap,"%s",line);}
            }
        }if(!end)break;p=end+1;
    }return best>=0;
}
bool cover_match(const char *catalog,const char *rom,char *filename,size_t cap){return match_region(catalog,rom,rom?regions(rom):0,filename,cap);}
bool cover_match_header(const char *catalog,const char *database,const char *key,char *filename,size_t cap){
    if(!database||!key||strlen(key)!=20||key[8]!='-'||key[17]!='-')return false;
    for(unsigned i=0;i<20;i++)if(i!=8&&i!=17&&!isxdigit((unsigned char)key[i]))return false;
    for(const char *p=database;*p;){const char *end=strchr(p,'\n');size_t n=end?(size_t)(end-p):strlen(p);
        if(n>21&&p[20]=='|'&&!strncasecmp(p,key,20)){
            char title[256];if(n-21>=sizeof title)return false;memcpy(title,p+21,n-21);title[n-21]=0;
            unsigned code=0;if(sscanf(key+18,"%2x",&code)!=1)return false;
            unsigned wanted=country(code);return match_region(catalog,title,wanted?wanted:regions(title),filename,cap);
        }if(!end)break;p=end+1;
    }return false;
}
static bool cover_url_at(const char *name,const char *base,char *url,size_t cap) {
    size_t n=strlen(base);if(cap<=n)return false;memcpy(url,base,n);
    if(strchr(name,'/')||strchr(name,'\\')||strstr(name,".."))return false;
    const char hex[]="0123456789ABCDEF";
    for(const unsigned char *p=(const unsigned char*)name;*p;p++) {
        bool plain=isalnum(*p)||strchr("-._~",*p);size_t bytes=plain?1:3;if(n+bytes>=cap)return false;
        if(plain)url[n++]=(char)*p;else{url[n++]='%';url[n++]=hex[*p>>4];url[n++]=hex[*p&15];}
    }url[n]=0;return true;
}
bool cover_url(const char *name,char *url,size_t cap){return cover_url_at(name,"https://thumbnails.libretro.com/Nintendo%20-%20Nintendo%2064/Named_Boxarts/",url,cap);}
bool cover_url_fallback(const char *name,char *url,size_t cap){return cover_url_at(name,"https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_64/master/Named_Boxarts/",url,cap);}
void cover_key(const char *rom,char out[17]) {uint64_t h=UINT64_C(14695981039346656037);for(const unsigned char *p=(const unsigned char*)rom;*p;p++)h=(h^*p)*UINT64_C(1099511628211);snprintf(out,17,"%016llx",(unsigned long long)h);}
