#include "menu_bitmap.h"
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)p[0]|(uint16_t)p[1]<<8;}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
int pod_menu_bitmap_find(const void *data,size_t bytes,unsigned id,pod_menu_bitmap *out) {
    if(!data || !out || bytes<12)return -1;
    const unsigned char *p=data;uint32_t count=u32(p),pixels=u32(p+4),palettes=u32(p+8);
    if(!count || count>2048 || !palettes || palettes>256 || pixels>64*1024*1024)return -1;
    size_t records=(size_t)count*16,start=12+records+(size_t)palettes*512;
    if(start>bytes || pixels!=bytes-start)return -1;
    for(unsigned i=0;i<count;i++) {
        const unsigned char *record=p+12+i*16;
        unsigned w=u16(record),h=u16(record+2),offset=u32(record+8),palette=u32(record+12);
        if(!w || !h || palette>=palettes || (uint64_t)offset+(uint64_t)w*h>pixels)return -1;
        if(u32(record+4)==id) {
            *out=(pod_menu_bitmap){w,h,p+start+offset,p+12+records+palette*512};return 0;
        }
    }
    return -1;
}
static unsigned luminance(const pod_menu_bitmap *b,unsigned x,unsigned y) {
    uint16_t c=u16(b->palette+b->indices[y*b->width+x]*2);
    unsigned r=(c>>10)&31,g=(c>>5)&31,blue=c&31;
    return (r*54+g*183+blue*19)*255/(31*256);
}
int pod_menu_font_add(pod_menu_font *font,const pod_menu_bitmap *b,const char *text,
    unsigned left,unsigned top,unsigned right,unsigned bottom) {
    if(!font || !b || !text || left>=right || top>=bottom || right>b->width || bottom>b->height ||
       right-left>640 || bottom-top>64)return -1;
    unsigned first[64],last[64],groups=0,ink_top=bottom,ink_bottom=top;int in=0;
    for(unsigned x=left;x<right;x++) {
        unsigned ink=0;
        for(unsigned y=top;y<bottom;y++)if(luminance(b,x,y)<75) {
            ink++;if(y<ink_top)ink_top=y;if(y>ink_bottom)ink_bottom=y;
        }
        if(ink) {
            if(!in){if(groups==64)return -1;first[groups]=x;groups++;}
            last[groups-1]=x;in=1;
        } else in=0;
    }
    if(!groups || strlen(text)!=groups || ink_top>ink_bottom)return -1;
    unsigned source_height=ink_bottom-ink_top+1;
    for(unsigned k=0;k<groups;k++) {
        unsigned c=(unsigned char)text[k],source_width=last[k]-first[k]+1;
        unsigned width=(source_width*9+source_height/2)/source_height;
        if(!c || c>=128 || !width || width>16 || source_width>32 || source_height>32)return -1;
    }
    for(unsigned k=0;k<groups;k++) {
        unsigned c=(unsigned char)text[k];if(font->glyph[c].width)continue;
        pod_menu_glyph *g=&font->glyph[c];unsigned sw=last[k]-first[k]+1,sh=source_height;
        g->width=(sw*9+sh/2)/sh;g->height=9;
        for(unsigned y=0;y<9;y++)for(unsigned x=0;x<g->width;x++) {
            /* Four-by-four coverage samples retain the source's antialiasing
             * when the original 3 Laps digit is reduced to button text size. */
            unsigned sum=0;
            for(unsigned sy=0;sy<4;sy++)for(unsigned sx=0;sx<4;sx++) {
                unsigned ox=((x*8+2*sx+1)*sw)/(g->width*8);
                unsigned oy=((y*8+2*sy+1)*sh)/(9*8);
                unsigned v=luminance(b,first[k]+ox,ink_top+oy);
                sum+=v<170?(220-v)*255/220:0;
            }
            g->alpha[y*16+x]=(unsigned char)((sum+8)/16);
        }
    }
    return 0;
}
unsigned pod_menu_font_width(const pod_menu_font *font,const char *text) {
    if(!font || !text || !*text)return 0;
    unsigned result=0;
    for(;*text;text++) {
        unsigned c=(unsigned char)*text;if(c>=128 || !font->glyph[c].width)return 0;
        result+=font->glyph[c].width+1;if(result>1024)return 0;
    }
    return result-1;
}
int pod_menu_font_draw(const pod_menu_font *font,const char *text,void *pixels,
    unsigned width,unsigned height,size_t pitch,size_t bytes,int cx,int cy,uint16_t color) {
    unsigned extent=pod_menu_font_width(font,text);
    if(!extent || !pixels || !width || !height || pitch<(size_t)width*2 ||
       pitch>SIZE_MAX/height || bytes<pitch*height)return -1;
    int x=cx-(int)extent/2,y=cy-4;
    for(;*text;text++) {
        const pod_menu_glyph *g=&font->glyph[(unsigned char)*text];
        for(unsigned row=0;row<g->height;row++)for(unsigned col=0;col<g->width;col++) {
            int px=x+(int)col,py=y+(int)row;unsigned a=g->alpha[row*16+col];
            if(!a || px<0 || py<0 || (unsigned)px>=width || (unsigned)py>=height)continue;
            unsigned char *p=(unsigned char *)pixels+(size_t)py*pitch+px*2;uint16_t old=u16(p);
            unsigned r=(((old>>11)&31)*(255-a)+((color>>11)&31)*a+127)/255;
            unsigned green=(((old>>5)&63)*(255-a)+((color>>5)&63)*a+127)/255;
            unsigned blue=((old&31)*(255-a)+(color&31)*a+127)/255;
            uint16_t result=(uint16_t)(r<<11|green<<5|blue);memcpy(p,&result,2);
        }
        x+=g->width+1;
    }
    return 0;
}
