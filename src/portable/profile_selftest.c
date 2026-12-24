/* Synthetic settings file only: writes must replace a key where it is read. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "host.h"
#include "win32hle.h"
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,NULL}};
const uint32_t recomp_dispatch_count=0;
static int failures;
static char path[]="/tmp/pod-profile-XXXXXX";
static uint32_t file;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c); failures++; } } while(0)
static uint32_t text(const char *s) { return s?hle_guest_strdup(s):0; }
static uint32_t put(const char *section,const char *key,const char *value) {
    uint32_t a[4]={text(section),text(key),text(value),file};
    return hle_call_guest(hle_resolve("WritePrivateProfileStringA"),4,a);
}
static int is(const char *section,const char *key,const char *value) {
    static uint32_t buffer; if (!buffer) buffer=hle_va(hle_alloc(256));
    uint32_t a[6]={text(section),text(key),text("missing"),buffer,256,file};
    hle_call_guest(hle_resolve("GetPrivateProfileStringA"),6,a);
    return !strcmp(hle_ptr(buffer),value);
}
static void content(const char *s) { FILE *f=fopen(path,"w"); fputs(s,f); fclose(f); }
static int same(const char *s) {
    char b[1024]; FILE *f=fopen(path,"r"); size_t n=fread(b,1,sizeof b-1,f); b[n]=0; fclose(f);
    if (strcmp(b,s)) fprintf(stderr,"got:\n%s---\n",b);
    return !strcmp(b,s);
}
int main(void) {
    int fd=mkstemp(path); if (fd<0) return 1; close(fd);
    recomp_host_init(); file=text(path);
    /* A second write of a key is the one read back, and nothing is appended. */
    content("[GAME]\nLanguage=English\nLevel=0\n\n[OTHER]\nLevel=7\n");
    CHECK(put("GAME","Level","1")==1); CHECK(put("game","level","2")==1);
    CHECK(is("GAME","Level","2")); CHECK(is("OTHER","Level","7"));
    CHECK(same("[GAME]\nLanguage=English\nlevel=2\n\n[OTHER]\nLevel=7\n"));
    /* A new key joins the section the reader uses, not a second one. */
    CHECK(put("GAME","Volume","50")==1); CHECK(is("GAME","Volume","50"));
    CHECK(same("[GAME]\nLanguage=English\nlevel=2\nVolume=50\n\n[OTHER]\nLevel=7\n"));
    CHECK(put("OTHER","Name","x")==1); CHECK(put("NEW","A","1")==1); CHECK(is("NEW","A","1"));
    CHECK(same("[GAME]\nLanguage=English\nlevel=2\nVolume=50\n\n[OTHER]\nLevel=7\nName=x\n[NEW]\nA=1\n"));
    /* A null value removes the key, a null key the section. */
    CHECK(put("GAME","Volume",NULL)==1); CHECK(is("GAME","Volume","missing"));
    CHECK(put("OTHER",NULL,NULL)==1); CHECK(is("OTHER","Name","missing")); CHECK(is("NEW","A","1"));
    /* Repeated sections of the earlier append-only writer: the first counts. */
    content("[GAME]\nA=1\n[GAME]\nLevel=1\n[GAME]\nLevel=2"); 
    CHECK(put("GAME","Level","3")==1); CHECK(is("GAME","Level","3"));
    /* No final newline, and no file at all. */
    content("[GAME]\nA=1"); CHECK(put("GAME","B","2")==1); CHECK(same("[GAME]\nA=1\nB=2\n"));
    unlink(path); CHECK(put("GAME","A","1")==1); CHECK(same("[GAME]\nA=1\n"));
    unlink(path);
    if (!failures) puts("profile: PASS");
    return failures!=0;
}
