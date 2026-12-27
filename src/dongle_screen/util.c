/* Small helpers: text, keymap lookup, device names. */
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zmk/behavior.h>
#include <zmk/keymap.h>

#include <dongle_screen/dongle_screen.h>

void dongle_label_set(lv_obj_t *label, const char *text) {
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}

lv_coord_t dongle_text_width(const char *text, const lv_font_t *font) {
    lv_point_t size;
    lv_txt_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

void dongle_fit_text(char *out, size_t size, const char *text, const lv_font_t *font,
                     lv_coord_t max_w) {
    snprintf(out, size, "%s", text);
    for (size_t keep = strlen(out); keep > 0 && dongle_text_width(out, font) > max_w;) {
        keep--;
        while (keep > 0 && text[keep - 1] == ' ') {
            keep--;
        }
        snprintf(out, size, "%.*s...", (int)keep, text);
    }
}

const struct zmk_behavior_binding *dongle_binding_at(uint32_t position) {
    zmk_keymap_layer_id_t layer = zmk_keymap_layer_index_to_id(zmk_keymap_highest_layer_active());
    const struct zmk_behavior_binding *binding =
        zmk_keymap_get_layer_binding_at_idx(layer, position);
    return binding != NULL && binding->behavior_dev != NULL ? binding : NULL;
}

const char *dongle_usb_name(void) { return CONFIG_CORNE_DONGLE_NAME_USB; }

const char *dongle_bt_name(int slot) {
    static const char *const names[DONGLE_BT_SLOTS] = {
        CONFIG_CORNE_DONGLE_NAME_BT1,
        CONFIG_CORNE_DONGLE_NAME_BT2,
        CONFIG_CORNE_DONGLE_NAME_BT3,
        CONFIG_CORNE_DONGLE_NAME_BT4,
    };
    return slot >= 0 && slot < DONGLE_BT_SLOTS ? names[slot] : "Bluetooth";
}
