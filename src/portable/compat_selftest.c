/* The disc is read-only; the installed game's drive is not. No game data. */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "compat.h"
#include "host.h"
#include "win32hle.h"
static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c); failures++; } } while(0)
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0,0}};
const uint32_t recomp_dispatch_count=0;
static uint32_t open_guest(const char *path,uint32_t access,uint32_t disposition) {
    char *name=hle_alloc(64); snprintf(name,64,"%s",path);
    uint32_t a[7]={hle_va(name),access,0,0,disposition,0x80,0};
    uint32_t file=hle_call_guest(hle_resolve("CreateFileA"),7,a);
    if (file!=0xffffffffu) hle_call_guest(hle_resolve("CloseHandle"),1,&file);
    hle_free(name); return file;
}
int main(void) {
    char folder[]="/tmp/pod-compat-XXXXXX",file[64];
    if (!mkdtemp(folder)) return 1;
    snprintf(file,sizeof file,"%s/Pod.tmp",folder);
    pod_compat_register(0,16); recomp_host_init(); pod_compat_bind();
    hle_set_drive('C',folder); hle_set_drive('D',folder);
    CHECK(open_guest("D:\\Pod.tmp",0x40000000u,2)==0xffffffffu);
    CHECK(hle_call_guest(hle_resolve("GetLastError"),0,NULL)==19);
    CHECK(access(file,F_OK)!=0);
    CHECK(open_guest("C:\\Pod.tmp",0x40000000u,2)!=0xffffffffu && access(file,F_OK)==0);
    CHECK(open_guest("D:\\Pod.tmp",0x80000000u,3)!=0xffffffffu);
    char *root=hle_alloc(32); uint32_t *space=(uint32_t *)(root+16);
    for (int cd=0;cd<2;cd++) {
        snprintf(root,16,"%c:\\",cd?'D':'C'); space[2]=7;
        uint32_t a[5]={hle_va(root),hle_va(space),hle_va(space+1),hle_va(space+2),hle_va(space+3)};
        CHECK(hle_call_guest(hle_resolve("GetDiskFreeSpaceA"),5,a)==1);
        CHECK(cd ? !space[2] && space[1]==2048 : space[2]!=0);
    }
    hle_free(root); unlink(file); rmdir(folder);
    printf("Read-only disc: %d failures\n",failures); return failures!=0;
}
