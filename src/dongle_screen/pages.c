/*
 * Pages of the middle strip: typing cat, connections. &screen_page (a key or the knob on the
 * Setting layer) moves between them: parameter 0 = next, 1 = previous.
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

enum { PAGE_CAT, PAGE_CONNECTIONS, PAGE_COUNT };

static lv_obj_t *pages[PAGE_COUNT];
static uint8_t current;
static atomic_t pending_steps;

static void show_page(uint8_t page) {
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        if (i == page) {
            lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    current = page;
    dongle_connections_set_visible(page == PAGE_CONNECTIONS);
}

static void step_work_cb(struct k_work *work) {
    ARG_UNUSED(work);
    int steps = (int)atomic_set(&pending_steps, 0) % PAGE_COUNT;
    if (pages[0] == NULL || steps == 0) {
        return;
    }
    show_page((current + PAGE_COUNT + steps) % PAGE_COUNT);
    dongle_state_set_page(current);
}
static K_WORK_DEFINE(step_work, step_work_cb);

void dongle_pages_init(lv_obj_t *middle) {
    for (uint8_t i = 0; i < PAGE_COUNT; i++) {
        pages[i] = dongle_box(middle, 0, 0, SCREEN_W, MID_H, COLOR_BG);
    }
    dongle_cat_init(pages[PAGE_CAT]);
    dongle_connections_init(pages[PAGE_CONNECTIONS]);

    uint8_t saved = dongle_state_get().page;
    show_page(saved < PAGE_COUNT ? saved : PAGE_CAT);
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
