/*
 * corne_dongle 160x128 status screen: shared layout constants and helpers.
 *
 *   +--------------------------------------+  y = 0
 *   | [78]         USB  My PC         [92] |  top bar: left half, output, right half
 *   +--------------------------------------+  y = TOP_H
 *   |                                      |
 *   |            middle: pages             |  typing cat (160x84) or connections;
 *   |                                      |  pop-ups appear on top
 *   +--------------------------------------+  y = TOP_H + MID_H
 *   | (icon) Typing                  A  1  |  bottom bar: layer, Caps Lock, Num Lock
 *   +--------------------------------------+  y = 128
 */
#pragma once

#include <lvgl.h>

#define SCREEN_W 160
#define SCREEN_H 128
#define TOP_H 20
#define MID_H 84
#define BOTTOM_H (SCREEN_H - TOP_H - MID_H)

/*
 * "Midnight" palette: every colour of the screen is here. If COLOR_BG changes, also change
 * BG in scripts/make_cat_frames.py and rerun it.
 * Amber always means a warning and red always means a problem.
 */
#define COLOR_BG 0x101219
#define COLOR_BAR 0x1C2030
#define COLOR_TEXT 0xE6E8EE
#define COLOR_MUTED 0x9AA3B5     /* secondary text, frames */
#define COLOR_DIM 0x5A6070       /* inactive shapes; too dark for text that matters */
#define COLOR_BLE 0x4DA3FF       /* Bluetooth, layer while held, information */
#define COLOR_LOCK 0x6546B8      /* bottom bar of a locked layer (light text on it) */
#define COLOR_LOCK_DIM 0x9B84DC  /* inactive shapes on COLOR_LOCK */
#define COLOR_GOOD 0x5CD67A
#define COLOR_WARN 0xFFB347
#define COLOR_BAD 0xFF5C5C
#define COLOR_GOOD_FILL 0x28703F /* battery fill, dark enough for light digits */
#define COLOR_WARN_FILL 0x9A6210

/* Layer indexes in config/eyelash_corne.keymap */
enum dongle_layer {
    LAYER_TYPING,
    LAYER_GAMING,
    LAYER_NUMROW,
    LAYER_NAVPAD,
    LAYER_MOUSEFN,
    LAYER_SETTING,
    LAYER_GAMEROW,
    LAYER_COUNT,
};

/* A plain rectangle: no theme styles, no border, no padding, not scrollable. */
static inline lv_obj_t *dongle_box(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                                   lv_coord_t h, uint32_t bg) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return o;
}

static inline lv_obj_t *dongle_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(l, lv_color_hex(color), LV_PART_MAIN);
    return l;
}

/*
 * Bit n set = key position n is on the LEFT half (48 positions). Derived from
 * default_transform in corne_dongle.overlay: columns 0-6 are the left half,
 * columns 7-13 the right half (right half uses col-offset 7).
 * Left positions: 0-5, 13-18, 28-34, 42-44.
 */
#define DONGLE_LEFT_POSITIONS 0x1c07f007e03fULL
#define DONGLE_POSITION_COUNT 48

static inline bool dongle_position_is_left(uint32_t position) {
    return position < DONGLE_POSITION_COUNT && ((DONGLE_LEFT_POSITIONS >> position) & 1ULL);
}

/* Which half a key position belongs to. Also indexes per-side arrays. */
enum dongle_side { DONGLE_SIDE_LEFT, DONGLE_SIDE_RIGHT };

static inline enum dongle_side dongle_position_side(uint32_t position) {
    return dongle_position_is_left(position) ? DONGLE_SIDE_LEFT : DONGLE_SIDE_RIGHT;
}

/* 1-bit icons (icons.c), indexed by enum dongle_layer. Coloured with dongle_icon_color(). */
extern const lv_img_dsc_t dongle_layer_icons[LAYER_COUNT];
extern const lv_img_dsc_t dongle_icon_caps, dongle_icon_num;

static inline void dongle_icon_color(lv_obj_t *img, uint32_t color) {
    lv_obj_set_style_img_recolor(img, lv_color_hex(color), LV_PART_MAIN);
    /* LVGL reads the recolor only when its opacity is set; otherwise the icon is black. */
    lv_obj_set_style_img_recolor_opa(img, LV_OPA_COVER, LV_PART_MAIN);
}

/* Changes a label only when needed, so nothing is redrawn for the same text. */
void dongle_label_set(lv_obj_t *label, const char *text);

lv_coord_t dongle_text_width(const char *text, const lv_font_t *font);

/* Copies text to out, cut with "..." when wider than max_w. */
void dongle_fit_text(char *out, size_t size, const char *text, const lv_font_t *font,
                     lv_coord_t max_w);

/* What a key does on the layer that is active now; NULL if unknown. */
struct zmk_behavior_binding;
const struct zmk_behavior_binding *dongle_binding_at(uint32_t position);

/* Names set in corne_dongle.conf (CONFIG_CORNE_DONGLE_NAME_*). */
#define DONGLE_BT_SLOTS 4
const char *dongle_usb_name(void);
const char *dongle_bt_name(int slot);

/*
 * Pop-ups (popup.c). Display work queue only.
 * The newest pop-up replaces the old one, except that a red one is only replaced by another red.
 */
enum dongle_popup_kind { DONGLE_POPUP_INFO, DONGLE_POPUP_WARN, DONGLE_POPUP_BAD };
void dongle_popup_init(lv_obj_t *middle);
void dongle_popup(enum dongle_popup_kind kind, const char *caption, const char *title,
                  const char *status, uint32_t status_color, uint32_t show_ms);
/* Like dongle_popup(), with a bar instead of the status line. Call again to move the bar. */
void dongle_popup_progress(const char *caption, const char *title, uint8_t percent,
                           uint32_t show_ms);

/* Remembered across restarts (state.c). */
struct dongle_state {
    uint8_t page;
    uint8_t rotated;
};
struct dongle_state dongle_state_get(void);
void dongle_state_set_page(uint8_t page);
void dongle_state_set_rotated(bool rotated);

/* What the weather icon shows. pc-sync/dongle_sync.ps1 sends these numbers. */
enum dongle_weather {
    DONGLE_WEATHER_CLEAR,
    DONGLE_WEATHER_NIGHT, /* clear, after sunset */
    DONGLE_WEATHER_PARTLY,
    DONGLE_WEATHER_CLOUDY,
    DONGLE_WEATHER_FOG,
    DONGLE_WEATHER_RAIN,
    DONGLE_WEATHER_SNOW,
    DONGLE_WEATHER_STORM,
    DONGLE_WEATHER_COUNT,
};
#define DONGLE_WEATHER_ICON_W 16
extern const lv_img_dsc_t dongle_weather_icons[DONGLE_WEATHER_COUNT];

/* The last time and weather the PC sent (pc_data.c). The uptimes say when each was true. */
struct dongle_pc_data {
    bool has_time;
    bool has_weather;
    uint32_t local_time; /* seconds since 1970, local time */
    int64_t time_uptime;
    int64_t weather_uptime;
    uint8_t weather; /* enum dongle_weather */
    int8_t temp, low, high;
};
struct dongle_pc_data dongle_pc_data_get(void);
/* A message from the PC, over USB or Bluetooth. 0, or -EINVAL if it is not a valid one. */
int dongle_pc_data_receive(const uint8_t *report, size_t len);

/* Time and weather beside the character (clock_weather.c). Refresh can be called anywhere. */
void dongle_clock_init(lv_obj_t *page);
void dongle_clock_refresh(void);

/* Pages of the middle strip (pages.c). */
void dongle_pages_init(lv_obj_t *middle);
/* The active layer, and whether a key is holding it on (not Typing, not locked). */
void dongle_pages_set_layer(uint8_t index, bool held);
void dongle_connections_init(lv_obj_t *page);
void dongle_keys_init(lv_obj_t *page);
void dongle_keys_set_layer(uint8_t index);
void dongle_connections_set_visible(bool visible);

void dongle_output_init(lv_obj_t *top_bar);
void dongle_halves_init(lv_obj_t *top_bar);
void dongle_layer_init(lv_obj_t *bottom_bar);
void dongle_cat_init(lv_obj_t *page);
void dongle_reset_reason_show(void);
void dongle_rotate_restore(void);
