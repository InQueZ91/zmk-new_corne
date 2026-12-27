/*
 * One pop-up box over the middle strip, used for every message.
 *   blue = information, amber = warning, red = problem or a dangerous key being held
 * It hides by itself. Everything here runs on the display work queue.
 */
#include <zephyr/kernel.h>
#include <zmk/display.h>

#include <dongle_screen/dongle_screen.h>

#define BOX_X 10
#define BOX_Y 8
#define BOX_W 140
#define BOX_H 66
#define FRAME 2
#define INNER_W (BOX_W - 2 * FRAME)
#define BAR_W 116

static lv_obj_t *frame, *caption_label, *title_label, *status_label, *bar_back, *bar_fill;
static enum dongle_popup_kind shown_kind;
static struct k_work_delayable hide_work;

static void set_hidden(lv_obj_t *obj, bool hidden) {
    if (hidden) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

static void hide_cb(struct k_work *work) {
    ARG_UNUSED(work);
    set_hidden(frame, true);
}

static lv_obj_t *line(lv_obj_t *parent, const lv_font_t *font, uint32_t color, lv_coord_t y) {
    lv_obj_t *l = dongle_label(parent, font, color);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(l, INNER_W);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_pos(l, 0, y);
    lv_label_set_text(l, "");
    return l;
}

void dongle_popup_init(lv_obj_t *middle) {
    k_work_init_delayable(&hide_work, hide_cb);

    /* The frame is a filled box with a smaller box inside. */
    frame = dongle_box(middle, BOX_X, BOX_Y, BOX_W, BOX_H, COLOR_BLE);
    lv_obj_t *inner = dongle_box(frame, FRAME, FRAME, INNER_W, BOX_H - 2 * FRAME, COLOR_BAR);

    caption_label = line(inner, &lv_font_montserrat_12, COLOR_MUTED, 4);
    title_label = line(inner, &lv_font_montserrat_20, COLOR_TEXT, 18);
    status_label = line(inner, &lv_font_montserrat_12, COLOR_MUTED, 43);
    bar_back = dongle_box(inner, (INNER_W - BAR_W) / 2, 48, BAR_W, 6, COLOR_DIM);
    bar_fill = dongle_box(inner, (INNER_W - BAR_W) / 2, 48, 0, 6, COLOR_BAD);
    set_hidden(frame, true);
}

static bool show(enum dongle_popup_kind kind, const char *caption, const char *title,
                 uint32_t show_ms) {
    static const uint32_t colors[] = {
        [DONGLE_POPUP_INFO] = COLOR_BLE,
        [DONGLE_POPUP_WARN] = COLOR_WARN,
        [DONGLE_POPUP_BAD] = COLOR_BAD,
    };
    if (frame == NULL) {
        return false;
    }
    if (!lv_obj_has_flag(frame, LV_OBJ_FLAG_HIDDEN) && shown_kind == DONGLE_POPUP_BAD &&
        kind != DONGLE_POPUP_BAD) {
        return false;
    }
    shown_kind = kind;

    char fitted[32];
    dongle_fit_text(fitted, sizeof(fitted), title, &lv_font_montserrat_20, INNER_W - 8);
    dongle_label_set(caption_label, caption);
    dongle_label_set(title_label, fitted);
    lv_obj_set_style_bg_color(frame, lv_color_hex(colors[kind]), LV_PART_MAIN);
    set_hidden(frame, false);
    k_work_reschedule_for_queue(zmk_display_work_q(), &hide_work, K_MSEC(show_ms));
    return true;
}

void dongle_popup(enum dongle_popup_kind kind, const char *caption, const char *title,
                  const char *status, uint32_t status_color, uint32_t show_ms) {
    if (!show(kind, caption, title, show_ms)) {
        return;
    }
    dongle_label_set(status_label, status);
    lv_obj_set_style_text_color(status_label, lv_color_hex(status_color), LV_PART_MAIN);
    set_hidden(status_label, false);
    set_hidden(bar_back, true);
    set_hidden(bar_fill, true);
}

void dongle_popup_progress(const char *caption, const char *title, uint8_t percent,
                           uint32_t show_ms) {
    if (!show(DONGLE_POPUP_BAD, caption, title, show_ms)) {
        return;
    }
    set_hidden(status_label, true);
    set_hidden(bar_back, false);
    set_hidden(bar_fill, percent == 0);
    lv_obj_set_width(bar_fill, BAR_W * MIN(percent, 100) / 100);
}
