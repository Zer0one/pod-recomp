#pragma once
#include <stdint.h>
#include <stddef.h>
/* Original POD IMG: 12-byte header, 16-byte image records, RGB555 palettes,
 * then tightly packed indexed pixels. Views borrow immutable input bytes. */
typedef struct {
    unsigned width,height;const unsigned char *indices,*palette;
} pod_menu_bitmap;
int pod_menu_bitmap_find(const void *data,size_t bytes,unsigned id,pod_menu_bitmap *);
/* Runtime glyphs recovered from the user's existing button pictures. Nothing
 * binary-derived is embedded in the executable or written to a game file. */
typedef struct {unsigned char width,height,alpha[16*16];} pod_menu_glyph;
typedef struct {pod_menu_glyph glyph[128];} pod_menu_font;
/* Identify black letter columns within the reviewed text region. Expected
 * text excludes spaces. Existing glyphs retain their first original source.
 * Tall glyphs are area-filtered to the original button font's nine-pixel ink. */
int pod_menu_font_add(pod_menu_font *,const pod_menu_bitmap *,const char *text,
    unsigned left,unsigned top,unsigned right,unsigned bottom);
unsigned pod_menu_font_width(const pod_menu_font *,const char *text);
int pod_menu_font_draw(const pod_menu_font *,const char *text,void *rgb565,
    unsigned width,unsigned height,size_t pitch,size_t bytes,int center_x,int center_y,uint16_t color);
