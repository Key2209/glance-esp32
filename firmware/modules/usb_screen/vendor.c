#include "vendor.h"
#include "usb_screen.h"
#include "esp_private/usb_phy.h"
#include "esp_mac.h"
#include "tusb.h"
#include <stdio.h>
#include <string.h>

static usb_phy_handle_t phy;
static char serial[13], capabilities[64];
static const tusb_desc_device_t device = {
    .bLength = sizeof(tusb_desc_device_t), .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200, .bMaxPacketSize0 = 64, .idVendor = 0x303A, .idProduct = 0x2987,
    .bcdDevice = 0x0100, .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

#define SCREEN_CONFIG(packet_size) \
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_VENDOR_DESC_LEN, 0, 100), \
    TUD_VENDOR_DESCRIPTOR(0, 4, 0x01, 0x81, packet_size)

static const uint8_t high_speed[] = { SCREEN_CONFIG(512) };
static const uint8_t full_speed[] = { SCREEN_CONFIG(64) };

const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&device; }

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    if (index != 0) return NULL;
    return tud_speed_get() == TUSB_SPEED_HIGH ? high_speed : full_speed;
}

const uint8_t *tud_descriptor_device_qualifier_cb(void)
{
    static const uint8_t qualifier[] = {10, TUSB_DESC_DEVICE_QUALIFIER, 0, 2, 0, 0, 0, 64, 1, 0};
    return qualifier;
}

const uint8_t *tud_descriptor_other_speed_configuration_cb(uint8_t index)
{
    static uint8_t other[sizeof(high_speed)];
    if (index != 0) return NULL;
    memcpy(other, tud_speed_get() == TUSB_SPEED_HIGH ? full_speed : high_speed, sizeof(other));
    other[1] = TUSB_DESC_OTHER_SPEED_CONFIG;
    return other;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t language)
{
    (void)language;
    static const char *const names[] = {NULL, "Glance", "ESP_Extern_Screen", serial, capabilities};
    static uint16_t descriptor[64];
    if (index >= sizeof(names) / sizeof(names[0])) return NULL;
    size_t length = index ? strlen(names[index]) : 1;
    descriptor[0] = (TUSB_DESC_STRING << 8) | (2 + 2 * length);
    if (!index) descriptor[1] = 0x0409;
    else for (size_t pos = 0; pos < length; ++pos) descriptor[pos + 1] = names[index][pos];
    return descriptor;
}

bool vendor_start(void)
{
    if (phy) return tud_connect();
    uint8_t address[6];
    if (esp_read_mac(address, ESP_MAC_BASE) != ESP_OK) return false;
    for (unsigned index = 0; index < sizeof(address); ++index)
        snprintf(serial + index * 2, 3, "%02X", (unsigned)address[index]);
    snprintf(capabilities, sizeof(capabilities), "esp32p4udisp0_R%dx%d_Ejpg6_Fps30_Bl%d",
             SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_MAX_JPEG);
    usb_phy_config_t config = {
        .controller = USB_PHY_CTRL_OTG, .target = USB_PHY_TARGET_UTMI,
        .otg_mode = USB_OTG_MODE_DEVICE, .otg_speed = USB_PHY_SPEED_HIGH,
    };
    if (usb_new_phy(&config, &phy) != ESP_OK) return false;
    if (tusb_init()) return true;
    usb_del_phy(phy);
    phy = NULL;
    return false;
}

void vendor_stop(void)
{
    if (phy) tud_disconnect();
}

bool vendor_mounted(void) { return tud_vendor_mounted(); }

unsigned vendor_read(uint8_t *data, unsigned size)
{
    tud_task_ext(5, false);
    return tud_vendor_available() ? tud_vendor_read(data, size) : 0;
}
