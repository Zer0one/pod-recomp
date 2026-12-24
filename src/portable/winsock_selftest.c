/* One loopback connection through the calls POD's TCP/IP driver makes. */
#include "winsock.h"
#include "host.h"
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c); failures++; } } while(0)
static void nothing(void) { RET(0,0); }
const recomp_dispatch_entry_t recomp_dispatch_table[]={{0x90000000,nothing}};
const uint32_t recomp_dispatch_count=1;
#define CALL(name,...) hle_call_guest(hle_resolve(name),sizeof((uint32_t[]){__VA_ARGS__})/4,(uint32_t[]){__VA_ARGS__})
static uint32_t set,timeval;
static uint32_t poll_one(uint32_t s,int write,uint32_t ms) {
    MEM32(set)=1; MEM32(set+4)=s; MEM32(timeval)=0; MEM32(timeval+4)=ms*1000;
    return CALL("select",0,write?0:set,write?set:0,0,timeval);
}
int main(void) {
    win32hle_register(pod_winsock_shims); recomp_host_init(); mach_enter();
    uint32_t m=hle_va(hle_alloc(0x400)),addr=m,length=m+32,on=m+40;
    set=m+0x100; timeval=m+0x80;
    uint32_t server=CALL("socket",2,1,0),client=CALL("socket",2,1,0);
    MEM16(addr)=2; MEM32(addr+4)=htonl(INADDR_LOOPBACK);
    CHECK(!CALL("bind",server,addr,16)); CHECK(!CALL("listen",server,1));
    MEM32(length)=16; CHECK(!CALL("getsockname",server,addr,length));
    CHECK(poll_one(server,0,0)==0 && MEM32(set)==0);
    MEM32(on)=1; CHECK(!CALL("ioctlsocket",client,0x8004667e,on)); /* FIONBIO */
    CHECK(!CALL("connect",client,addr,16) || hle_call_guest(hle_resolve("WSAGetLastError"),0,NULL)==10035);
    CHECK(poll_one(server,0,1000)==1);
    CHECK(CALL("__WSAFDIsSet",server,set)==1 && !CALL("__WSAFDIsSet",client,set));
    MEM32(length)=16; uint32_t peer=CALL("accept",server,addr,length);
    CHECK(peer!=0xffffffffu && MEM16(addr)==2 && MEM32(addr+4)==htonl(INADDR_LOOPBACK));
    CHECK(poll_one(client,1,1000)==1);
    MEM32(length)=16; CHECK(!CALL("getpeername",client,addr,length));
    strcpy(hle_ptr(m+0x40),"pod"); CHECK(CALL("send",client,m+0x40,4,0)==4);
    CHECK(poll_one(peer,0,1000)==1); CHECK(CALL("recv",peer,m+0x60,4,0)==4 && !strcmp(hle_ptr(m+0x60),"pod"));
    CHECK(!CALL("closesocket",client)); CHECK(poll_one(peer,0,1000)==1);
    CHECK(!CALL("closesocket",peer) && !CALL("closesocket",server));
    CHECK(poll_one(1,0,0)==0xffffffffu);
    mach_leave(); fprintf(stderr,"winsock: %d failures\n",failures); return failures!=0;
}
