/*
 * Time and weather from the PC (pc-sync/dongle_sync.ps1). It arrives over a second USB HID
 * interface that is separate from the keyboard, or over Bluetooth (pc_data_ble.c).
 * The PC sends one 16-byte message every few seconds:
 *
 *   0      magic 0x43
 *   1      version 1
 *   2-5    local time, seconds since 1970-01-01, little endian
 *   6      1 = bytes 7-11 hold weather
 *   7      enum dongle_weather
 *   8-10   temperature now, today's low, today's high (signed)
 *   11     minutes since the PC got this weather
 *   12-15  unused, 0
 *
 * There is no interrupt OUT endpoint on purpose. CONFIG_ENABLE_HID_INT_OUT_EP would add one to
 * the keyboard too, and the PC would then send Caps Lock and Num Lock where ZMK does not look.
 */
#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/usb/usb_device.h>
#include <zephyr/usb/class/usb_hid.h>

#include <dongle_screen/dongle_screen.h>

BUILD_ASSERT(CONFIG_USB_HID_DEVICE_COUNT >= 2, "HID_0 is the keyboard; this needs HID_1");
BUILD_ASSERT(CONFIG_ZMK_USB_INIT_PRIORITY > 90, "HID_1 must be registered before USB starts");

#define REPORT_SIZE 16
#define MAGIC 0x43
#define VERSION 1
#define REPORT_TYPE_OUTPUT 2

/* The PC finds this interface by its usage page (0xFF43) and usage (1). */
static const uint8_t report_desc[] = {
    0x06, 0x43, 0xFF,  /* Usage Page (vendor 0xFF43) */
    0x09, 0x01,        /* Usage (1) */
    0xA1, 0x01,        /* Collection (Application) */
    0x15, 0x00,        /*   Logical Minimum (0) */
    0x26, 0xFF, 0x00,  /*   Logical Maximum (255) */
    0x75, 0x08,        /*   Report Size (8) */
    0x95, REPORT_SIZE, /*   Report Count */
    0x09, 0x02,        /*   Usage (2) */
    0x81, 0x02,        /*   Input: never sent, but hosts expect one */
    0x09, 0x03,        /*   Usage (3) */
    0x91, 0x02,        /*   Output */
    0xC0,              /* End Collection */
};

static struct k_spinlock lock;
static struct dongle_pc_data latest;

struct dongle_pc_data dongle_pc_data_get(void) {
    k_spinlock_key_t key = k_spin_lock(&lock);
    struct dongle_pc_data copy = latest;
    k_spin_unlock(&lock, key);
    return copy;
}

int dongle_pc_data_receive(const uint8_t *report, size_t len) {
    if (len != REPORT_SIZE || report[0] != MAGIC || report[1] != VERSION) {
        return -EINVAL;
    }

    int64_t now = k_uptime_get();
    k_spinlock_key_t key = k_spin_lock(&lock);
    latest.has_time = true;
    latest.local_time = sys_get_le32(&report[2]);
    latest.time_uptime = now;
    if (report[6] == 1 && report[7] < DONGLE_WEATHER_COUNT) {
        latest.has_weather = true;
        latest.weather = report[7];
        latest.temp = (int8_t)report[8];
        latest.low = (int8_t)report[9];
        latest.high = (int8_t)report[10];
        latest.weather_uptime = now - (int64_t)report[11] * 60000;
    }
    k_spin_unlock(&lock, key);

    dongle_clock_refresh();
    return 0;
}

static int set_report_cb(const struct device *dev, struct usb_setup_packet *setup, int32_t *len,
                         uint8_t **data) {
    ARG_UNUSED(dev);
    if ((setup->wValue >> 8) != REPORT_TYPE_OUTPUT) {
        return -ENOTSUP;
    }
    return dongle_pc_data_receive(*data, *len);
}

static const struct hid_ops ops = {.set_report = set_report_cb};

static int pc_data_init(void) {
    const struct device *hid = device_get_binding(CONFIG_USB_HID_DEVICE_NAME "_1");
    if (hid == NULL) {
        return -ENODEV;
    }
    usb_hid_register_device(hid, report_desc, sizeof(report_desc), &ops);
    return usb_hid_init(hid);
}

SYS_INIT(pc_data_init, APPLICATION, 90);
