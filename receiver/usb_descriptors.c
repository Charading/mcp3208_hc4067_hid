/**
 * receiver/usb_descriptors.c - USB descriptors for receiver (keyboard HID only)
 */
#include "tusb.h"
#include <string.h>

// Vendor/Product IDs
#define USB_VID 0xDEAD
#define USB_PID 0x4005  // Different PID from main keyboard

// String descriptors
const char* string_desc_arr[] = {
    (const char[]){0},          // 0: supported language
    "Manufacturer",             // 1: Manufacturer
    "Wireless HID Receiver",    // 2: Product
    "0002",                     // 3: Serial
};

// Device descriptor
tusb_desc_device_t const desc_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = 0x00,
    .bDeviceSubClass = 0x00,
    .bDeviceProtocol = 0x00,
    .bMaxPacketSize0 = 64,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1
};

// HID report descriptor (standard boot keyboard)
const uint8_t hid_report_desc_kbd[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x06,       // Usage (Keyboard)
    0xA1, 0x01,       // Collection (Application)
    
    // Modifier keys
    0x05, 0x07,       //   Usage Page (Key Codes)
    0x19, 0xE0,       //   Usage Minimum (224 - Left Control)
    0x29, 0xE7,       //   Usage Maximum (231 - Right GUI)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x01,       //   Logical Maximum (1)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x08,       //   Report Count (8)
    0x81, 0x02,       //   Input (Data, Variable, Absolute)
    
    // Reserved byte
    0x95, 0x01,       //   Report Count (1)
    0x75, 0x08,       //   Report Size (8)
    0x81, 0x01,       //   Input (Constant)
    
    // LED output (for host LED status)
    0x95, 0x05,       //   Report Count (5)
    0x75, 0x01,       //   Report Size (1)
    0x05, 0x08,       //   Usage Page (LEDs)
    0x19, 0x01,       //   Usage Minimum (1)
    0x29, 0x05,       //   Usage Maximum (5)
    0x91, 0x02,       //   Output (Data, Variable, Absolute)
    
    // LED padding
    0x95, 0x01,       //   Report Count (1)
    0x75, 0x03,       //   Report Size (3)
    0x91, 0x01,       //   Output (Constant)
    
    // Key codes
    0x95, 0x06,       //   Report Count (6)
    0x75, 0x08,       //   Report Size (8)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x65,       //   Logical Maximum (101)
    0x05, 0x07,       //   Usage Page (Key Codes)
    0x19, 0x00,       //   Usage Minimum (0)
    0x29, 0x65,       //   Usage Maximum (101)
    0x81, 0x00,       //   Input (Data, Array)
    
    0xC0              // End Collection
};

// Configuration descriptor
#define CONFIG_TOTAL_LEN (9 + 9 + 9 + 7)

uint8_t const desc_configuration[] = {
    // Configuration Descriptor
    0x09,                       // bLength
    0x02,                       // bDescriptorType (Configuration)
    CONFIG_TOTAL_LEN & 0xFF,    // wTotalLength LSB
    (CONFIG_TOTAL_LEN >> 8),    // wTotalLength MSB
    0x01,                       // bNumInterfaces
    0x01,                       // bConfigurationValue
    0x00,                       // iConfiguration
    0x80,                       // bmAttributes (bus powered)
    0x64,                       // bMaxPower (200mA)
    
    // Interface Descriptor (Keyboard)
    0x09,                       // bLength
    0x04,                       // bDescriptorType (Interface)
    0x00,                       // bInterfaceNumber
    0x00,                       // bAlternateSetting
    0x01,                       // bNumEndpoints
    0x03,                       // bInterfaceClass (HID)
    0x01,                       // bInterfaceSubClass (Boot)
    0x01,                       // bInterfaceProtocol (Keyboard)
    0x00,                       // iInterface
    
    // HID Descriptor
    0x09,                       // bLength
    0x21,                       // bDescriptorType (HID)
    0x11, 0x01,                 // bcdHID 1.11
    0x00,                       // bCountryCode
    0x01,                       // bNumDescriptors
    0x22,                       // bDescriptorType (Report)
    sizeof(hid_report_desc_kbd) & 0xFF,
    (sizeof(hid_report_desc_kbd) >> 8),
    
    // Endpoint Descriptor (IN)
    0x07,                       // bLength
    0x05,                       // bDescriptorType (Endpoint)
    0x81,                       // bEndpointAddress (IN 1)
    0x03,                       // bmAttributes (Interrupt)
    0x08, 0x00,                 // wMaxPacketSize (8 bytes)
    0x0A                        // bInterval (10ms)
};

// TinyUSB callbacks
uint8_t const* tud_descriptor_device_cb(void) {
    return (uint8_t const*)&desc_device;
}

uint8_t const* tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

uint8_t const* tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return hid_report_desc_kbd;
}

// String descriptor helper
static uint16_t _desc_str[32];

uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    
    if (index == 0) {
        _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
        _desc_str[1] = 0x0409; // English
        return _desc_str;
    }
    
    if (index >= sizeof(string_desc_arr) / sizeof(string_desc_arr[0])) {
        return NULL;
    }
    
    const char* str = string_desc_arr[index];
    size_t len = strlen(str);
    if (len > 31) len = 31;
    
    for (size_t i = 0; i < len; i++) {
        _desc_str[1 + i] = (uint16_t)str[i];
    }
    
    uint16_t bLength = (uint16_t)(len * 2 + 2);
    _desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | bLength);
    return _desc_str;
}
