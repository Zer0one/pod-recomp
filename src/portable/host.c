/* POD-specific native host for the existing game lift. Portable Windows
 * services come from pcrecomp/win32hle (MIT, sp00nz). */
#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <errno.h>
#include <glob.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "host.h"
#include "dinput.h"
#include "audio.h"
#include "mixer.h"
#include "winsock.h"
#include "codec.h"
#include "cd_audio.h"
#include "compat.h"
#include "input_sdl.h"
#include "joystick.h"
#include "joystick_sdl.h"
#if defined(POD_SCENE_VERIFY) || defined(POD_UNIFIED_RENDERER)
#include "glide_bootstrap.h"
#ifdef POD_SCENE_VERIFY
#include "scene_verify.h"
#endif
#ifdef POD_UNIFIED_RENDERER
#include "render_original_pipeline.h"
#include "render_style_menu.h"
static int pipeline_reported,pipeline_failed;
static char renderer_settings[PATH_MAX];
static void save_render_style(void *unused) {
    (void)unused;char temporary[PATH_MAX];
    int n=snprintf(temporary,sizeof temporary,"%s.tmp",renderer_settings);
    if(n<0 || (size_t)n>=sizeof temporary)return;
    FILE *file=fopen(temporary,"w");
    if(!file){perror("Render Style settings");return;}
    int failed=fprintf(file,"render_style=%s\n",pod_render_pipeline_style()==POD_RENDER_3DFX?"3dfx":"software")<0;
    failed|=fclose(file)!=0;
    if(failed || rename(temporary,renderer_settings)) {
        fprintf(stderr,"[renderer] could not save Render Style settings\n");unlink(temporary);
    }
}
#endif
static int menu_asset_open(void *opaque,const char *guest_path,void **data,size_t *bytes) {
    (void)opaque;char path[PATH_MAX];
    *data=NULL;*bytes=0;
    if(!hle_host_path(guest_path,path,sizeof path))return -1;
    FILE *file=fopen(path,"rb");if(!file)return -1;
    if(fseek(file,0,SEEK_END)){fclose(file);return -1;}
    long size=ftell(file);rewind(file);
    if(size<=0 || size>64*1024*1024){fclose(file);return -1;}
    void *raw=malloc((size_t)size);int result=-1;
    if(raw && fread(raw,1,(size_t)size,file)==(size_t)size) {
        *data=raw;*bytes=(size_t)size;raw=NULL;result=0;
    }
    fclose(file);free(raw);return result;
}
static pod_resource_stream *scene_asset_open(void *opaque,const char *guest_path) {
    void *raw;size_t bytes;
    if(menu_asset_open(opaque,guest_path,&raw,&bytes))return NULL;
    pod_resource_stream *stream=pod_resource_stream_open(raw,bytes);free(raw);return stream;
}
#endif
#ifdef POD_RENDERER_AUDIT
#include "renderer_audit.h"
#endif
#ifdef POD_MMX_METAL
#include "render_mmx.h"
#endif
#ifdef POD_RENDER_PROBE
void pod_render_probe_output(FILE *file);
#endif
#ifdef POD_GLIDE_BOOTSTRAP
#include "glide_bootstrap.h"
#include "glide_compat.h"
#endif
#ifndef POD_GUEST_IMAGE
#define POD_GUEST_IMAGE "PODMMX.EXE"
#endif
#ifndef POD_GUEST_DESKTOP_BPP
#define POD_GUEST_DESKTOP_BPP 0
#endif

static int headless, in_pump, videos=1, window_log;
static uint32_t close_requested;
static int close_reported;
static unsigned watchdog_seconds, exit_ms, close_ms, capture_ms=2000;
static uint32_t started, last_heartbeat;
static pthread_t main_thread;
static atomic_int guest_done;
static int guest_exit_code;
static const char *capture_path;
static int captured;
static unsigned capture_every, capture_count;
static uint32_t capture_next;
#ifdef POD_SCENE_VERIFY
static int capture_glide_frames;
#endif
static void (*screen_primary)(void);
static struct { SDL_Scancode sc; unsigned at, hold; int phase; } keys[64];
static struct { int x,y; unsigned at, hold; int phase; } clicks[64];
static unsigned nclicks;
static unsigned nkeys;

static void make_dir(const char *path) {
    if (mkdir(path,0755) && errno!=EEXIST) { perror(path); exit(1); }
}
static void capture(void) {
    const uint8_t *px; const uint32_t *palette=NULL;
    int w,h,pitch,bpp; unsigned seq;
    uint32_t elapsed=hle_ticks_ms()-started;
    if (!capture_path || captured || (capture_every && elapsed<capture_next)) return;
#ifdef POD_SCENE_VERIFY
    if(capture_glide_frames) {
        px=pod_scene_verify_frame(&seq);if(!px)return;
        w=640;h=480;pitch=1280;bpp=16;
    } else
#endif
    if (!hle_dd_frame(&px,&w,&h,&pitch,&bpp,&palette,&seq) &&
        !hle_gdi_window_frame(&px,&w,&h,&pitch,&bpp,&seq)) return;
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    for (int y=0; y<h; y++) {
        uint32_t *out=(uint32_t *)((uint8_t *)s->pixels+y*s->pitch);
        for (int x=0; x<w; x++) {
            if (bpp==8) {
                unsigned v=px[y*pitch+x];
                out[x]=0xff000000u | (palette ? palette[v] : v*0x010101u);
            } else if (bpp==16) {
                uint16_t v; memcpy(&v,px+y*pitch+x*2,2);
                out[x]=0xff000000u | ((v>>11)*255/31)<<16 |
                       (((v>>5)&63)*255/63)<<8 | (v&31)*255/31;
            } else if (bpp==32) memcpy(&out[x],px+y*pitch+x*4,4);
            else out[x]=0xff000000u;
        }
    }
    char numbered[PATH_MAX];
    const char *output=capture_path;
    if (capture_every) {
        int n=snprintf(numbered,sizeof numbered,"%s.%03u.bmp",capture_path,capture_count);
        if (n<0 || (size_t)n>=sizeof numbered) {
            fprintf(stderr,"[capture] output path too long\n");
            captured=1; SDL_FreeSurface(s); return;
        }
        output=numbered;
    }
    if (!SDL_SaveBMP(s,output)) {
        capture_count++;
        captured=!capture_every || capture_count>=64;
        capture_next=elapsed+capture_every;
        fprintf(stderr,"[capture] at=%u frame=%u %dx%d %dbpp -> %s\n",elapsed,seq,w,h,bpp,output);
    } else fprintf(stderr,"[capture] %s\n",SDL_GetError());
    SDL_FreeSurface(s);
}
static int on_key(int sc, int down) {
    if (window_log) fprintf(stderr,"[input-feed] at=%u scancode=%d down=%d\n",hle_ticks_ms()-started,sc,down);
    pod_keyboard_key(sc,down);
    return 0; /* HLE also delivers the corresponding window messages. */
}
static void primary_changed(void) {
    if (screen_primary) screen_primary();
    if (hle_ticks_ms()-started>=capture_ms) capture();
}
static uint32_t vk_of(SDL_Scancode sc) {
    switch(sc) {
    case SDL_SCANCODE_ESCAPE:return 27; case SDL_SCANCODE_RETURN:return 13;
    case SDL_SCANCODE_SPACE:return 32; case SDL_SCANCODE_UP:return 38;
    case SDL_SCANCODE_DOWN:return 40; case SDL_SCANCODE_LEFT:return 37;
    case SDL_SCANCODE_RIGHT:return 39; case SDL_SCANCODE_TAB:return 9;
    default: { if (sc>=SDL_SCANCODE_F1 && sc<=SDL_SCANCODE_F12) return 0x70+sc-SDL_SCANCODE_F1;
        if (sc>=SDL_SCANCODE_A && sc<=SDL_SCANCODE_Z) return 'A'+sc-SDL_SCANCODE_A;
        if (sc>=SDL_SCANCODE_1 && sc<=SDL_SCANCODE_9) return '1'+sc-SDL_SCANCODE_1;
        if (sc==SDL_SCANCODE_0) return '0';
        SDL_Keycode k=SDL_GetKeyFromScancode(sc);
        return k>='a' && k<='z' ? (uint32_t)(k-'a'+'A') : k>0 && k<128 ? (uint32_t)k : 0; }
    }
}
static void window_diagnostic(uint32_t hwnd,uint32_t msg,uint32_t w,uint32_t l) {
    if (msg==2 || msg==0x10 || msg==0x82 || (msg>=0x100 && msg<=0x102) || msg==0x201 || msg==0x202 || (msg==0x112 && (w&0xfff0)==0xf060))
        fprintf(stderr,"[window] at=%u thread=%u hwnd=%X class=%s msg=%X w=%X l=%X\n",
            hle_ticks_ms()-started,hle_thread_id(),hwnd,hle_window_class(hwnd),msg,w,l);
}
static void pump(void) {
    if (in_pump || !pthread_equal(pthread_self(),main_thread)) return;
    in_pump=1;
    int trace=win32hle_trace;
    if (window_log) win32hle_trace=1;
    pod_mouse_pump();
    hle_screen_pump();
    win32hle_trace=trace;
    pod_gamepad_pump();
    pod_audio_pump();
    pod_cd_pump();
    if (!headless && !SDL_GetKeyboardFocus()) pod_keyboard_release();
    uint32_t now=hle_ticks_ms(), elapsed=now-started;
#ifdef POD_UNIFIED_RENDERER
    if(!pipeline_reported && pod_render_pipeline_error()) {
        pipeline_reported=1;
        fprintf(stderr,"[renderer] %s\n",pod_render_pipeline_error());
        if(pod_render_pipeline_style()==POD_RENDER_3DFX){pipeline_failed=1;close_ms=1;}
    }
#endif
    if (hle_first_hwnd() && now-last_heartbeat>=16) {
        hle_post_message(hle_first_hwnd(),0x113,1,0);
        last_heartbeat=now;
    }
    for (unsigned i=0;i<nclicks;i++) {
        if (clicks[i].phase==0 && elapsed+300>=clicks[i].at) { /* point first, as a hand does */
            hle_input_mouse(0x200,clicks[i].x,clicks[i].y); clicks[i].phase=1;
        } else if (clicks[i].phase==1 && elapsed>=clicks[i].at) {
            hle_input_mouse(0x201,clicks[i].x,clicks[i].y); clicks[i].phase=2;
            fprintf(stderr,"[input] button down %d,%d at %u\n",clicks[i].x,clicks[i].y,elapsed);
        } else if (clicks[i].phase==2 && elapsed>=clicks[i].at+clicks[i].hold) {
            hle_input_mouse(0x202,clicks[i].x,clicks[i].y); clicks[i].phase=3;
            fprintf(stderr,"[input] button up at %u\n",elapsed);
        }
    }
    for (unsigned i=0;i<nkeys;i++) {
        if (keys[i].phase==0 && elapsed>=keys[i].at) {
            on_key(keys[i].sc,1);
            uint32_t map[2]={vk_of(keys[i].sc),0};
            uint32_t scan=hle_call_guest(hle_resolve("MapVirtualKeyA"),2,map);
            hle_input_key(1,map[0],scan);
            keys[i].phase=1;
            fprintf(stderr,"[input] %s down at %u\n",SDL_GetScancodeName(keys[i].sc),elapsed);
        }
        if (keys[i].phase==1 && elapsed>=keys[i].at+keys[i].hold) {
            on_key(keys[i].sc,0);
            uint32_t map[2]={vk_of(keys[i].sc),0};
            uint32_t scan=hle_call_guest(hle_resolve("MapVirtualKeyA"),2,map);
            hle_input_key(0,map[0],scan);
            keys[i].phase=2;
            fprintf(stderr,"[input] %s up at %u\n",SDL_GetScancodeName(keys[i].sc),elapsed);
        }
    }
    if (elapsed>=capture_ms) capture();
    if (close_ms && elapsed>=close_ms && hle_first_hwnd()) {
        fprintf(stderr,"[host] requesting window close at %u ms hwnd=%X class=%s\n",
            elapsed,hle_first_hwnd(),hle_window_class(hle_first_hwnd()));
        close_requested=now;
        hle_post_message(hle_first_hwnd(),0x10,0,0); /* WM_CLOSE, handled by POD */
        close_ms=0;
    }
    if (window_log && close_requested && !close_reported && now-close_requested>=2000) {
        fprintf(stderr,"[window] still running two seconds after close; first=%X class=%s\n",
            hle_first_hwnd(),hle_window_class(hle_first_hwnd()));
        hle_queue_dump(); close_reported=1;
    }
    if (exit_ms && elapsed>=exit_ms) {
        fprintf(stderr,"[host] bounded run complete at %u ms\n",elapsed);
        hle_exit(0);
    }
    in_pump=0;
}
static void finish(int code) {
    capture();
    fprintf(stderr,"[host] exit=%d guest=sub_%08X last_import=%s\n",code,g_cur_func,
            g_cur_import ? g_cur_import : "none");
    if (!pthread_equal(pthread_self(),main_thread)) {
        guest_exit_code=code;
        atomic_store(&guest_done,1);
        /* ExitProcess belongs to the guest. Let the main SDL thread clean
         * up its window instead of running Cocoa teardown on a worker. */
        hle_block_begin();
        pthread_exit(NULL);
    }
    pod_cd_shutdown();
    pod_audio_shutdown();
    SDL_Quit();
}
static void *run_guest(void *unused) {
    (void)unused;
    int code=(int)recomp_host_run();
    finish(code);
    return NULL;
}
static void *watchdog(void *unused) {
    (void)unused; sleep(watchdog_seconds);
    fprintf(stderr,"[watchdog] %u seconds: sub_%08X last_import=%s\n",
            watchdog_seconds,g_cur_func,g_cur_import ? g_cur_import : "none");
    fflush(stderr); _exit(124);
}
static void dialog_diagnostic(uint32_t hwnd,uint32_t resource) {
    fprintf(stderr,"[dialog] hwnd=%X resource=%u\n",hwnd,resource);
    uint32_t mark=hle_scratch_mark(),buf=hle_scratch(512);
    uint32_t a[3]={hwnd,buf,512};
    hle_call_guest(hle_resolve("GetWindowTextA"),3,a);
    fprintf(stderr,"[dialog] title: %s\n",(char *)hle_ptr(buf));
    for (unsigned id=1;id<2000;id++) {
        uint32_t child=hle_dialog_item(hwnd,id);
        if (!child) continue;
        a[0]=child;
        hle_call_guest(hle_resolve("GetWindowTextA"),3,a);
        fprintf(stderr,"[dialog] %u: %s\n",id,(char *)hle_ptr(buf));
    }
    hle_scratch_release(mark);
}

static void add_click(const char *arg) {
    unsigned at=0,hold=150; int x,y;
    if (nclicks==64 || sscanf(arg,"%d,%d@%u+%u",&x,&y,&at,&hold)<3) { fprintf(stderr,"invalid --click %s\n",arg); exit(64); }
    clicks[nclicks].x=x; clicks[nclicks].y=y; clicks[nclicks].at=at; clicks[nclicks++].hold=hold;
}
static void add_key(const char *arg) {
    char name[40]; unsigned at=0,hold=150;
    if (nkeys==64 || sscanf(arg,"%39[^@]@%u+%u",name,&at,&hold)<2) {
        fprintf(stderr,"invalid --key %s\n",arg); exit(64);
    }
    if (!strcasecmp(name,"ENTER")) strcpy(name,"Return");
    if (!strcasecmp(name,"ESC")) strcpy(name,"Escape");
    SDL_Scancode sc=SDL_GetScancodeFromName(name);
    if (!sc) { fprintf(stderr,"unknown key %s\n",name); exit(64); }
    keys[nkeys].sc=sc; keys[nkeys].at=at; keys[nkeys++].hold=hold;
}
int main(int argc,char **argv) {
    const char *game=POD_SOURCE_DIR "/game",*state=POD_SOURCE_DIR "/work/native-state";
    int run=1,codec_probe=0,codec_required=0;
    const char *window_title="POD Gold — native prototype";
#ifdef POD_SCENE_VERIFY
    int scene_verify=0;
#endif
#ifdef POD_UNIFIED_RENDERER
    pod_render_style render_style=POD_RENDER_SOFTWARE;
    int render_style_explicit=0;
#endif
    unsigned decode_first=0;
    int no_cd=0;
    const char *cd_cue=NULL,*cd_capture=NULL;
    char cue_absolute[PATH_MAX],cd_absolute[PATH_MAX];
    const char *audio_capture=NULL,*decode_input=NULL,*decode_output=NULL;
#ifdef POD_RENDER_PROBE
    const char *render_probe_path=NULL;
    FILE *render_probe_file=NULL;
#endif
#ifdef POD_MMX_METAL
    int raster_mode=0;
#endif
#ifdef POD_RENDERER_AUDIT
    const char *renderer_audit_path=NULL;
    FILE *renderer_audit_file=NULL;
#endif
    char audio_absolute[PATH_MAX];
    for (int i=1;i<argc;i++) {
#ifdef POD_UNIFIED_RENDERER
        if(!strcmp(argv[i],"--render-style") && i+1<argc) {
            render_style_explicit=1;
            const char *value=argv[++i];
            if(!strcmp(value,"software"))render_style=POD_RENDER_SOFTWARE;
            else if(!strcmp(value,"3dfx"))render_style=POD_RENDER_3DFX;
            else {fprintf(stderr,"Unknown Render Style: %s\n",value);return 64;}
            continue;
        }
#endif
#ifdef POD_SCENE_VERIFY
        if(!strcmp(argv[i],"--verify-glide-scene")){scene_verify=1;continue;}
        if(!strcmp(argv[i],"--verify-glide-frames")){scene_verify=2;capture_glide_frames=1;continue;}
#endif
#ifdef POD_RENDERER_AUDIT
        if(!strcmp(argv[i],"--renderer-audit") && i+1<argc){renderer_audit_path=argv[++i];continue;}
#endif
#ifdef POD_RENDER_PROBE
        if (!strcmp(argv[i],"--render-probe") && i+1<argc) {render_probe_path=argv[++i];continue;}
#endif
#ifdef POD_MMX_METAL
        if (!strcmp(argv[i],"--renderer") && i+1<argc) {
            const char *name=argv[++i];
            if (!strcmp(name,"software")) raster_mode=0;
            else if (!strcmp(name,"metal-verify")) raster_mode=1;
            else if (!strcmp(name,"metal")) raster_mode=2;
            else {fprintf(stderr,"Unknown renderer: %s (software, metal-verify, metal)\n",name);return 64;}
            continue;
        }
#endif
        if (!strcmp(argv[i],"--run")) run=1;
        else if (!strcmp(argv[i],"--decode-test") && i+2<argc) { decode_input=argv[++i]; decode_output=argv[++i]; codec_probe=1; }
        else if (!strcmp(argv[i],"--decode-start") && i+1<argc) decode_first=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--no-cd")) no_cd=1;
        else if (!strcmp(argv[i],"--cd-cue") && i+1<argc) { cd_cue=argv[++i]; no_cd=0; }
        else if (!strcmp(argv[i],"--cd-capture") && i+1<argc) cd_capture=argv[++i];
        else if (!strcmp(argv[i],"--videos")) videos=codec_required=1;
        else if (!strcmp(argv[i],"--no-videos")) videos=codec_required=0;
        else if (!strcmp(argv[i],"--codec-probe")) codec_probe=1;
        else if (!strcmp(argv[i],"--dry-run")) run=0;
        else if (!strcmp(argv[i],"--headless")) headless=1;
        else if (!strcmp(argv[i],"--window-title") && i+1<argc) window_title=argv[++i];
        else if (!strcmp(argv[i],"--window-log")) window_log=1;
        else if (!strcmp(argv[i],"--trace")) win32hle_trace=1;
        else if (!strcmp(argv[i],"--game") && i+1<argc) game=argv[++i];
        else if (!strcmp(argv[i],"--state-dir") && i+1<argc) state=argv[++i];
        else if (!strcmp(argv[i],"--watchdog") && i+1<argc) watchdog_seconds=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--exit-after") && i+1<argc) exit_ms=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--close-after") && i+1<argc) close_ms=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--audio-capture") && i+1<argc) audio_capture=argv[++i];
        else if (!strcmp(argv[i],"--capture") && i+1<argc) capture_path=argv[++i];
        else if (!strcmp(argv[i],"--capture-ms") && i+1<argc) capture_ms=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--capture-every") && i+1<argc) capture_every=(unsigned)strtoul(argv[++i],NULL,10);
        else if (!strcmp(argv[i],"--key") && i+1<argc) add_key(argv[++i]);
        else if (!strcmp(argv[i],"--click") && i+1<argc) add_click(argv[++i]);
        else { fprintf(stderr,"usage: pod [--dry-run] [--codec-probe] [--videos|--no-videos] [--game DIR] [--state-dir DIR] [--headless] [--trace]\n"
            "  [--window-log] [--window-title TEXT] [--watchdog SECONDS] [--exit-after MS] [--key NAME@MS[+HOLD]] [--click X,Y@MS[+HOLD]]\n"
            "  [--decode-test INPUT.avi OUTPUT.bgr] [--decode-start FRAME] [--close-after MS]\n"
            "  [--cd-cue FILE.cue | --no-cd] [--cd-capture FILE.wav]\n"
            "  [--capture FILE.bmp] [--capture-ms MS] [--capture-every MS] [--audio-capture FILE.wav]\n"
#ifdef POD_UNIFIED_RENDERER
            "  [--render-style software|3dfx] (override the saved in-game selection for this run)\n"
#endif
#ifdef POD_MMX_METAL
            "  [--renderer software|metal-verify|metal] (experimental; unsupported texture/effect modes use software)\n"
#endif
            ); return 64; }
    }
    char game_path[PATH_MAX],state_path[PATH_MAX],path[PATH_MAX],image[PATH_MAX];
    if (!realpath(game,game_path)) { perror(game); return 1; }
    make_dir(state);
    if (!realpath(state,state_path)) { perror(state); return 1; }
#ifdef POD_UNIFIED_RENDERER
    int settings_length=snprintf(renderer_settings,sizeof renderer_settings,"%s/renderer.cfg",state_path);
    if(settings_length<0 || (size_t)settings_length>=sizeof renderer_settings)return 1;
    if(!render_style_explicit) {
        FILE *settings=fopen(renderer_settings,"r");char value[64];
        if(settings) {
            if(fgets(value,sizeof value,settings) && !strcmp(value,"render_style=3dfx\n"))render_style=POD_RENDER_3DFX;
            fclose(settings);
        }
    }
#endif
    snprintf(path,sizeof path,"%s/UbiSoft",state_path); make_dir(path);
    snprintf(path,sizeof path,"%s/UbiSoft/Ubi.ini",state_path);
    if (access(path,F_OK)) {
        FILE *f=fopen(path,"w"); if (!f) { perror(path); return 1; }
        fputs("[POD2_0]\nDirectory=\nLanguage=English\nConfiguration=2002\nValid=1\nSizeView=0\nDisplayMode=0\nLetterBox=0\n\n[OSD]\nDirectory=OSD\nValid=2.11\nVersion=2.11\n",f);
        fclose(f);
    }
    if (capture_path) {
        static char absolute[PATH_MAX],cwd[PATH_MAX];
        if (!getcwd(cwd,sizeof cwd)) return 1;
        snprintf(absolute,sizeof absolute,"%s%s%s",capture_path[0]=='/'?"":cwd,capture_path[0]=='/'?"":"/",capture_path);
        capture_path=absolute;
    }
    if (audio_capture) {
        char cwd[PATH_MAX];
        if (!getcwd(cwd,sizeof cwd)) return 1;
        snprintf(audio_absolute,sizeof audio_absolute,"%s%s%s",audio_capture[0]=='/'?"":cwd,audio_capture[0]=='/'?"":"/",audio_capture);
        audio_capture=audio_absolute;
    }
    if (!no_cd && !cd_cue) {
        glob_t cues={0};
        if (!glob(POD_SOURCE_DIR "/work/disc/*.cue",0,NULL,&cues) && cues.gl_pathc==1) {
            snprintf(cue_absolute,sizeof cue_absolute,"%s",cues.gl_pathv[0]); cd_cue=cue_absolute;
        }
        globfree(&cues);
    }
    if (no_cd) cd_cue=NULL;
    if (cd_cue && cd_cue!=cue_absolute) {
        if (!realpath(cd_cue,cue_absolute)) { perror(cd_cue); return 1; } cd_cue=cue_absolute;
    }
    if (cd_capture) {
        char cwd[PATH_MAX]; if (!getcwd(cwd,sizeof cwd)) return 1;
        snprintf(cd_absolute,sizeof cd_absolute,"%s%s%s",cd_capture[0]=='/'?"":cwd,cd_capture[0]=='/'?"":"/",cd_capture);
        cd_capture=cd_absolute;
    }
    snprintf(image,sizeof image,"%s/" POD_GUEST_IMAGE,game_path);
    if (codec_probe || videos) {
        char codec_path[PATH_MAX];
        snprintf(codec_path,sizeof codec_path,"%s/INSTALL/IR41_32.DLL",game_path);
        if (!codec_probe && !codec_required && access(codec_path,R_OK)) {
            fprintf(stderr,"[pod] no INSTALL/IR41_32.DLL in the game folder; videos skipped\n");
            videos=0;
        } else if (pod_codec_map(codec_path)) return 1;
    }
    hle_set_drive('C',game_path); hle_set_drive('D',game_path);
    hle_set_overlay(game_path,state_path);
    hle_set_module_path(image);
    hle_set_command_line("\"C:\\" POD_GUEST_IMAGE "\"");
    pod_compat_register(videos,POD_GUEST_DESKTOP_BPP);
    win32hle_register(pod_dinput_shims);
    win32hle_register(pod_joystick_shims);
    win32hle_register(pod_audio_shims);
    win32hle_register(pod_mixer_shims);
    win32hle_register(pod_winsock_shims);
    win32hle_register(pod_cd_shims);
#ifdef POD_SCENE_VERIFY
    if(scene_verify)pod_scene_verify_register();
#endif
#ifdef POD_UNIFIED_RENDERER
    pod_render_style_menu_register();
    if(!hle_resolve("_grDrawTriangle@12"))win32hle_register(pod_glide_bootstrap_shims);
#endif
#ifdef POD_GLIDE_BOOTSTRAP
    pod_glide_compat_register();
    win32hle_register(pod_glide_bootstrap_shims);
#endif
    recomp_host_init();
    pod_compat_bind();
#ifdef POD_GLIDE_BOOTSTRAP
    pod_glide_compat_bind();
#endif
    if (recomp_host_boot_permissive(image)) return 1;
    fprintf(stderr,"[pod] native host; videos=%s; PCM effects via SDL; state=%s\n",videos?"IV41 + SDL-converted audio":"skipped",state_path);
    if (strcmp(POD_GUEST_IMAGE,"PODMMX.EXE"))
        fprintf(stderr,"[pod] alternate executable probe: %s; experimental renderer, fidelity unqualified\n",POD_GUEST_IMAGE);
    if (codec_probe) {
        if (watchdog_seconds) { pthread_t t; if (pthread_create(&t,NULL,watchdog,NULL)) return 1; pthread_detach(t); }
        return decode_input?pod_codec_decode(decode_input,decode_output,decode_first):pod_codec_probe();
    }
    if (!run) return 0;
#ifdef POD_RENDER_PROBE
    if (render_probe_path) {
        render_probe_file=fopen(render_probe_path,"w");
        if(!render_probe_file){perror(render_probe_path);return 1;}
        pod_render_probe_output(render_probe_file);
    }
#endif
#ifdef POD_RENDERER_AUDIT
    if(renderer_audit_path) {
        renderer_audit_file=fopen(renderer_audit_path,"w");
        if(!renderer_audit_file){perror(renderer_audit_path);return 1;}
        pod_renderer_audit_output(renderer_audit_file,!strcmp(POD_GUEST_IMAGE,"PODX3DFX.EXE"));
    }
#endif
    if (chdir(game_path)) { perror(game_path); return 1; }
#ifdef POD_MMX_METAL
    if (raster_mode && pod_render_mmx_init(raster_mode==1)) return 1;
#endif
    SDL_SetMainReady();
    /* DirectDraw owns the guest's 60 Hz clock. Waiting for a second,
     * physical refresh while holding the HLE machine can delay guest
     * startup and couple its speed to the macOS display again. */
    hle_screen_vsync(0);
    main_thread=pthread_self();
    hle_gdi_window_surface(hle_alloc(640*480*4),640,480,640*4,32);
    if (hle_screen_open(window_title,0,headless)) return 1;
#ifdef POD_SCENE_VERIFY
    if(scene_verify) {
        char renderer_image[PATH_MAX];snprintf(renderer_image,sizeof renderer_image,"%s/PODX3DFX.EXE",game_path);
        mach_enter();int result=pod_scene_verify_start(renderer_image,scene_asset_open,NULL,scene_verify==2);mach_leave();
        if(result)return 1;
    }
#endif
#ifdef POD_UNIFIED_RENDERER
#ifdef POD_SCENE_VERIFY
    if(!scene_verify)
#endif
    {
        char renderer_image[PATH_MAX];snprintf(renderer_image,sizeof renderer_image,"%s/PODX3DFX.EXE",game_path);
        mach_enter();int result=pod_render_pipeline_open(renderer_image,scene_asset_open,NULL);
        if(!result)result=pod_render_pipeline_select(render_style);
        if(result) {
            const char *why=pod_render_pipeline_error();
            fprintf(stderr,"[renderer] 3Dfx unavailable: %s\n",why?why:"renderer initialization failed");
            pod_render_pipeline_close();
        }
        mach_leave();
        if(result && render_style==POD_RENDER_3DFX && render_style_explicit)return 1;
        if(result)render_style=POD_RENDER_SOFTWARE;
        pod_render_style_menu_changed(save_render_style,NULL);
        pod_render_style_menu_assets(menu_asset_open,NULL);
        fprintf(stderr,"[renderer] common MMX game/2D; original %s 3D block\n",render_style==POD_RENDER_3DFX?"Glide":"Software");
    }
#endif
    if (headless) SDL_setenv("SDL_AUDIODRIVER","dummy",1);
    pod_audio_init(audio_capture);
    if (pod_cd_init(cd_cue,cd_capture)) return 1;
    pod_mouse_init();
    /* A pad plugged into the machine must not drive a scripted run. */
    if (!headless) pod_gamepad_init();
    hle_screen_key_hook=on_key; hle_set_pump_hook(pump); hle_on_exit=finish;
    hle_dialog_hook=dialog_diagnostic;
    if (window_log) hle_proc_hook=window_diagnostic;
    started=hle_ticks_ms();
    screen_primary=hle_dd_primary_hook; hle_dd_primary_hook=primary_changed;
    hle_gdi_window_hook=primary_changed;
    if (watchdog_seconds) {
        pthread_t t;
        if (pthread_create(&t,NULL,watchdog,NULL)) return 1;
        pthread_detach(t);
    }
    /* The game's WinMain can wait for its renderer without pumping messages.
     * Keep Cocoa/SDL responsive on main, and run the guest on a worker. */
    pthread_t guest_thread;
    pthread_attr_t guest_attr;
    if (pthread_attr_init(&guest_attr)) return 1;
#ifdef __APPLE__
    if (pthread_attr_setstacksize(&guest_attr,8u*1024u*1024u)) { pthread_attr_destroy(&guest_attr); return 1; }
#endif
    int guest_error=pthread_create(&guest_thread,&guest_attr,run_guest,NULL);
    pthread_attr_destroy(&guest_attr);
    if (guest_error) return 1;
    while (!atomic_load(&guest_done)) {
        mach_enter(); pump(); mach_leave();
        usleep(1000);
    }
    pthread_join(guest_thread,NULL);
    /* ExitProcess stops every guest thread. Keep the machine until the
     * process exits: a surviving mixer must not write into a capture FILE
     * or SDL device while the main thread destroys it. */
    mach_enter();
    pod_cd_shutdown();
    pod_audio_shutdown();
#ifdef POD_RENDER_PROBE
    pod_render_probe_output(NULL);
    if(render_probe_file)fclose(render_probe_file);
#endif
#ifdef POD_SCENE_VERIFY
    if(scene_verify && pod_scene_verify_finish() && !guest_exit_code)guest_exit_code=2;
#endif
#ifdef POD_UNIFIED_RENDERER
    unsigned render_objects,render_frames;
    pod_render_pipeline_counts(&render_objects,&render_frames);
    fprintf(stderr,"[renderer] original_glide_objects=%u composed_frames=%u failed=%d\n",render_objects,render_frames,pipeline_failed);
    pod_render_style_menu_close();
    pod_render_pipeline_close();
    if(pipeline_failed && !guest_exit_code)guest_exit_code=2;
#endif
#ifdef POD_MMX_METAL
    if(pod_render_mmx_shutdown() && !guest_exit_code)guest_exit_code=2;
#endif
#ifdef POD_RENDERER_AUDIT
    pod_renderer_audit_output(NULL,0);
    if(renderer_audit_file)fclose(renderer_audit_file);
#endif
    SDL_Quit();
    return guest_exit_code;
}
