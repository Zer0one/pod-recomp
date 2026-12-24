#include "menu_bitmap.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned failures;
#define CHECK(c) do {if(!(c)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);failures++;}}while(0)
static void put32(unsigned char *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void *read_file(const char *path,size_t *bytes) {
    FILE *f=fopen(path,"rb");if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
    long n=ftell(f);rewind(f);if(n<=0 || n>64*1024*1024){fclose(f);return NULL;}
    void *data=malloc((size_t)n);
    if(data && fread(data,1,(size_t)n,f)!=(size_t)n){free(data);data=NULL;}
    fclose(f);*bytes=(size_t)n;return data;
}
int main(int argc,char **argv) {
    unsigned char image[12+16+512+16]={0};
    put32(image,1);put32(image+4,16);put32(image+8,1);
    image[12]=4;image[14]=4;put32(image+16,7);
    pod_menu_bitmap view,untouched={123,456,NULL,NULL};
    CHECK(!pod_menu_bitmap_find(image,sizeof image,7,&view));
    CHECK(view.width==4 && view.height==4 && view.indices==image+12+16+512);
    view=untouched;CHECK(pod_menu_bitmap_find(image,sizeof image-1,7,&view)==-1);
    CHECK(view.width==123 && view.height==456);
    CHECK(pod_menu_bitmap_find(image,sizeof image,8,&view)==-1);
    put32(image+24,1);CHECK(pod_menu_bitmap_find(image,sizeof image,7,&view)==-1);put32(image+24,0);
    put32(image+20,UINT32_MAX);CHECK(pod_menu_bitmap_find(image,sizeof image,7,&view)==-1);
    if(argc==2) {
        static const struct {unsigned file,id;const char *label;} sources[]={
            {0,281,"ONEPLAYER"},{0,285,"VIEWRECORDS"},{0,282,"OPTIONS"},{10,64,"SOUNDFX"},{18,187,"3LAPS"}
        };
        pod_menu_font font={0};
        for(unsigned i=0;i<sizeof sources/sizeof sources[0];i++) {
            char path[1024];snprintf(path,sizeof path,"%s/%u.IMG",argv[1],sources[i].file);
            size_t bytes=0;void *raw=read_file(path,&bytes);CHECK(raw);if(!raw)continue;
            int found=pod_menu_bitmap_find(raw,bytes,sources[i].id,&view);CHECK(!found);
            if(!found)CHECK(!pod_menu_font_add(&font,&view,sources[i].label,
                sources[i].id==187?30:7,sources[i].id==187?10:6,
                sources[i].id==187?110:view.width-7,sources[i].id==187?32:view.height-6));
            free(raw);
        }
        CHECK(pod_menu_font_width(&font,"RENDER")>25 && pod_menu_font_width(&font,"RENDER")<80);
        CHECK(pod_menu_font_width(&font,"SOFTWARE")>40 && pod_menu_font_width(&font,"SOFTWARE")<75);
        CHECK(pod_menu_font_width(&font,"3DFX")>15 && pod_menu_font_width(&font,"3DFX")<60);
        unsigned direct3d_width=pod_menu_font_width(&font,"DIRECT3D");
        CHECK(direct3d_width>40 && direct3d_width<=72); /* 92px original field, 10px inset per side. */
        fprintf(stderr,"original bitmap DIRECT3D label: %u px within 72 px field interior\n",direct3d_width);
        enum {WIDTH=128,HEIGHT=16,PITCH=264};unsigned char pixels[PITCH*HEIGHT+16];
        memset(pixels,0xcd,sizeof pixels);
        for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++) {
            uint16_t white=0xffff;memcpy(pixels+8+y*PITCH+x*2,&white,2);
        }
        CHECK(!pod_menu_font_draw(&font,"RENDER",pixels+8,WIDTH,HEIGHT,PITCH,PITCH*HEIGHT,64,8,0));
        CHECK(!pod_menu_font_draw(&font,"3DFX",pixels+8,WIDTH,HEIGHT,PITCH,PITCH*HEIGHT,0,0,0x07e0));
        CHECK(!pod_menu_font_draw(&font,"DIRECT3D",pixels+8,WIDTH,HEIGHT,PITCH,PITCH*HEIGHT,64,8,0x07e0));
        for(unsigned i=0;i<8;i++)CHECK(pixels[i]==0xcd && pixels[PITCH*HEIGHT+8+i]==0xcd);
        for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=WIDTH*2;x<PITCH;x++)CHECK(pixels[8+y*PITCH+x]==0xcd);
        unsigned changed=0;
        for(unsigned y=0;y<HEIGHT;y++)for(unsigned x=0;x<WIDTH;x++) {
            uint16_t p;memcpy(&p,pixels+8+y*PITCH+x*2,2);changed+=p!=0xffff;
        }
        CHECK(changed>50);
        CHECK(pod_menu_font_draw(&font,"UNKNOWN",pixels+8,WIDTH,HEIGHT,PITCH,PITCH*HEIGHT,64,8,0)==-1);
    }
    fprintf(stderr,"original menu bitmap/glyph checks: %u failures\n",failures);return failures?1:0;
}
