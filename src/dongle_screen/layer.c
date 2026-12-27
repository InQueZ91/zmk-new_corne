/*
 * Bottom bar: icon and name of the active layer, then Caps Lock (A) and Num Lock (1).
 *   white         the normal layer (Typing)
 *   blue          a layer that is on while a key is held
 *   filled purple a locked layer: it stays on until you leave it
 * A and 1: outline = off, filled = on. The PC reports their state.
 */
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/hid_indicators.h>
#include <zmk/keymap.h>
#include <zmk/events/hid_indicators_changed.h>
#include <zmk/events/layer_state_changed.h>

#include <corne/layer_hold_lock.h>
#include <dongle_screen/dongle_screen.h>

/* HID LED usage bits */
#define LED_NUM_LOCK BIT(0)
#define LED_CAPS_LOCK BIT(1)

struct key_light {
    lv_obj_t *box;
    lv_obj_t *glyph;
};

static lv_obj_t *bar, *stripe, *layer_icon, *layer_label;
static struct key_light caps_light, num_light;

struct bottom_state {
    zmk_keymap_layer_index_t index;
    const char *name;
    bool locked;
    bool caps;
    bool num;
};

static struct bottom_state bottom_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();
    zmk_hid_indicators_t leds = zmk_hid_indicators_get_current_profile();
    return (struct bottom_state){
        .index = index,
        .name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index)),
        .locked = index == LAYER_GAMING ||
                  (index == LAYER_MOUSEFN && !layer_hold_lock_is_momentary()),
        .caps = leds & LED_CAPS_LOCK,
        .num = leds & LED_NUM_LOCK,
    };
}

static void draw_light(struct key_light *light, bool on, bool locked, uint32_t on_bg,
                       uint32_t on_glyph) {
    uint32_t off = locked ? COLOR_LOCK_DIM : COLOR_DIM;
    lv_obj_set_style_bg_color(light->box, lv_color_hex(on_bg), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(light->box, on ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_color(light->box, lv_color_hex(on ? on_bg : off), LV_PART_MAIN);
    dongle_icon_color(light->glyph, on ? on_glyph : off);
}

static void bottom_update_cb(struct bottom_state s) {
    if (layer_label == NULL) {
        return;
    }
    dongle_pages_set_layer(s.index, !s.locked && s.index != LAYER_TYPING);

    uint32_t bg = s.locked ? COLOR_LOCK : COLOR_BAR;
    uint32_t ink = s.locked || s.index == LAYER_TYPING ? COLOR_TEXT : COLOR_BLE;

    lv_obj_set_style_bg_color(bar, lv_color_hex(bg), LV_PART_MAIN);
    lv_obj_set_style_bg_color(stripe, lv_color_hex(s.locked ? bg : ink), LV_PART_MAIN);

    if (s.index < LAYER_COUNT) {
        lv_img_set_src(layer_icon, &dongle_layer_icons[s.index]);
        dongle_icon_color(layer_icon, ink);
        lv_obj_clear_flag(layer_icon, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(layer_icon, LV_OBJ_FLAG_HIDDEN);
    }

    char text[24];
    if (s.name != NULL && s.name[0] != '\0') {
        dongle_fit_text(text, sizeof(text), s.name, &lv_font_montserrat_18, 105);
    } else {
        snprintf(text, sizeof(text), "Layer %u", (unsigned)s.index);
    }
    dongle_label_set(layer_label, text);
    lv_obj_set_style_text_color(layer_label, lv_color_hex(ink), LV_PART_MAIN);

    draw_light(&caps_light, s.caps, s.locked, COLOR_WARN, COLOR_BG);
    draw_light(&num_light, s.num, s.locked, s.locked ? COLOR_TEXT : COLOR_MUTED,
               s.locked ? COLOR_LOCK : COLOR_BG);
}

ZMK_DISPLAY_WIDGET_LISTENER(w_bottom, struct bottom_state, bottom_update_cb, bottom_get_state)
ZMK_SUBSCRIPTION(w_bottom, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(w_bottom, zmk_hid_indicators_changed);

/* &layer_lock became locked while still held: no layer event is raised for that. */
void layer_hold_lock_changed(void) { w_bottom_cb(NULL); }

static void create_light(struct key_light *light, lv_coord_t x, const lv_img_dsc_t *glyph) {
    light->box = dongle_box(bar, x, 5, 13, 15, COLOR_BAR);
    lv_obj_set_style_radius(light->box, 2, LV_PART_MAIN);
    lv_obj_set_style_border_width(light->box, 1, LV_PART_MAIN);
    light->glyph = lv_img_create(bar);
    lv_img_set_src(light->glyph, glyph);
    lv_obj_set_pos(light->glyph, x + 4, 9);
}

void dongle_layer_init(lv_obj_t *bottom_bar) {
    bar = bottom_bar;
    stripe = dongle_box(bar, 0, 0, SCREEN_W, 2, COLOR_TEXT);
    layer_icon = lv_img_create(bar);
    lv_obj_set_pos(layer_icon, 4, 7);
    create_light(&caps_light, 130, &dongle_icon_caps);
    create_light(&num_light, 145, &dongle_icon_num);

    layer_label = dongle_label(bar, &lv_font_montserrat_18, COLOR_TEXT);
    lv_obj_set_pos(layer_label, 21, 3);

    w_bottom_init();
}
