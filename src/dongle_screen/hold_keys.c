/*
 * Progress pop-up for the keys that need a long hold (&hold_reset, &hold_boot, &hold_clear,
 * &hold_clear_all on the Setting layer). Display only: the keymap's hold-taps do the work, and
 * the durations are read from them so the bar always matches.
 */
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zmk/behavior.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>

#include <dongle_screen/dongle_screen.h>

#define STEP_MS 100
#define HINT_MS 1000 /* how long the hint stays after letting go too early */

struct hold_key {
    const char *behavior;
    uint32_t hold_ms;
    const char *caption;
    const char *done_title;
    const char *done_status;
};

#define HOLD_KEY(node, ...)                                                                        \
    {DEVICE_DT_NAME(DT_NODELABEL(node)), DT_PROP(DT_NODELABEL(node), tapping_term_ms), __VA_ARGS__}

static const struct hold_key hold_keys[] = {
    HOLD_KEY(hold_reset, "Reset this half", "Restarting", "Back in a moment"),
    HOLD_KEY(hold_boot, "Bootloader", "Ready to flash", "Reset to leave"),
    HOLD_KEY(hold_clear, "Clear this Bluetooth", "Cleared", "Pair again to use"),
    HOLD_KEY(hold_clear_all, "Clear all Bluetooth", "Cleared", "Pair again to use"),
};

#define NONE (-1)
static atomic_t held_key = ATOMIC_INIT(NONE); /* index into hold_keys */
static atomic_t held_since;
static uint32_t held_position; /* event thread only */

static void progress_cb(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(progress_work, progress_cb);

static void progress_cb(struct k_work *work) {
    ARG_UNUSED(work);
    int index = (int)atomic_get(&held_key);
    if (index == NONE) {
        return; /* let go: the pop-up hides after HINT_MS */
    }
    const struct hold_key *key = &hold_keys[index];
    uint32_t held_ms = k_uptime_get_32() - (uint32_t)atomic_get(&held_since);

    if (held_ms >= key->hold_ms) {
        atomic_cas(&held_key, index, NONE);
        dongle_popup(DONGLE_POPUP_BAD, key->caption, key->done_title, key->done_status, COLOR_MUTED,
                     3000);
        return;
    }
    dongle_popup_progress(key->caption, "Hold...", held_ms * 100 / key->hold_ms, HINT_MS);
    k_work_reschedule_for_queue(zmk_display_work_q(), &progress_work, K_MSEC(STEP_MS));
}

static int find_hold_key(uint32_t position) {
    const struct zmk_behavior_binding *binding = dongle_binding_at(position);

    if (binding != NULL) {
        for (int i = 0; i < ARRAY_SIZE(hold_keys); i++) {
            if (strcmp(binding->behavior_dev, hold_keys[i].behavior) == 0) {
                return i;
            }
        }
    }
    return NONE;
}

static int hold_listener_cb(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);
    if (ev == NULL || ev->position >= DONGLE_POSITION_COUNT || !zmk_display_is_initialized()) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (ev->state) {
        int index = find_hold_key(ev->position);
        if (index != NONE) {
            held_position = ev->position;
            atomic_set(&held_since, (atomic_val_t)k_uptime_get_32());
            atomic_set(&held_key, index);
            k_work_reschedule_for_queue(zmk_display_work_q(), &progress_work, K_NO_WAIT);
        }
    } else if (ev->position == held_position) {
        atomic_set(&held_key, NONE);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(dongle_hold_keys, hold_listener_cb);
ZMK_SUBSCRIPTION(dongle_hold_keys, zmk_position_state_changed);
