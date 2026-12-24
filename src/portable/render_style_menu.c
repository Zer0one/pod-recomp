#include "render_style_menu.h"
#include "render_original_pipeline.h"
#include "menu_bitmap.h"
#include "win32hle.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
enum { WIDGET_BYTES=0xfc, MENU_BYTES=0x374 };
static uint32_t widgets;
static pod_menu_font bitmap_font;
static int (*open_asset)(void *,const char *,void **,size_t *);
static void *asset_opaque;
static unsigned background[2];
static uint32_t button_frame[4];
static uint32_t value_frame[4];
/* The third field label is prepared with the same original glyphs, but has
 * no selectable backend until the Direct3D renderer is implemented. */
static const char *const style_labels[]={"SOFTWARE","3DFX","DIRECT3D"};
static void (*changed)(void *);static void *changed_opaque;
static void pixel(uint32_t buffer,unsigned pitch,int x,int y,uint16_t color) {
    memcpy((unsigned char *)hle_ptr(buffer)+(size_t)y*pitch+x*2,&color,2);
}
static void draw(unsigned value) {
    if(!widgets || MEM32(0x539b54)!=0 || MEM8(0x674d34)!=4)return;
    uint32_t buffer=MEM32(0x661bd0),pitch=MEM32(0x6613cc);
    if(!buffer || pitch!=1280 || MEM32(0x661240)!=640 || MEM32(0x661244)!=480)return;
    uint32_t widget=widgets+value*WIDGET_BYTES;
    int y=MEM32(widget),x=MEM32(widget+8);
    /* Original main-menu button and difficulty-value frame (the same visual
     * vocabulary as Options). These are already loaded for this screen.
     * The pictures include baked labels; retain their frame/texture and erase
     * only the text interior before drawing this port's new labels. No game
     * pictures/fonts are embedded or written out by the extension. */
    unsigned image=background[value];
    unsigned width=value?value_frame[3]-value_frame[2]:MEM32(0x539b80+image*16);
    unsigned height=value?value_frame[1]-value_frame[0]:MEM32(0x539b84+image*16);
    if(width<24 || width>220 || height<16 || height>48 || x+(int)width>640 || y+(int)height>480)return;
    if(value) {
        /* The difficulty field's chrome is part of the original background,
         * outside its text sprite. Reuse the complete field already drawn
         * earlier in the same common MMX menu frame. */
        for(unsigned row=0;row<height;row++)memcpy(
            (unsigned char *)hle_ptr(buffer)+(y+row)*pitch+x*2,
            (unsigned char *)hle_ptr(buffer)+(value_frame[0]+row)*pitch+value_frame[2]*2,width*2);
    } else {
        /* The text sprite only contains the inset bevel. The larger metal
         * surround belongs to the main-menu background, just like the value
         * field's surround. Copy both from the already composed One Player
         * control, including its six-pixel border outside the widget rect. */
        unsigned framed_width=button_frame[3]-button_frame[2];
        unsigned framed_height=button_frame[1]-button_frame[0];
        if(x<6 || y<6 || x-6+(int)framed_width>640 || y-6+(int)framed_height>480)return;
        for(unsigned row=0;row<framed_height;row++)memcpy(
            (unsigned char *)hle_ptr(buffer)+(y-6+row)*pitch+(x-6)*2,
            (unsigned char *)hle_ptr(buffer)+(button_frame[0]+row)*pitch+button_frame[2]*2,framed_width*2);
    }
    unsigned margin=value?10:6;
    for(unsigned row=margin;row+margin<height;row++) {
        uint16_t gray=0;
        if(!value)memcpy(&gray,(unsigned char *)hle_ptr(buffer)+(y+row)*pitch+(x+8)*2,2);
        for(unsigned col=7;col+7<width;col++)pixel(buffer,pitch,x+col,y+row,gray);
    }
    /* The original menu draws keyboard/mouse focus around the widget after
     * composing its contents. Do not add another competing highlight here. */
    const char *label=value?style_labels[pod_render_pipeline_style()==POD_RENDER_3DFX?1:0]:"RENDER";
    pod_menu_font_draw(&bitmap_font,label,hle_ptr(buffer),640,480,pitch,(size_t)pitch*480,
        x+width/2,y+height/2,value?0x07e0:0);
}
static void label_draw(void){draw(0);RET(0,0);}
static void value_draw(void){draw(1);RET(0,0);}
static void activate(void) {
    pod_render_style style=pod_render_pipeline_style()==POD_RENDER_SOFTWARE?POD_RENDER_3DFX:POD_RENDER_SOFTWARE;
    if(!pod_render_pipeline_select(style)) {
        fprintf(stderr,"[render-style] %s\n",style==POD_RENDER_3DFX?"3Dfx":"Software");
        if(changed)changed(changed_opaque);
    }
    RET(0,0);
}
static const win32hle_shim shims[]={
    {"podRenderStyleActivate",activate},{"podRenderStyleLabel",label_draw},
    {"podRenderStyleValue",value_draw},{NULL,NULL}
};
void pod_render_style_menu_register(void){win32hle_register(shims);}
void pod_render_style_menu_changed(void (*callback)(void *),void *opaque){changed=callback;changed_opaque=opaque;}
void pod_render_style_menu_assets(int (*open)(void *,const char *,void **,size_t *),void *opaque) {
    open_asset=open;asset_opaque=opaque;
}
void pod_render_style_menu_close(void) {
    if(widgets)hle_free(hle_ptr(widgets));
    widgets=0;memset(&bitmap_font,0,sizeof bitmap_font);changed=NULL;changed_opaque=NULL;
    open_asset=NULL;asset_opaque=NULL;
}
static int original_glyphs(void) {
    static const struct {const char *file;unsigned id;const char *label;} sources[]={
        {"0",281,"ONEPLAYER"},{"0",285,"VIEWRECORDS"},{"0",282,"OPTIONS"},
        {"10",64,"SOUNDFX"},{"18",187,"3LAPS"}
    };
    const char *loaded=NULL;void *data=NULL;size_t bytes=0;int result=-1;
    if(!open_asset)return -1;
    for(unsigned i=0;i<sizeof sources/sizeof sources[0];i++) {
        if(!loaded || strcmp(loaded,sources[i].file)) {
            free(data);data=NULL;
            char path[128];snprintf(path,sizeof path,"C:\\DATA\\BINARY\\MIMG\\ENGLISH\\%s.IMG",sources[i].file);
            if(open_asset(asset_opaque,path,&data,&bytes))goto done;
            loaded=sources[i].file;
        }
        pod_menu_bitmap image;
        if(pod_menu_bitmap_find(data,bytes,sources[i].id,&image))goto done;
        unsigned left=7,top=6,right=image.width-7,bottom=image.height-6;
        if(sources[i].id==187){left=30;top=10;right=110;bottom=32;}
        if(pod_menu_font_add(&bitmap_font,&image,sources[i].label,left,top,right,bottom))goto done;
    }
    if(!pod_menu_font_width(&bitmap_font,"RENDER"))goto done;
    for(unsigned i=0;i<sizeof style_labels/sizeof style_labels[0];i++) {
        unsigned width=pod_menu_font_width(&bitmap_font,style_labels[i]);
        if(!width || width>value_frame[3]-value_frame[2]-20)goto done;
    }
    result=0;
done:
    free(data);return result;
}
void pod_render_style_menu_loaded(void) {
    if(widgets || pod_render_pipeline_select(pod_render_pipeline_style()))return;
    uint32_t menu=MEM32(0x539a2c),options=MEM32(0x539a2c+10*4);
    if(!menu || !options || MEM32(menu+0x50)!=8 || MEM32(options+0x50)!=27 ||
       strcmp(hle_ptr(menu),"Menu racine"))return;
    background[0]=MEM32(MEM32(menu+0x54)+0x78);
    background[1]=MEM32(MEM32(menu+0x54+7*4)+0xa8);
    memcpy(value_frame,hle_ptr(MEM32(menu+0x54+7*4)),sizeof value_frame);
    memcpy(button_frame,hle_ptr(MEM32(menu+0x54)),sizeof button_frame);
    if(button_frame[0]<6 || button_frame[2]<6 || button_frame[1]>474 || button_frame[3]>634)return;
    button_frame[0]-=6;button_frame[1]+=6;button_frame[2]-=6;button_frame[3]+=6;
    if(value_frame[3]<=value_frame[2] || value_frame[1]<=value_frame[0] ||
       value_frame[3]>640 || value_frame[1]>480)return;
    unsigned last_bottom=0;
    for(unsigned i=0;i<8;i++) {
        uint32_t existing=MEM32(menu+0x54+i*4);
        if(MEM32(existing+0x70)>0 && MEM32(existing+4)>last_bottom)last_bottom=MEM32(existing+4);
    }
    /* The original menu layout is a 640x480 logical canvas. Its viewport
     * globals have not been initialized yet at this script-load boundary. */
    unsigned canvas_height=480;
    if(last_bottom>=canvas_height)return;
    unsigned top_margin=canvas_height-last_bottom,center=top_margin+16;
    unsigned field_height=value_frame[1]-value_frame[0];
    if(center<field_height/2 || top_margin+32>153)return;
    if(original_glyphs()) {
        fprintf(stderr,"[render-style] original bitmap labels unavailable\n");return;
    }
    widgets=hle_va(hle_alloc(2*WIDGET_BYTES));
    if(!widgets)return;
    for(unsigned i=0;i<2;i++) {
        uint32_t widget=widgets+i*WIDGET_BYTES;
        uint32_t original=MEM32(options+0x54+(i?9:0)*4);
        memcpy(hle_ptr(widget),hle_ptr(original),WIDGET_BYTES);
        memset(hle_ptr(widget+0x10),0,64);MEM8(widget+0x51)=1;MEM8(widget+0x53)=2;
        MEM32(widget)=i?center-field_height/2:top_margin;
        MEM32(widget+4)=MEM32(widget)+(i?field_height:32);
        MEM32(widget+8)=i?value_frame[2]:195;MEM32(widget+12)=i?value_frame[3]:305;
        MEM16(widget+0x60)=5;MEM16(widget+0x62)=i?4:0;
        MEM16(widget+0x64)=8;MEM16(widget+0x66)=9;
        MEM32(widget+0x68)=hle_resolve("podRenderStyleActivate");
        MEM32(widget+0x70)=1;MEM32(widget+0x74)=8;
        MEM32(widget+0x78)=hle_resolve(i?"podRenderStyleValue":"podRenderStyleLabel");
        MEM32(menu+0x54+(8+i)*4)=widget;
    }
    MEM32(menu+0x50)=10;
    MEM16(MEM32(menu+0x54)+0x60)=8; /* Up from One Player. */
    MEM16(MEM32(menu+0x54+5*4)+0x62)=8; /* Down from View Records. */
    fprintf(stderr,"[render-style] attached main-menu widgets with original bitmap glyphs; top margin=%u\n",top_margin);
}
