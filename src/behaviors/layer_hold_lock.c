/*
 * &layer_lock <layer>: the layer is on while the key is held.
 *   held alone for hold-ms                                        -> it locks: stays on
 *   released earlier, or another key was pressed before hold-ms   -> off when released
 * Leaving a locked layer is the locked layer's job (e.g. &tog on the same key).
 * Only the central runs keymap behaviors, so this is not built for the halves.
 */
#define DT_DRV_COMPAT zmk_behavior_layer_hold_lock

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>

#include <corne/layer_hold_lock.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct layer_hold_lock_config {
    int32_t hold_ms;
};

/* One press at a time is enough: there is one such key on the keyboard. */
static struct {
    bool active;
    bool other_key;
    bool locked;
    uint32_t position;
} press;

bool layer_hold_lock_is_momentary(void) { return press.active && !press.locked; }

__weak void layer_hold_lock_changed(void) {}

static void lock_cb(struct k_work *work) {
    ARG_UNUSED(work);
    if (press.active && !press.other_key) {
        press.locked = true;
        layer_hold_lock_changed();
    }
}
static K_WORK_DELAYABLE_DEFINE(lock_work, lock_cb);

static int on_pressed(struct zmk_behavior_binding *binding,
                      struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct layer_hold_lock_config *cfg = dev->config;

    press.active = true;
    press.other_key = false;
    press.locked = false;
    press.position = event.position;
    zmk_keymap_layer_activate(binding->param1);
    k_work_reschedule(&lock_work, K_MSEC(cfg->hold_ms));
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_released(struct zmk_behavior_binding *binding,
                       struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    k_work_cancel_delayable(&lock_work);
    press.active = false;
    if (!press.locked) {
        zmk_keymap_layer_deactivate(binding->param1);
    }
    return ZMK_BEHAVIOR_OPAQUE;
}

/* Notices other keys pressed during the hold. Never consumes the event. */
static int other_key_listener_cb(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev != NULL && ev->state && press.active && ev->position != press.position) {
        press.other_key = true;
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(layer_hold_lock, other_key_listener_cb);
ZMK_SUBSCRIPTION(layer_hold_lock, zmk_position_state_changed);

static const struct behavior_driver_api layer_hold_lock_api = {
    .binding_pressed = on_pressed,
    .binding_released = on_released,
};

#define LAYER_HOLD_LOCK_INST(n)                                                                    \
    static const struct layer_hold_lock_config config_##n = {                                      \
        .hold_ms = DT_INST_PROP(n, hold_ms),                                                       \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &config_##n, POST_KERNEL,                         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &layer_hold_lock_api);

DT_INST_FOREACH_STATUS_OKAY(LAYER_HOLD_LOCK_INST)

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
