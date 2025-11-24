#include "hid_reports.h"
#include "lighting.h"
#include "config.h"
#include <stdio.h>
#include <string.h>

// Pending LED update buffer pushed by HID handler. Updated from USB context
// (non-blocking) and consumed from the main loop.
static volatile int led_update_pending = 0;
static uint8_t led_update_buf[LED_COUNT * 3];

void hid_raw_receive(uint8_t instance, uint8_t report_id, uint8_t const* buffer, uint16_t bufsize)
{
    (void) instance;
    // Debug: print what we received (show more bytes to aid diagnosis)
    printf("RAW HID RX: rid=%d size=%d data=", report_id, bufsize);
    for (int i = 0; i < (bufsize < 32 ? bufsize : 32); i++) {
        printf("%02X ", buffer[i]);
    }
    printf("\n");

    if (bufsize == 0 || buffer == NULL) {
        printf("Empty buffer\n");
        return;
    }

    // Some host stacks/include libraries send the report with the report-id as
    // the first byte in the buffer (e.g. [RID][payload...]) while TinyUSB may
    // pass the report_id separately and strip the RID from buffer. Be tolerant
    // of both formats:
    // - If report_id == REPORT_ID_RAW -> buffer[0] == CMD
    // - Else if buffer[0] == REPORT_ID_RAW -> payload starts at buffer+1

    const uint8_t *payload = buffer;
    uint16_t payload_size = bufsize;

    if (report_id == REPORT_ID_RAW) {
        // TinyUSB already identified the report id; payload points at CMD
    } else if (buffer[0] == REPORT_ID_RAW && bufsize >= 2) {
        // Host included the report id in the data; skip it
        report_id = REPORT_ID_RAW;
        payload = buffer + 1;
        payload_size = (uint16_t)(bufsize - 1);
        printf("Detected report-id included in buffer, adjusted payload_size=%d\n", payload_size);
    } else {
        printf("Wrong report ID (got %d) and buffer[0]=%02X\n", report_id, buffer[0]);
        return;
    }

    uint8_t cmd = payload[0];
    printf("CMD=%02X payload_size=%d\n", cmd, payload_size);
    
    if (cmd == CMD_SET_LEDS) {
        // Expecting CMD (1) + 24 bytes (8 leds * 3) at minimum
        if (payload_size < 1 + (LED_COUNT * 3)) {
            printf("Buffer too small (need %d, have %d)\n", 1 + (LED_COUNT * 3), payload_size);
            return;
        }
        // payload layout: [CMD][R0][G0][B0][R1][G1][B1]...
        // Copy LED data into the pending buffer (non-blocking) and mark
        // it for consumption in the main loop. This avoids calling PIO
        // functions from USB callback context.
        printf("Queueing LED update...\n");
        memcpy((void*)led_update_buf, payload + 1, LED_COUNT * 3);
        // set flag (use simple integer for atomicity)
        led_update_pending = 1;
        printf("Queued\n");
    } else if (cmd == 0x02) {
        // simple command: set all LEDs to a single color: [CMD=0x02][R][G][B]
        if (payload_size < 4) return;
        uint8_t r = payload[1];
        uint8_t g = payload[2];
        uint8_t b = payload[3];
        for (int i = 0; i < LED_COUNT; ++i) {
            led_update_buf[i*3 + 0] = r;
            led_update_buf[i*3 + 1] = g;
            led_update_buf[i*3 + 2] = b;
        }
        led_update_pending = 1;
    } else {
        printf("Unknown command: %02X\n", cmd);
    }
}

bool hid_consume_led_update(uint8_t *outbuf, uint16_t maxlen)
{
    if (!outbuf || maxlen < (uint16_t)(LED_COUNT * 3)) return false;
    // Check and consume pending update
    if (led_update_pending) {
        // Copy the buffer atomically-ish
        memcpy(outbuf, (const void*)led_update_buf, LED_COUNT * 3);
        // Clear pending flag
        led_update_pending = 0;
        return true;
    }
    return false;
}
