/*
 * Keys page: what each key does on the active layer, read from the keymap itself.
 *   text   what a tap does (hold functions are not shown)
 *   a dot  same as the layer below, or unused
 * The joystick and the knob are not shown.
 *
 * Drawn as one object: a box and labels per key would need most of LVGL's memory.
 */
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <dt-bindings/zmk/hid_usage_pages.h>
#include <dt-bindings/zmk/modifiers.h>
#include <dt-bindings/zmk/outputs.h>
#include <dt-bindings/zmk/pointing.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>

#include <dongle_screen/dongle_screen.h>

#define KEY_W 12
#define KEY_H 18
#define KEY_PITCH 13
#define HALF_GAP 4 /* extra space between the halves */
#define LINE_H 8   /* distance between the two lines of a small label */

/* Key positions of the 12 columns and the row of thumb keys; NO_KEY = nothing there. */
#define NO_KEY 0xFF
#define COLUMNS 12
static const uint8_t key_at[][COLUMNS] = {
    {0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12},
    {13, 14, 15, 16, 17, 18, 22, 23, 24, 25, 26, 27},
    {28, 29, 30, 31, 32, 33, 36, 37, 38, 39, 40, 41},
    {NO_KEY, NO_KEY, NO_KEY, 42, 43, 44, 45, 46, 47, NO_KEY, NO_KEY, NO_KEY},
};
#define ROWS ARRAY_SIZE(key_at)
static const lv_coord_t row_y[ROWS] = {1, 20, 40, 59};

/* Labels by HID keyboard usage. Two lines are separated by \n. */
static const char *const key_labels[] = {
    [0x04] = "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    [0x1E] = "1", "2", "3", "4", "5", "6", "7", "8", "9", "0",
    [0x28] = LV_SYMBOL_NEW_LINE, "Esc", LV_SYMBOL_BACKSPACE, "Tab", "Sp\nce",
    [0x2D] = "-", "=", "[", "]", "\\", "#", ";", "'", "`", ",", ".", "/",
    [0x39] = "Ca\nps", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F\n10", "F\n11", "F\n12",
    [0x46] = "Pr\nSc", "Sc\nLk", "Pa\nus", "Ins", LV_SYMBOL_HOME, "Pg\nUp", "Del", "En\nd", "Pg\nDn",
    [0x4F] = LV_SYMBOL_RIGHT, LV_SYMBOL_LEFT, LV_SYMBOL_DOWN, LV_SYMBOL_UP,
    [0x53] = "Nu\nm", "/", "*", "-", "+", LV_SYMBOL_NEW_LINE,
    [0x59] = "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", ".",
    [0xE0] = "Ct\nrl", "Sh\nift", "Alt", "Win", "Ct\nrl", "Sh\nift", "Alt", "Win",
};

/* The same keys with Shift, from usage 0x1E to 0x38. */
static const char *const shifted_labels[] = {
    "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", NULL, NULL, NULL, NULL,
    NULL, "_", "+", "{", "}", "|", "~", ":", "\"", "~", "<", ">", "?",
};

static const char *key_label(uint32_t encoded) {
    uint32_t page = (STRIP_MODS(encoded) >> 16) & 0xFF;
    uint32_t usage = encoded & 0xFFFF;
    uint32_t mods = SELECT_MODS(encoded);

    if (page == HID_USAGE_CONSUMER) {
        return LV_SYMBOL_AUDIO; /* volume, mute, play... */
    }
    if (page != HID_USAGE_KEY && page != 0) {
        return "?";
    }
    if ((mods & (MOD_LSFT | MOD_RSFT)) && usage >= 0x1E &&
        usage - 0x1E < ARRAY_SIZE(shifted_labels) && shifted_labels[usage - 0x1E] != NULL) {
        return shifted_labels[usage - 0x1E];
    }
    return usage < ARRAY_SIZE(key_labels) && key_labels[usage] != NULL ? key_labels[usage] : "?";
}

static const char *mouse_button_label(uint32_t button) {
    switch (button) {
    case MB1:
        return "M\n1";
    case MB2:
        return "M\n2";
    case MB3:
        return "M\n3";
    case MB4:
        return "M\n4";
    case MB5:
        return "M\n5";
    default:
        return "M";
    }
}

static const char *mouse_move_label(uint32_t move) {
    int16_t x = MOVE_X_DECODE(move), y = MOVE_Y_DECODE(move);
    return y < 0   ? "M\n" LV_SYMBOL_UP
           : y > 0 ? "M\n" LV_SYMBOL_DOWN
           : x < 0 ? "M\n" LV_SYMBOL_LEFT
                   : "M\n" LV_SYMBOL_RIGHT;
}

/* Scrolling up is positive, the opposite of moving the pointer. */
static const char *scroll_label(uint32_t scroll) {
    int16_t x = MOVE_X_DECODE(scroll), y = MOVE_Y_DECODE(scroll);
    return y > 0   ? "Sc\n" LV_SYMBOL_UP
           : y < 0 ? "Sc\n" LV_SYMBOL_DOWN
           : x < 0 ? "Sc\n" LV_SYMBOL_LEFT
                   : "Sc\n" LV_SYMBOL_RIGHT;
}

static const char *bt_label(uint32_t slot) {
    static const char *const labels[DONGLE_BT_SLOTS] = {"BT\n1", "BT\n2", "BT\n3", "BT\n4"};
    return slot < DONGLE_BT_SLOTS ? labels[slot] : "BT";
}

static const char *output_label(uint32_t output) {
    return output == OUT_USB ? LV_SYMBOL_USB : output == OUT_BLE ? LV_SYMBOL_BLUETOOTH : "Out";
}

/* A key does one of: a function of its first or second parameter, or always the same. */
struct key_kind {
    const char *behavior;
    const char *(*label)(uint32_t param);
    bool second_param; /* hold-taps: the tap is the second parameter */
    const char *text;
};

/* Standard behaviors the keymap does not use are not in the firmware, so they are skipped. */
#define KEY_KIND(node, ...)                                                                        \
    COND_CODE_1(DT_NODE_EXISTS(DT_NODELABEL(node)),                                                \
                ({.behavior = DEVICE_DT_NAME(DT_NODELABEL(node)), __VA_ARGS__}, ), ())

/* clang-format off */
static const struct key_kind key_kinds[] = {
    KEY_KIND(kp, .label = key_label)
    KEY_KIND(mt, .label = key_label, .second_param = true)
    KEY_KIND(lt, .label = key_label, .second_param = true)
    KEY_KIND(hold_to, .label = key_label, .second_param = true)
    KEY_KIND(mkp, .label = mouse_button_label)
    KEY_KIND(mmv, .label = mouse_move_label)
    KEY_KIND(msc, .label = scroll_label)
    KEY_KIND(bt_device, .label = bt_label)
    KEY_KIND(out, .label = output_label)
    KEY_KIND(mo, .text = "Fn")
    KEY_KIND(to, .text = "Fn")
    KEY_KIND(tog, .text = "Fn")
    KEY_KIND(layer_lock, .text = "Fn")
    KEY_KIND(hold_reset, .text = "Re\nset")
    KEY_KIND(hold_boot, .text = "Bo\not")
    KEY_KIND(hold_clear, .text = "Clr\n1")
    KEY_KIND(hold_clear_all, .text = "Clr\nall")
    KEY_KIND(rotate_screen, .text = "Ro\nt")
    KEY_KIND(screen_page, .text = "Pa\nge")
    KEY_KIND(rgb_ug, .text = "LE\nD")
};
/* clang-format on */

/* NULL = same as the layer below, or unused. */
static const char *binding_label(const struct zmk_behavior_binding *binding) {
    if (binding == NULL || binding->behavior_dev == NULL ||
        strcmp(binding->behavior_dev, DEVICE_DT_NAME(DT_NODELABEL(trans))) == 0 ||
        strcmp(binding->behavior_dev, DEVICE_DT_NAME(DT_NODELABEL(none))) == 0) {
        return NULL;
    }
    for (size_t i = 0; i < ARRAY_SIZE(key_kinds); i++) {
        const struct key_kind *kind = &key_kinds[i];
        if (strcmp(binding->behavior_dev, kind->behavior) == 0) {
            return kind->label == NULL
                       ? kind->text
                       : kind->label(kind->second_param ? binding->param2 : binding->param1);
        }
    }
    return "?"; /* a behavior this file does not know yet */
}

static lv_obj_t *canvas;
static const char *labels[ROWS][COLUMNS];

void dongle_keys_set_layer(uint8_t index) {
    zmk_keymap_layer_id_t layer = zmk_keymap_layer_index_to_id(index);

    for (size_t row = 0; row < ROWS; row++) {
        for (size_t col = 0; col < COLUMNS; col++) {
            uint8_t position = key_at[row][col];
            labels[row][col] =
                position == NO_KEY
                    ? NULL
                    : binding_label(zmk_keymap_get_layer_binding_at_idx(layer, position));
        }
    }
    if (canvas != NULL) {
        lv_obj_invalidate(canvas);
    }
}

static void draw_box(lv_draw_ctx_t *ctx, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                     uint32_t color) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    lv_area_t area = {.x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + h - 1};
    lv_draw_rect(ctx, &dsc, &area);
}

/* One line of text, centred on center_x but kept on the page. */
static void draw_line(lv_draw_ctx_t *ctx, const lv_area_t *page, lv_coord_t center_x, lv_coord_t y,
                      const char *text, const lv_font_t *font) {
    lv_coord_t w = dongle_text_width(text, font);
    lv_coord_t x = MAX(page->x1, MIN(center_x - w / 2, page->x2 + 1 - w));
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.color = lv_color_hex(COLOR_TEXT);
    dsc.font = font;
    dsc.flag = LV_TEXT_FLAG_EXPAND; /* never wrap */
    lv_area_t area = {
        .x1 = x, .y1 = y, .x2 = x + w - 1, .y2 = y + lv_font_get_line_height(font) - 1};
    lv_draw_label(ctx, &dsc, &area, text, NULL);
}

static void draw_label(lv_draw_ctx_t *ctx, const lv_area_t *page, lv_coord_t x, lv_coord_t y,
                       const char *label) {
    lv_coord_t center = x + KEY_W / 2;
    const char *second = strchr(label, '\n');

    if (second != NULL) {
        char first[8];
        size_t len = MIN((size_t)(second - label), sizeof(first) - 1);
        memcpy(first, label, len);
        first[len] = '\0';
        draw_line(ctx, page, center, y, first, &lv_font_montserrat_8);
        draw_line(ctx, page, center, y + LINE_H, second + 1, &lv_font_montserrat_8);
    } else if (label[1] == '\0') {
        draw_line(ctx, page, center, y + 2, label, &lv_font_montserrat_12);
    } else {
        draw_line(ctx, page, center, y + 5, label, &lv_font_montserrat_8);
    }
}

static void draw_cb(lv_event_t *e) {
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(e);
    lv_area_t page;
    lv_obj_get_coords(lv_event_get_target(e), &page);

    /* All the keys first: some labels are slightly wider than their key. */
    for (int pass = 0; pass < 2; pass++) {
        for (size_t row = 0; row < ROWS; row++) {
            for (size_t col = 0; col < COLUMNS; col++) {
                if (key_at[row][col] == NO_KEY) {
                    continue;
                }
                const char *label = labels[row][col];
                lv_coord_t x = page.x1 + col * KEY_PITCH + (col >= COLUMNS / 2 ? HALF_GAP : 0);
                lv_coord_t y = page.y1 + row_y[row];

                if (pass == 1) {
                    if (label != NULL) {
                        draw_label(ctx, &page, x, y, label);
                    }
                } else if (label != NULL) {
                    draw_box(ctx, x, y, KEY_W, KEY_H, COLOR_BAR);
                } else {
                    draw_box(ctx, x + 5, y + 8, 2, 2, COLOR_DIM);
                }
            }
        }
    }
}

void dongle_keys_init(lv_obj_t *page) {
    canvas = page;
    lv_obj_add_event_cb(page, draw_cb, LV_EVENT_DRAW_MAIN, NULL);
}
