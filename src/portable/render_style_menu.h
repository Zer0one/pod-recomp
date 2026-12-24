#pragma once
#include <stddef.h>
/* Original MMX menu widget extension. Shared POD/UI policy only: the standalone
 * registers the callbacks and owns persistence, files and application lifetime. */
void pod_render_style_menu_register(void);
void pod_render_style_menu_loaded(void);
void pod_render_style_menu_close(void);
void pod_render_style_menu_changed(void (*callback)(void *),void *opaque);
/* Reader transfers a malloc-owned raw asset buffer. Files/VFS belong to host. */
void pod_render_style_menu_assets(int (*open)(void *,const char *,void **,size_t *),void *opaque);
