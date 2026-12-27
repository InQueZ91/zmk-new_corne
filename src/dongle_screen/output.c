/*
 * Output (centre of the top bar): where keystrokes go, as an icon and a name.
 *   USB        white icon = the PC has the keyboard, grey = powered but not ready
 *   Bluetooth  blue icon  = connected, amber = not connected
 * Switching shows a pop-up. ZMK keeps typing over USB while the selected Bluetooth device is
 * not connected; the pop-up says so.
 */
#include <stdio.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zmk/behavior.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/endpoints.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>
#include <zmk/events/usb_conn_state_changed.h>

#include <dongle_screen/dongle_screen.h>

/* Between the batteries, leaving at least 8 px on each side. */
#define ZONE_X 40
#define ZONE_W 80
#define GAP 4
#define POPUP_MS 2000
#define BOOT_QUIET_MS 5000 /* no pop-ups while the connections come up after a start */

static lv_obj_t *icon_label;
static lv_obj_t *name_label;

struct output_state {
    enum zmk_transport transport;
    int profile;
    bool usb_ready;
    bool ble_connected;
    bool ble_open;
};

static struct output_state output_get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    return (struct output_state){
        .transport = zmk_endpoints_selected().transport,
        .profile = zmk_ble_active_profile_index(),
        .usb_ready = zmk_usb_is_hid_ready(),
        .ble_connected = zmk_ble_active_profile_is_connected(),
        .ble_open = zmk_ble_active_profile_is_open(),
    };
}

static void popup_usb(void) {
    dongle_popup(DONGLE_POPUP_INFO, "USB", dongle_usb_name(), "Connected", COLOR_GOOD, POPUP_MS);
}

static void popup_bluetooth(const struct output_state *s) {
    char caption[24];
    snprintf(caption, sizeof(caption), "Bluetooth %d", s->profile + 1);
    if (s->ble_connected) {
        dongle_popup(DONGLE_POPUP_INFO, caption, dongle_bt_name(s->profile), "Connected", COLOR_GOOD,
                     POPUP_MS);
    } else {
        dongle_popup(DONGLE_POPUP_WARN, caption, dongle_bt_name(s->profile),
                     s->ble_open ? "Ready to pair" : "Not connected", COLOR_WARN, POPUP_MS);
    }
}

static void show_popup(const struct output_state *s, const struct output_state *old) {
    bool profile_changed = s->profile != old->profile;

    if ((s->transport == old->transport && !profile_changed) || k_uptime_get() < BOOT_QUIET_MS) {
        return;
    }
    if (s->transport == ZMK_TRANSPORT_USB && !profile_changed) {
        popup_usb();
    } else {
        popup_bluetooth(s);
    }
}

static void output_update_cb(struct output_state s) {
    static struct output_state old;
    static bool has_old;

    if (icon_label == NULL) {
        return;
    }
    bool usb = s.transport == ZMK_TRANSPORT_USB;
    const char *icon = usb ? LV_SYMBOL_USB : LV_SYMBOL_BLUETOOTH;
    uint32_t color = usb ? (s.usb_ready ? COLOR_TEXT : COLOR_DIM)
                         : (s.ble_connected ? COLOR_BLE : COLOR_WARN);
    char name[24];

    lv_coord_t icon_w = dongle_text_width(icon, &lv_font_montserrat_14);
    dongle_fit_text(name, sizeof(name), usb ? dongle_usb_name() : dongle_bt_name(s.profile),
                    &lv_font_montserrat_12, ZONE_W - icon_w - GAP);
    lv_coord_t name_w = dongle_text_width(name, &lv_font_montserrat_12);
    lv_coord_t x = ZONE_X + (ZONE_W - icon_w - GAP - name_w) / 2;

    dongle_label_set(icon_label, icon);
    lv_obj_set_style_text_color(icon_label, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_pos(icon_label, x, 2);
    dongle_label_set(name_label, name);
    lv_obj_set_pos(name_label, x + icon_w + GAP, 3);

    if (has_old) {
        show_popup(&s, &old);
    }
    old = s;
    has_old = true;
}

ZMK_DISPLAY_WIDGET_LISTENER(w_output, struct output_state, output_update_cb, output_get_state)
ZMK_SUBSCRIPTION(w_output, zmk_endpoint_changed);
ZMK_SUBSCRIPTION(w_output, zmk_ble_active_profile_changed);
ZMK_SUBSCRIPTION(w_output, zmk_usb_conn_state_changed);

/*
 * A &bt_device key always gets an answer. Choosing the slot that is already selected raises no
 * ZMK event, so "Not connected" would otherwise never be shown for it.
 */
#define ANSWER_DELAY_MS 150 /* lets the key's macro finish first */

static void answer_cb(struct k_work *work) {
    ARG_UNUSED(work);
    struct output_state s = output_get_state(NULL);
    popup_bluetooth(&s);
}
static K_WORK_DELAYABLE_DEFINE(answer_work, answer_cb);

static int bt_key_listener_cb(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev != NULL && ev->state && ev->position < DONGLE_POSITION_COUNT &&
        zmk_display_is_initialized()) {
        const struct zmk_behavior_binding *binding = dongle_binding_at(ev->position);
        if (binding != NULL &&
            strcmp(binding->behavior_dev, DEVICE_DT_NAME(DT_NODELABEL(bt_device))) == 0) {
            k_work_reschedule_for_queue(zmk_display_work_q(), &answer_work,
                                        K_MSEC(ANSWER_DELAY_MS));
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(dongle_bt_key, bt_key_listener_cb);
ZMK_SUBSCRIPTION(dongle_bt_key, zmk_position_state_changed);

void dongle_output_init(lv_obj_t *top_bar) {
    icon_label = dongle_label(top_bar, &lv_font_montserrat_14, COLOR_TEXT);
    name_label = dongle_label(top_bar, &lv_font_montserrat_12, COLOR_TEXT);
    w_output_init();
}
