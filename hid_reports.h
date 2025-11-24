#ifndef HID_REPORTS_H
#define HID_REPORTS_H

#include <stdint.h>
#include <stdbool.h>

#define REPORT_ID_RAW 0x02
#define RAW_REPORT_SIZE 64

// Commands
#define CMD_SET_LEDS 0x01

void hid_raw_receive(uint8_t instance, uint8_t report_id, uint8_t const* buffer, uint16_t bufsize);

// Called from main loop to check/consume a pending LED update pushed by HID
// Returns true and copies LED_COUNT*3 bytes to outbuf when an update is pending.
// outbuf must be at least LED_COUNT*3 bytes.
bool hid_consume_led_update(uint8_t *outbuf, uint16_t maxlen);

#endif // HID_REPORTS_H
