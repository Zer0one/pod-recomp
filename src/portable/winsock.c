/* POD resolves its Winsock table with GetProcAddress and never checks the
 * entries (413900). NETWORK and INTERNET then poll with select every frame, so
 * a missing one is called as address 0 without its arguments being popped, and
 * the menu never returns. The toolkit's WSOCK32 owns every other call; a guest
 * SOCKET is its host descriptor plus SOCK_BASE (win32hle/wsock32.c). */
#include "winsock.h"
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
enum { SOCK_BASE=0x1000, FD_LIMIT=64, WOULDBLOCK=10035, NOTSOCK=10038, INVAL=10022 };
#define FAILED 0xffffffffu
static int host_fd(uint32_t s) { return s>=SOCK_BASE && s<SOCK_BASE+0x10000u?(int)(s-SOCK_BASE):-1; }
static void set_error(uint32_t code) { uint32_t a[1]={code}; hle_call_guest(hle_resolve("WSASetLastError"),1,a); }
static uint32_t winsock_error(int e) {
    switch (e) {
    case EWOULDBLOCK: case EINPROGRESS: return WOULDBLOCK;
    case EBADF: case ENOTSOCK: return NOTSOCK;
    case EINVAL: return INVAL;
    case EADDRINUSE: return 10048; case EADDRNOTAVAIL: return 10049;
    case ENETUNREACH: return 10051; case ECONNABORTED: return 10053;
    case ECONNRESET: return 10054; case EISCONN: return 10056;
    case ENOTCONN: return 10057; case ETIMEDOUT: return 10060;
    case ECONNREFUSED: return 10061; case EHOSTUNREACH: return 10065;
    default: return INVAL;
    }
}
static void put_address(uint32_t to,uint32_t length,const struct sockaddr_in *from) {
    if (!to || !length || MEM32(length)<16) return;
    memset(hle_ptr(to),0,16); MEM16(to)=2;
    memcpy(hle_ptr(to+2),&from->sin_port,2); memcpy(hle_ptr(to+4),&from->sin_addr,4);
    MEM32(length)=16;
}
static void accept_socket(void) {
    struct sockaddr_in from; socklen_t n=sizeof from;
    int fd=accept(host_fd(A32(0)),(struct sockaddr *)&from,&n);
    if (fd<0) { set_error(winsock_error(errno)); RET(FAILED,3); }
    if (fd>=0x10000) { close(fd); set_error(10024); RET(FAILED,3); }
#ifdef SO_NOSIGPIPE
    int one=1; setsockopt(fd,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof one);
#endif
    put_address(A32(1),A32(2),&from); RET(SOCK_BASE+(uint32_t)fd,3);
}
static void peer_name(void) {
    struct sockaddr_in from; socklen_t n=sizeof from;
    if (getpeername(host_fd(A32(0)),(struct sockaddr *)&from,&n)) { set_error(winsock_error(errno)); RET(FAILED,3); }
    put_address(A32(1),A32(2),&from); RET(0,3);
}
/* A non-blocking connect under way is WSAEWOULDBLOCK to Winsock callers. */
static void connect_socket(void) {
    struct sockaddr_in to; uint32_t p=A32(1);
    if (!p || A32(2)<16) { set_error(INVAL); RET(FAILED,3); }
    memset(&to,0,sizeof to); to.sin_family=AF_INET;
    memcpy(&to.sin_port,hle_ptr(p+2),2); memcpy(&to.sin_addr,hle_ptr(p+4),4);
    if (connect(host_fd(A32(0)),(struct sockaddr *)&to,sizeof to)) { set_error(winsock_error(errno)); RET(FAILED,3); }
    RET(0,3);
}
/* Winsock's fd_set is a count and an array of SOCKET, not a bit mask. */
static int in_set(uint32_t set,uint32_t s) {
    if (set) for (uint32_t i=0;i<MEM32(set) && i<FD_LIMIT;i++) if (MEM32(set+4+i*4)==s) return 1;
    return 0;
}
static void is_set(void) { RET((uint32_t)in_set(A32(1),A32(0)),2); }
static void select_sockets(void) { /* (ignored, read, write, except, timeout) */
    static const short wanted[3]={POLLIN,POLLOUT,POLLPRI};
    static const short ready[3]={POLLIN|POLLHUP|POLLERR,POLLOUT,POLLPRI|POLLERR};
    struct pollfd p[3*FD_LIMIT]; unsigned n=0;
    for (unsigned k=0;k<3;k++) {
        uint32_t set=A32(1+k); if (!set) continue;
        if (MEM32(set)>FD_LIMIT) { set_error(INVAL); RET(FAILED,5); }
        for (uint32_t i=0;i<MEM32(set);i++) {
            int fd=host_fd(MEM32(set+4+i*4));
            if (fd<0) { set_error(NOTSOCK); RET(FAILED,5); }
            p[n++]=(struct pollfd){fd,wanted[k],0};
        }
    }
    if (!n) { set_error(INVAL); RET(FAILED,5); }
    uint32_t t=A32(4); int wait=t?(int)(MEM32(t)*1000+MEM32(t+4)/1000):-1;
    if (poll(p,n,wait)<0) { set_error(winsock_error(errno)); RET(FAILED,5); }
    unsigned at=0,total=0;
    for (unsigned k=0;k<3;k++) {
        uint32_t set=A32(1+k),kept=0; if (!set) continue;
        for (uint32_t i=0,count=MEM32(set);i<count;i++,at++) {
            if (p[at].revents&POLLNVAL) { set_error(NOTSOCK); RET(FAILED,5); }
            if (p[at].revents&ready[k]) MEM32(set+4+kept++*4)=MEM32(set+4+i*4);
        }
        MEM32(set)=kept; total+=kept;
    }
    RET(total,5);
}
const win32hle_shim pod_winsock_shims[]={
    {"accept",accept_socket},{"connect",connect_socket},{"getpeername",peer_name},
    {"select",select_sockets},{"__WSAFDIsSet",is_set},{NULL,NULL}};
