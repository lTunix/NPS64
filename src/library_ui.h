#ifndef NPS64_LIBRARY_UI_H
#define NPS64_LIBRARY_UI_H
#include "storage.h"
#include "updater.h"
#include <stdint.h>
/* Move .75s, insert .50s, then immediately approach and fade. */
#define NPS64_LIBRARY_LAUNCH_SECONDS 2.8
#define NPS64_LIBRARY_INSERT_END 1.25f
#define NPS64_LIBRARY_ZOOM_START NPS64_LIBRARY_INSERT_END
#define NPS64_LIBRARY_FADE_START 2.05f
void library_ui_init(void);
/* Negative progress restores normal browsing; 0..1 inserts and fades. */
void library_ui_launch(float progress);
void library_ui_draw(const Game *games,size_t count,size_t selected,uint32_t accent,const char *message,const char *updates,bool sidebar_focus,unsigned sidebar_selected);
void library_ui_modal(const Nps64UpdaterInfo *info,uint32_t accent);
void library_ui_settings(const char *title,const char *subtitle,const char *const *labels,unsigned count,unsigned selected,bool sidebar_focus,unsigned sidebar_selected,uint32_t accent,const char *message);
void library_ui_shutdown(void);
void library_ui_pause(const char *const *labels,unsigned count,unsigned selected,unsigned slot,uint32_t accent,const char *message,const char *updates);
void library_ui_cheats(const char *game,const char *const *rows,unsigned count,unsigned selected,unsigned first,unsigned total,uint32_t accent,const char *message);
#endif
