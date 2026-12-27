/*
 * Connections page: the Bluetooth slots and how long the dongle has been running.
 * Refreshed every REFRESH_MS, and only while the page is visible.
 */
#include <stdio.h>
#include <zephyr/kernel.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>

#include <dongle_screen/dongle_screen.h>

#define REFRESH_MS 1000
#define ROW_H 15
#define NAME_W 72

BUILD_ASSERT(ZMK_BLE_PROFILE_COUNT >= DONGLE_BT_SLOTS, "fewer Bluetooth profiles than slots");

static struct {
    lv_obj_t *number;
    lv_obj_t *name;
    lv_obj_t *status;
} rows[DONGLE_BT_SLOTS];
static lv_obj_t *uptime_label;
static struct k_work_delayable refresh_work;

static lv_obj_t *cell(lv_obj_t *page, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                      lv_text_align_t align, uint32_t color) {
    lv_obj_t *l = dongle_label(page, &lv_font_montserrat_12, color);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(l, w);
    lv_obj_set_style_text_align(l, align, LV_PART_MAIN);
    lv_obj_set_pos(l, x, y);
    lv_label_set_text(l, "");
    return l;
}

static void refresh_row(int slot) {
    bool selected = zmk_ble_active_profile_index() == slot;
    bool typing = selected && zmk_endpoints_selected().transport == ZMK_TRANSPORT_BLE;
    const char *status;
    uint32_t color = COLOR_MUTED;

    if (zmk_ble_profile_is_connected(slot)) {
        status = typing ? "Active" : "Connected";
        color = typing ? COLOR_BLE : COLOR_MUTED;
    } else if (zmk_ble_profile_is_open(slot)) {
        status = selected ? "Pairing" : "Empty";
        color = selected ? COLOR_WARN : COLOR_MUTED;
    } else {
        status = selected ? "Waiting" : "Saved";
        color = selected ? COLOR_WARN : COLOR_MUTED;
    }

    dongle_label_set(rows[slot].status, status);
    if (lv_obj_get_style_text_color(rows[slot].status, LV_PART_MAIN).full !=
        lv_color_hex(color).full) {
        lv_obj_set_style_text_color(rows[slot].status, lv_color_hex(color), LV_PART_MAIN);
        lv_obj_set_style_text_color(rows[slot].number, lv_color_hex(color), LV_PART_MAIN);
    }
}

static void refresh_cb(struct k_work *work) {
    ARG_UNUSED(work);
    for (int slot = 0; slot < DONGLE_BT_SLOTS; slot++) {
        refresh_row(slot);
    }

    char text[24];
    uint32_t minutes = (uint32_t)(k_uptime_get() / 60000);
    if (minutes < 60) {
        snprintf(text, sizeof(text), "%u min", (unsigned)minutes);
    } else if (minutes < 24 * 60) {
        snprintf(text, sizeof(text), "%uh %um", (unsigned)(minutes / 60), (unsigned)(minutes % 60));
    } else {
        snprintf(text, sizeof(text), "%ud %uh", (unsigned)(minutes / 1440),
                 (unsigned)(minutes / 60 % 24));
    }
    dongle_label_set(uptime_label, text);

    k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_MSEC(REFRESH_MS));
}

void dongle_connections_set_visible(bool visible) {
    if (visible) {
        k_work_reschedule_for_queue(zmk_display_work_q(), &refresh_work, K_NO_WAIT);
    } else {
        k_work_cancel_delayable(&refresh_work);
    }
}

void dongle_connections_init(lv_obj_t *page) {
    k_work_init_delayable(&refresh_work, refresh_cb);

    for (int slot = 0; slot < DONGLE_BT_SLOTS; slot++) {
        lv_coord_t y = 2 + slot * ROW_H;
        char text[24];

        rows[slot].number = cell(page, 5, y, 12, LV_TEXT_ALIGN_LEFT, COLOR_MUTED);
        snprintf(text, sizeof(text), "%d", slot + 1);
        lv_label_set_text(rows[slot].number, text);

        rows[slot].name = cell(page, 19, y, NAME_W, LV_TEXT_ALIGN_LEFT, COLOR_TEXT);
        dongle_fit_text(text, sizeof(text), dongle_bt_name(slot), &lv_font_montserrat_12, NAME_W);
        lv_label_set_text(rows[slot].name, text);

        rows[slot].status = cell(page, 91, y, 64, LV_TEXT_ALIGN_RIGHT, COLOR_MUTED);
    }

    dongle_box(page, 0, 64, SCREEN_W, 1, COLOR_DIM);
    lv_label_set_text(cell(page, 5, 67, 70, LV_TEXT_ALIGN_LEFT, COLOR_MUTED), "Running");
    uptime_label = cell(page, 75, 67, 80, LV_TEXT_ALIGN_RIGHT, COLOR_TEXT);
}
