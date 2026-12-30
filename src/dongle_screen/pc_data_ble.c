/*
 * The message of pc_data.c over Bluetooth, for when the dongle is not plugged into the PC that
 * sends it. A service of its own with one characteristic to write to. Only a paired device can:
 * writing needs an encrypted connection.
 */
#include <zephyr/bluetooth/att.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/kernel.h>

#include <dongle_screen/dongle_screen.h>

/* Also in pc-sync/dongle_sync.ps1. */
#define SERVICE_UUID                                                                               \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x8f3d4301, 0x6c1e, 0x4b7a, 0x9d52, 0x2a7c0e5b9143))
#define MESSAGE_UUID                                                                               \
    BT_UUID_DECLARE_128(BT_UUID_128_ENCODE(0x8f3d4302, 0x6c1e, 0x4b7a, 0x9d52, 0x2a7c0e5b9143))

static ssize_t write_message(struct bt_conn *conn, const struct bt_gatt_attr *attr, const void *buf,
                             uint16_t len, uint16_t offset, uint8_t flags) {
    ARG_UNUSED(conn);
    ARG_UNUSED(attr);
    ARG_UNUSED(flags);

    if (offset != 0) {
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
    }
    if (dongle_pc_data_receive(buf, len) != 0) {
        return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
    }
    return len;
}

BT_GATT_SERVICE_DEFINE(pc_data_service, BT_GATT_PRIMARY_SERVICE(SERVICE_UUID),
                       BT_GATT_CHARACTERISTIC(MESSAGE_UUID, BT_GATT_CHRC_WRITE,
                                              BT_GATT_PERM_WRITE_ENCRYPT, NULL, write_message,
                                              NULL));
