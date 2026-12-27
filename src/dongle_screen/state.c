/* Page and rotation, saved to flash a few seconds after the last change. */
#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>

#include <dongle_screen/dongle_screen.h>

#define SAVE_DELAY_MS 5000

static struct dongle_state state;

static void save_cb(struct k_work *work) {
    ARG_UNUSED(work);
    struct dongle_state copy = state;
    settings_save_one("dongle_screen/state", &copy, sizeof(copy));
}
static K_WORK_DELAYABLE_DEFINE(save_work, save_cb);

/* Called by settings_load(), which ZMK runs before it starts the display. */
static int state_load(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {
    const char *next;
    struct dongle_state loaded;

    if (!settings_name_steq(name, "state", &next) || next != NULL) {
        return -ENOENT;
    }
    if (len != sizeof(loaded)) {
        return -EINVAL;
    }
    int rc = read_cb(cb_arg, &loaded, sizeof(loaded));
    if (rc < 0) {
        return rc;
    }
    state = loaded;
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(dongle_screen, "dongle_screen", NULL, state_load, NULL, NULL);

struct dongle_state dongle_state_get(void) { return state; }

void dongle_state_set_page(uint8_t page) {
    state.page = page;
    k_work_reschedule(&save_work, K_MSEC(SAVE_DELAY_MS));
}

void dongle_state_set_rotated(bool rotated) {
    state.rotated = rotated;
    k_work_reschedule(&save_work, K_MSEC(SAVE_DELAY_MS));
}
