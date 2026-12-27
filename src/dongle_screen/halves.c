/*
 * Left / right half batteries, at the left and right ends of the top bar.
 *
 *   [78]   filled by level: green > 30, amber > 20, red <= 20, with the number inside
 *   [--]   red outline: half offline
 *
 * A pop-up appears when a half goes offline or drops to 20%.
 *
 * How connection is known: when a half disconnects, ZMK v0.3.0's split central
 * reports battery level 0 for it (split/bluetooth/central.c), and it fetches the
 * real level again after reconnecting. So level 0 = offline.
 *
 * How left/right is known: ZMK numbers the halves by connection order (slot 0/1),
 * not by side. Every key press carries its slot (event->source) and its key
 * position; which positions are on the left half: DONGLE_LEFT_POSITIONS. The first key
 * press after boot fixes the mapping. Until then slot 0 is shown on the left (a guess),
 * and pop-ups say "Keyboard half" instead of naming a side.
 */
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/split/central.h>

#include <dongle_screen/dongle_screen.h>

#define HALVES 2

/* side_of_slot[slot] = DONGLE_SIDE_LEFT / DONGLE_SIDE_RIGHT. Written from the event thread,
 * read on the display queue; single bytes, so no tearing. */
static volatile uint8_t side_of_slot[HALVES] = {DONGLE_SIDE_LEFT, DONGLE_SIDE_RIGHT};
static volatile bool sides_known;

struct half_widget {
    lv_obj_t *body;
    lv_obj_t *fill;
    lv_obj_t *nub;
    lv_obj_t *pct;
};
static struct half_widget halves[HALVES]; /* indexed by side */
static bool halves_ready;

struct halves_state {
    uint8_t level[HALVES]; /* indexed by slot; 0 = offline / unknown */
};
static uint8_t level_cache[HALVES];

#define BODY_W 25
#define BODY_H 14
#define BODY_Y 3
#define FILL_W (BODY_W - 4)
#define LEVEL_LOW 20
#define LEVEL_WARN 30

static void draw_half(struct half_widget *w, uint8_t level) {
    bool online = level > 0;
    uint32_t frame = level > LEVEL_LOW ? COLOR_MUTED : COLOR_BAD;
    uint32_t fill = level > LEVEL_WARN  ? COLOR_GOOD_FILL
                    : level > LEVEL_LOW ? COLOR_WARN_FILL
                                        : COLOR_BAD;

    lv_obj_set_style_border_color(w->body, lv_color_hex(frame), LV_PART_MAIN);
    lv_obj_set_style_bg_color(w->nub, lv_color_hex(frame), LV_PART_MAIN);
    lv_obj_set_width(w->fill, online ? MAX(1, FILL_W * MIN(level, 100) / 100) : 0);
    lv_obj_set_style_bg_color(w->fill, lv_color_hex(fill), LV_PART_MAIN);

    char text[4] = "--";
    if (online) {
        snprintf(text, sizeof(text), "%u", (unsigned)MIN(level, 100));
    }
    dongle_label_set(w->pct, text);
    lv_obj_set_style_text_color(w->pct, lv_color_hex(online ? COLOR_TEXT : COLOR_BAD),
                                LV_PART_MAIN);
}

/* level_before 0 = was offline or not seen yet. */
static void half_popup(uint8_t slot, uint8_t level_before, uint8_t level) {
    const char *caption = !sides_known                             ? "Keyboard half"
                          : side_of_slot[slot] == DONGLE_SIDE_LEFT ? "Left half"
                                                                   : "Right half";
    static bool low_shown[HALVES];

    if (level > LEVEL_LOW + 5) {
        low_shown[slot] = false; /* charged again; the margin stops repeats around 20% */
    }
    if (level_before > 0 && level == 0) {
        dongle_popup(DONGLE_POPUP_BAD, caption, "Offline", "Asleep or no power", COLOR_MUTED, 4000);
    } else if (level > 0 && level <= LEVEL_LOW && !low_shown[slot]) {
        low_shown[slot] = true;
        char title[8];
        snprintf(title, sizeof(title), "%u%%", (unsigned)level);
        dongle_popup(DONGLE_POPUP_WARN, caption, title, "Charge soon", COLOR_WARN, 4000);
    }
}

static struct halves_state halves_get_state(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev =
        eh ? as_zmk_peripheral_battery_state_changed(eh) : NULL;

    if (ev != NULL && ev->source < HALVES) {
        level_cache[ev->source] = ev->state_of_charge;
    } else if (ev == NULL) {
        for (uint8_t i = 0; i < HALVES; i++) {
            uint8_t lvl = 0;
            if (zmk_split_central_get_peripheral_battery_level(i, &lvl) == 0) {
                level_cache[i] = lvl;
            }
        }
    }

    struct halves_state s;
    memcpy(s.level, level_cache, sizeof(s.level));
    return s;
}

static void halves_update_cb(struct halves_state s) {
    static uint8_t level_before[HALVES];

    if (!halves_ready) {
        return;
    }
    for (uint8_t slot = 0; slot < HALVES; slot++) {
        half_popup(slot, level_before[slot], s.level[slot]);
        level_before[slot] = s.level[slot];
        draw_half(&halves[side_of_slot[slot] & 1], s.level[slot]);
    }
}

ZMK_DISPLAY_WIDGET_LISTENER(w_halves, struct halves_state, halves_update_cb, halves_get_state)
ZMK_SUBSCRIPTION(w_halves, zmk_peripheral_battery_state_changed);

/* Learn which slot is the left half from key presses. Never consumes the event. */
static int side_listener_cb(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev == NULL || !ev->state || ev->source >= HALVES ||
        ev->position >= DONGLE_POSITION_COUNT) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    uint8_t side = dongle_position_side(ev->position);
    sides_known = true;
    if (side_of_slot[ev->source] != side) {
        side_of_slot[ev->source] = side;
        side_of_slot[1 - ev->source] = 1 - side;
        if (zmk_display_is_initialized()) {
            k_work_submit_to_queue(zmk_display_work_q(), &w_halves_work);
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(dongle_side, side_listener_cb);
ZMK_SUBSCRIPTION(dongle_side, zmk_position_state_changed);

/* The parts are siblings, not children of the body, so its border does not shift them. */
static void create_half(struct half_widget *w, lv_obj_t *parent, lv_coord_t x, lv_coord_t nub_x) {
    w->body = dongle_box(parent, x, BODY_Y, BODY_W, BODY_H, COLOR_BAR);
    lv_obj_set_style_border_width(w->body, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(w->body, lv_color_hex(COLOR_BAD), LV_PART_MAIN);

    w->nub = dongle_box(parent, nub_x, BODY_Y + 4, 2, 6, COLOR_BAD);
    w->fill = dongle_box(parent, x + 2, BODY_Y + 2, 0, BODY_H - 4, COLOR_BAD);

    w->pct = dongle_label(parent, &lv_font_montserrat_12, COLOR_BAD);
    lv_label_set_long_mode(w->pct, LV_LABEL_LONG_CLIP);
    lv_obj_set_width(w->pct, BODY_W);
    lv_obj_set_style_text_align(w->pct, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_pos(w->pct, x, BODY_Y);
    lv_label_set_text(w->pct, "--");
}

void dongle_halves_init(lv_obj_t *top_bar) {
    create_half(&halves[DONGLE_SIDE_LEFT], top_bar, 3, 3 + BODY_W);
    create_half(&halves[DONGLE_SIDE_RIGHT], top_bar, SCREEN_W - 3 - BODY_W,
                SCREEN_W - 3 - BODY_W - 2);
    halves_ready = true;
    w_halves_init();
}
