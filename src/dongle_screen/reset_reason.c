/*
 * Pop-up after a restart that was not a normal power-on, with the cause. Read once from the
 * nRF52 RESETREAS register (Zephyr hwinfo), then cleared so the next start reports only its own.
 *
 *   "Crash or update"  Zephyr rebooted itself: a crash (fatal error) or a firmware update /
 *                      bootloader exit
 *   "CPU lockup"       the CPU hit a hard fault it could not handle
 *   "Watchdog"         watchdog timeout
 *   no pop-up          plugged in, a power dip (the nRF52 has no separate brownout flag), or the
 *                      reset button
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/hwinfo.h>

#include <dongle_screen/dongle_screen.h>

#define SHOW_MS 15000

void dongle_reset_reason_show(void) {
    uint32_t cause = 0;
    if (hwinfo_get_reset_cause(&cause) != 0) {
        return;
    }
    hwinfo_clear_reset_cause();

    if (cause & RESET_CPU_LOCKUP) {
        dongle_popup(DONGLE_POPUP_BAD, "Dongle", "Restarted", "CPU lockup", COLOR_BAD, SHOW_MS);
    } else if (cause & RESET_WATCHDOG) {
        dongle_popup(DONGLE_POPUP_BAD, "Dongle", "Restarted", "Watchdog", COLOR_BAD, SHOW_MS);
    } else if (cause & RESET_SOFTWARE) {
        dongle_popup(DONGLE_POPUP_WARN, "Dongle", "Restarted", "Crash or update", COLOR_WARN,
                     SHOW_MS);
    }
}
