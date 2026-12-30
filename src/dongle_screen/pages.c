/*
 * The middle strip. &screen_page (a key or the knob on the Setting layer) moves between the
 * modes: parameter 0 = next, 1 = previous.
 *   Auto         typing cat; the key layout while a layer key is held
 *   Character    typing cat
 *   Keys         key layout of the active layer
 *   Connections  Bluetooth slots and running time
 * The dots show the mode: always on Keys and Connections, for a moment over the cat.
 * Pages switch at once: a sliding animation would redraw 160x84 pixels many times.
 */
#define DT_DRV_COMPAT zmk_behavior_screen_page

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/display.h>

#include <dongle_screen/dongle_screen.h>

/* In the order of the dots. The number is saved; a dongle without a saved one starts in Auto. */
enum mode { MODE_AUTO, MODE_CHARACTER, MODE_KEYS, MODE_CONNECTIONS, MODE_COUNT };
enum page { PAGE_CAT, PAGE_KEYS, PAGE_CONNECTIONS, PAGE_COUNT };

/* Counted from when the layer turns on. Space and Tab turn it on after 200 ms, so for them this
 * is half a second after the press. Short holds don't flash the layout. */
#define AUTO_DELAY_MS 300

#define DOT 3
#define DOT_PITCH 8
#define DOTS_W (MODE_COUNT * DOT_PITCH)
#define DOTS_Y 79 /* just below the last row of keys */
#define DOTS_ON_CAT_MS 2000

static lv_obj_t *pages[PAGE_COUNT];
static lv_obj_t *dots_box, *dots[MODE_COUNT];
static bool dots_on_cat;
static struct k_work_delayable dots_work;
static uint8_t mode;
static uint8_t layer;
static bool layer_held, held_long;
static struct k_work_delayable held_work;
static atomic_t pending_steps;

static enum page page_to_show(void) {
    switch (mode) {
    case MODE_AUTO:
        return held_long ? PAGE_KEYS : PAGE_CAT;
    case MODE_KEYS:
        return PAGE_KEYS;
    case MODE_CONNECTIONS:
        return PAGE_CONNECTIONS;
    default:
        return PAGE_CAT;
    }
}

static void update(void) {
    enum page page = page_to_show();

    if (page == PAGE_KEYS) {
        dongle_keys_set_layer(layer);
    }
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (i == page) {
            lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    dongle_connections_set_visible(page == PAGE_CONNECTIONS);

    for (int i = 0; i < MODE_COUNT; i++) {
        lv_obj_set_style_bg_color(dots[i], lv_color_hex(i == mode ? COLOR_TEXT : COLOR_DIM),
                                  LV_PART_MAIN);
    }
    if (page != PAGE_CAT || dots_on_cat) {
        lv_obj_clear_flag(dots_box, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dots_box, LV_OBJ_FLAG_HIDDEN);
    }
}

static void dots_cb(struct k_work *work) {
    ARG_UNUSED(work);
    dots_on_cat = false;
    update();
}

static void held_cb(struct k_work *work) {
    ARG_UNUSED(work);
    if (layer_held) {
        held_long = true;
        update();
    }
}

void dongle_pages_set_layer(uint8_t index, bool held) {
    if (index == layer && held == layer_held) {
        return; /* e.g. only Caps Lock changed */
    }
    if (held && !layer_held) {
        k_work_reschedule_for_queue(zmk_display_work_q(), &held_work, K_MSEC(AUTO_DELAY_MS));
    } else if (!held) {
        k_work_cancel_delayable(&held_work);
        held_long = false;
    }
    layer = index;
    layer_held = held;
    update();
}

static void step_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    int steps = (int)atomic_set(&pending_steps, 0) % MODE_COUNT;
    if (pages[0] == NULL || steps == 0) {
        return;
    }
    mode = (mode + MODE_COUNT + steps) % MODE_COUNT;
    dots_on_cat = true;
    k_work_reschedule_for_queue(zmk_display_work_q(), &dots_work, K_MSEC(DOTS_ON_CAT_MS));
    update();
    dongle_state_set_page(mode);
}
static K_WORK_DEFINE(step_work, step_work_cb);

void dongle_pages_init(lv_obj_t *middle) {
    k_work_init_delayable(&held_work, held_cb);
    k_work_init_delayable(&dots_work, dots_cb);
    for (int i = 0; i < PAGE_COUNT; i++) {
        pages[i] = dongle_box(middle, 0, 0, SCREEN_W, MID_H, COLOR_BG);
    }
    dongle_cat_init(pages[PAGE_CAT]);
    dongle_clock_init(pages[PAGE_CAT]); /* after the character: drawn on top of it */
    dongle_keys_init(pages[PAGE_KEYS]);
    dongle_connections_init(pages[PAGE_CONNECTIONS]);

    dots_box = dongle_box(middle, (SCREEN_W - DOTS_W) / 2, DOTS_Y, DOTS_W, DOT + 2, COLOR_BG);
    for (int i = 0; i < MODE_COUNT; i++) {
        dots[i] = dongle_box(dots_box, i * DOT_PITCH + (DOT_PITCH - DOT) / 2, 1, DOT, DOT, COLOR_DIM);
    }

    uint8_t saved = dongle_state_get().page;
    mode = saved < MODE_COUNT ? saved : MODE_AUTO;
    update();
}

static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    if (zmk_display_is_initialized()) {
        atomic_add(&pending_steps, binding->param1 == 0 ? 1 : -1);
        k_work_submit_to_queue(zmk_display_work_q(), &step_work);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api page_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
    .locality = BEHAVIOR_LOCALITY_CENTRAL,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &page_api);
