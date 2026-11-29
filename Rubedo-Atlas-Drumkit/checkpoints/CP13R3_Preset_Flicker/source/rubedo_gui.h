#pragma once
#include <stdint.h>
#include "rubedo_engine.h"
#define RB_GUI_WIDTH 1512
#define RB_GUI_HEIGHT 1009
typedef struct RBGui {
 void *hwnd;
 // Persistent GDI backbuffer: all graphics compose off-screen before one BitBlt.
 void *paint_dc,*paint_bitmap,*paint_previous;int paint_width,paint_height;
 RubedoEngine *engine;
 void *callback_context;
 void (*kit_changed)(void*,double);void (*param_changed)(void*,unsigned,double);void (*map_changed)(void*);void (*state_changed)(void*);void (*audition_requested)(void*);uint8_t learn_active;
 uint32_t kit;
 uint32_t bank;
 uint32_t selected;
 uint32_t width,height;int dragging,drag_param,drag_y,hover_control;uint32_t changed_tick;uint8_t force,mode,routing;uint32_t last_tap_ms;uint32_t input_events;uint32_t last_input_ms;uint8_t editor_only,audition_serial;uint32_t ui_seen_seq,learn_seen_seq,unmapped_seen_seq,flash_until,learn_notice_until,unmapped_notice_until,routing_hint_until;
 uint16_t meter_display;int flash_pad;uint32_t pad_flash_until[24];uint8_t learn_notice;int unmapped_note;
 uint32_t map_notice_until;uint8_t map_notice; double dial_seen[16];uint32_t dial_selected; void *f_num,*f_name,*f_role,*f_midi,*f_title,*f_small,*f_kit,*f_dial_value;uint32_t font_height;
} RBGui;
int rb_gui_attach(RBGui*gui, void*host_parent, RubedoEngine*engine, void*context, void(*kit_changed)(void*,double));
void rb_gui_detach(RBGui*gui);
void rb_gui_show(RBGui*gui,int visible);
void rb_gui_size(RBGui*gui,uint32_t w,uint32_t h);
int rb_gui_asset_ready(void);

// Cross-platform menu-state primitives, called by native Win32 popups.
int rb_gui_choose_kit(RBGui*,unsigned kit);
int rb_gui_choose_instrument(RBGui*,unsigned pad);
