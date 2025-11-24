/* USB descriptors for TinyUSB HID keyboard + raw HID (vendor) */
#include "tusb.h"
#include <string.h>

// Vendor/Product IDs
#define USB_VID 0xDEAD
#define USB_PID 0x4004

// String descriptors
const char* string_desc_arr[] = {
	(const char[]){0}, // 0: supported language (handled specially)
	"Manufacturer",   // 1: Manufacturer
	"mcp3208_hc4067_hid", // 2: Product
	"0001",            // 3: Serial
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
	0x05,0x01, // Usage Page (Generic Desktop)
	0x09,0x06, // Usage (Keyboard)
	0xA1,0x01, // Collection (Application)
	0x05,0x07, //   Usage Page (Key Codes)
	0x19,0xE0, //   Usage Minimum (224)
	0x29,0xE7, //   Usage Maximum (231)
	0x15,0x00, //   Logical Minimum (0)
	0x25,0x01, //   Logical Maximum (1)
	0x75,0x01, //   Report Size (1)
	0x95,0x08, //   Report Count (8)
	0x81,0x02, //   Input (Data,Var,Abs)
	0x95,0x01,
	0x75,0x08,
	0x81,0x01,
	0x95,0x05,
	0x75,0x01,
	0x05,0x08,
	0x19,0x01,
	0x29,0x05,
	0x91,0x02,
	0x95,0x01,
	0x75,0x03,
	0x91,0x01,
	0x95,0x06,
	0x75,0x08,
	0x15,0x00,
	0x25,0x65,
	0x05,0x07,
	0x19,0x00,
	0x29,0x65,
	0x81,0x00,
	0xC0
};

// Raw HID report descriptor (vendor-defined, 64-byte IN/OUT, report ID = 2)
const uint8_t hid_report_desc_raw[] = {
	0x06, 0x00, 0xFF, // Usage Page (Vendor Defined 0xFF00)
	0x09, 0x01,       // Usage (0x01)
	0xA1, 0x01,       // Collection (Application)
	0x85, 0x02,       //   Report ID (2)
	0x75, 0x08,       //   Report Size (8)
	0x95, 0x40,       //   Report Count (64)
	0x15, 0x00,       //   Logical Minimum (0)
	0x25, 0xFF,       //   Logical Maximum (255)
	0x09, 0x01,       //   Usage (0x01)
	0x81, 0x02,       //   Input (Data,Var,Abs)
	0x95, 0x40,       //   Report Count (64)
	0x09, 0x01,       //   Usage (0x01)
	0x91, 0x02,       //   Output (Data,Var,Abs)
	0xC0
};

// Interface numbers
enum {
	ITF_NUM_HID_KBD = 0,
	ITF_NUM_HID_RAW,
	ITF_NUM_CDC_CTRL,
	ITF_NUM_CDC_DATA,
	ITF_NUM_TOTAL
};

// Configuration descriptor total length calculation
// existing descriptors (HID keyboard + HID raw) = 66
// CDC descriptors add ~53 bytes -> total 119
#define DESC_TOTAL_LEN 119

uint8_t const desc_configuration[] = {
	// Configuration Descriptor
	0x09, // bLength
	0x02, // bDescriptorType (Configuration)
	DESC_TOTAL_LEN & 0xFF, (DESC_TOTAL_LEN >> 8) & 0xFF, // wTotalLength
	ITF_NUM_TOTAL, // bNumInterfaces
	0x01, // bConfigurationValue
	0x00, // iConfiguration
	0x80, // bmAttributes (bus powered)
	0x64, // bMaxPower (100 * 2mA = 200mA)

	// Interface Descriptor (Keyboard)
	0x09, // bLength
	0x04, // bDescriptorType (Interface)
	ITF_NUM_HID_KBD, // bInterfaceNumber
	0x00, // bAlternateSetting
	0x01, // bNumEndpoints
	0x03, // bInterfaceClass (HID)
	0x01, // bInterfaceSubClass (Boot)
	0x01, // bInterfaceProtocol (Keyboard)
	0x00, // iInterface

	// HID Descriptor (Keyboard)
	0x09, // bLength
	0x21, // bDescriptorType (HID)
	0x11, 0x01, // bcdHID 1.11
	0x00, // bCountryCode
	0x01, // bNumDescriptors
	0x22, // bDescriptorType (Report)
	sizeof(hid_report_desc_kbd) & 0xFF, (sizeof(hid_report_desc_kbd) >> 8) & 0xFF, // wDescriptorLength

	// Endpoint Descriptor (Keyboard IN)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x81, // bEndpointAddress (IN endpoint 1)
	0x03, // bmAttributes (Interrupt)
	0x40, 0x00, // wMaxPacketSize (64 bytes)
	0x0A,  // bInterval (10 ms)

	// Interface Descriptor (Raw HID)
	0x09, // bLength
	0x04, // bDescriptorType (Interface)
	ITF_NUM_HID_RAW, // bInterfaceNumber
	0x00, // bAlternateSetting
	0x02, // bNumEndpoints (IN + OUT)
	0x03, // bInterfaceClass (HID)
	0x00, // bInterfaceSubClass (None)
	0x00, // bInterfaceProtocol
	0x00, // iInterface

	// HID Descriptor (Raw)
	0x09, // bLength
	0x21, // bDescriptorType (HID)
	0x11, 0x01, // bcdHID 1.11
	0x00, // bCountryCode
	0x01, // bNumDescriptors
	0x22, // bDescriptorType (Report)
	sizeof(hid_report_desc_raw) & 0xFF, (sizeof(hid_report_desc_raw) >> 8) & 0xFF, // wDescriptorLength

	// Endpoint Descriptor (Raw IN)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x82, // bEndpointAddress (IN endpoint 2)
	0x03, // bmAttributes (Interrupt)
	0x40, 0x00, // wMaxPacketSize (64 bytes)
	0x01, // bInterval (1 ms)

	// Endpoint Descriptor (Raw OUT)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x02, // bEndpointAddress (OUT endpoint 2)
	0x03, // bmAttributes (Interrupt)
	0x40, 0x00, // wMaxPacketSize (64 bytes)
	0x01,  // bInterval (1 ms)

	// ---- CDC (Communication + Data) descriptors ----
	// Interface Descriptor (CDC Control)
	0x09, // bLength
	0x04, // bDescriptorType (Interface)
	ITF_NUM_CDC_CTRL, // bInterfaceNumber
	0x00, // bAlternateSetting
	0x01, // bNumEndpoints (notification)
	0x02, // bInterfaceClass (CDC)
	0x02, // bInterfaceSubClass (ACM)
	0x01, // bInterfaceProtocol
	0x00, // iInterface

	// CDC Header Functional Descriptor
	0x05, // bFunctionLength
	0x24, // bDescriptorType: CS_INTERFACE
	0x00, // bDescriptorSubtype: Header Functional Descriptor
	0x10, 0x01, // bcdCDC 1.10

	// CDC ACM Functional Descriptor
	0x04, // bFunctionLength
	0x24, // bDescriptorType: CS_INTERFACE
	0x02, // bDescriptorSubtype: Abstract Control Management
	0x02, // bmCapabilities

	// CDC Union Functional Descriptor
	0x05, // bFunctionLength
	0x24, // bDescriptorType: CS_INTERFACE
	0x06, // bDescriptorSubtype: Union Functional Descriptor
	ITF_NUM_CDC_CTRL, // bMasterInterface
	ITF_NUM_CDC_DATA, // bSlaveInterface0

	// Endpoint Descriptor (CDC Notification IN)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x83, // bEndpointAddress (IN endpoint 3)
	0x03, // bmAttributes (Interrupt)
	0x08, 0x00, // wMaxPacketSize (8 bytes)
	0x10, // bInterval (16 ms)

	// Interface Descriptor (CDC Data)
	0x09, // bLength
	0x04, // bDescriptorType (Interface)
	ITF_NUM_CDC_DATA, // bInterfaceNumber
	0x00, // bAlternateSetting
	0x02, // bNumEndpoints
	0x0A, // bInterfaceClass (CDC Data)
	0x00, // bInterfaceSubClass
	0x00, // bInterfaceProtocol
	0x00, // iInterface

	// Endpoint Descriptor (CDC Data OUT)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x04, // bEndpointAddress (OUT endpoint 4)
	0x02, // bmAttributes (Bulk)
	0x40, 0x00, // wMaxPacketSize (64 bytes)
	0x00, // bInterval (ignored for bulk)

	// Endpoint Descriptor (CDC Data IN)
	0x07, // bLength
	0x05, // bDescriptorType (Endpoint)
	0x85, // bEndpointAddress (IN endpoint 5)
	0x02, // bmAttributes (Bulk)
	0x40, 0x00, // wMaxPacketSize (64 bytes)
	0x00  // bInterval
};

// TinyUSB callbacks
uint8_t const * tud_descriptor_device_cb(void)
{
	return (uint8_t const*)&desc_device;
}

uint8_t const* tud_descriptor_configuration_cb(uint8_t index)
{
	(void) index;
	return desc_configuration;
}

uint8_t const * tud_hid_descriptor_report_cb(uint8_t instance)
{
	if (instance == 0) return hid_report_desc_kbd;
	return hid_report_desc_raw;
}

// String descriptor helper
static uint16_t _desc_str[32];

uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
	(void) langid;

	if ( index == 0 ) {
		_desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | 4);
		_desc_str[1] = 0x0409;
		return _desc_str;
	}

	if ( index >= sizeof(string_desc_arr)/sizeof(string_desc_arr[0]) ) return NULL;

	const char* str = string_desc_arr[index];

	size_t len = strlen(str);
	if (len > 31) len = 31;

	for (size_t i = 0; i < len; i++) {
		_desc_str[1 + i] = (uint16_t) str[i];
	}
	uint16_t bLength = (uint16_t)(len * 2 + 2);
	_desc_str[0] = (uint16_t)((TUSB_DESC_STRING << 8) | bLength);
	return _desc_str;
}
