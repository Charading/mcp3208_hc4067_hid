// mcp3208_demo.c
#include <stdio.h>
#include "pico/stdlib.h"
#include "pico/time.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include <stdbool.h>
#include <string.h>
// TinyUSB
#include "tusb.h"
#include "class/hid/hid.h"

// Hallscan config + keymap (maps mux channel -> sensor id)
#include "hallscan_config.h"
#include "hallscan_keymap.h"
// USB descriptor report IDs
#include "usb_descriptors.h"

// Define per-sensor baseline and threshold arrays (hallscan_config.h declares them extern)
uint16_t sensor_baseline[SENSOR_COUNT];
uint16_t sensor_thresholds[SENSOR_COUNT];

// -----------------------------------------------------------------------------
// TinyUSB HID callback stubs
// The TinyUSB HID device stack may call these application callbacks if the
// host issues a SET_REPORT/GET_REPORT. Provide no-op implementations so the
// linker can resolve them. Implement custom behavior later if needed.

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
    // No custom report to provide — return 0 bytes
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
    // No-op: ignore host-sent reports for now
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)bufsize;
}
// Note: HID descriptor callbacks are provided in `usb_descriptors.c`.
// -----------------------------------------------------------------------------

#define SPI_PORT spi0
#define PIN_SCK  18   // GP18
#define PIN_MOSI 19   // GP19
#define PIN_MISO 16   // GP16
#define PIN_CS   17   // GP17

// HC4067 mux select pins (assumed mapping: GP10 = S0, GP11 = S1, GP12 = S2, GP13 = S3)
#define PIN_MUX_S0 10
#define PIN_MUX_S1 11
#define PIN_MUX_S2 12
#define PIN_MUX_S3 13

// Set this to your actual Vref wiring (e.g., 3.300 or 2.500)
#define VREF_VOLTS 3.300f

// ------------------ Configuration (easy to change / make a submodule) ------------------
// Number of HC4067 mux chips you have (one per MCP3208 ADC channel)
#define MUX_COUNT 2

// Map each mux index [0..MUX_COUNT-1] to the MCP3208 ADC channel that reads it.
// Change these values to match your wiring. Example: mux 0 -> ADC0, mux1 -> ADC3, ...
static const uint8_t mux_to_adc[MUX_COUNT] = { 0, 1 };

// Unconnected channels are grounded (read 0). Only print non-zero readings.
// Settle time after changing mux select (microseconds). Lower to speed up scans but
// don't set to 0 if your wiring needs time to settle.
// Reduced to 80us for faster scans per user request.
#define MUX_SETTLE_US 80u
// Delay between full scans in milliseconds (set to 0 for no extra idle delay)
#define SCAN_DELAY_MS 0u

// HID thresholds: treat values >= this as a press
#define HID_PRESS_THRESHOLD 1350u
// Auto-calibration: if no press activity for this many ms, allow a recalibration
#define AUTO_CALIBRATE_IDLE_MS 5000u
// Minimum interval between automatic calibrations
#define AUTO_CALIBRATE_INTERVAL_MS 60000u
// ---------------------------------------------------------------------------------------
static uint16_t mcp3208_read(uint8_t ch) {
    // ch: 0..7
    // Transaction: 3 bytes
    //  - Byte0: 0b00000110 | (ch >> 2)   (Start=1, SGL/DIFF=1, D2)
    //  - Byte1: (ch & 0x3) << 6          (D1 D0 then 6 zeros)
    //  - Byte2: 0x00
    // Response: 12-bit value across rx1[3:0] and rx2[7:0]
    uint8_t tx[3];
    uint8_t rx[3];

    tx[0] = 0x06 | ((ch & 0x07) >> 2);
    tx[1] = (uint8_t)((ch & 0x03) << 6);
    tx[2] = 0x00;

    gpio_put(PIN_CS, 0);
    spi_write_read_blocking(SPI_PORT, tx, rx, 3);
    gpio_put(PIN_CS, 1);

    uint16_t value = ((rx[1] & 0x0F) << 8) | rx[2]; // 12 bits
    return value;
}

// Set the 4-bit select value on the HC4067 (S0..S3)
static inline void mux_set(uint8_t sel) {
    gpio_put(PIN_MUX_S0, sel & 0x1);
    gpio_put(PIN_MUX_S1, (sel >> 1) & 0x1);
    gpio_put(PIN_MUX_S2, (sel >> 2) & 0x1);
    gpio_put(PIN_MUX_S3, (sel >> 3) & 0x1);
}

// ------------------------ Calibration (adapted from hallscan.c) ------------------------
// Use MCP3208 reads to compute per-sensor baselines and thresholds so
// each sensor can have its own press threshold instead of a fixed value.
static uint16_t sample_adc_avg_for_adc(uint8_t adc_ch)
{
    uint32_t sum = 0;
    for (int i = 0; i < CALIBRATION_SAMPLES; ++i) {
        sum += mcp3208_read(adc_ch);
        // allow TinyUSB background processing during calibration samples
        tud_task();
        // shorter spacing between samples to speed calibration
        sleep_us(50);
    }
    return (uint16_t)(sum / CALIBRATION_SAMPLES);
}

void mcp3208_hallscan_calibrate(void)
{
    // mux_maps references the keymap arrays from hallscan_keymap.h
    const mux16_ref_t* mux_maps_local[MUX_COUNT] = { mux1_channels, mux2_channels };

    // initialize thresholds to 0
    for (int i = 0; i < SENSOR_COUNT; ++i) {
        sensor_baseline[i] = 0;
        sensor_thresholds[i] = 0;
    }

    for (uint8_t m = 0; m < MUX_COUNT; ++m) {
        uint8_t adc_ch = mux_to_adc[m];
        for (uint8_t ch = 0; ch < 16; ++ch) {
            const mux16_ref_t *ref = &mux_maps_local[m][ch];
            if (ref->sensor == 0 || ref->sensor > SENSOR_COUNT) continue;

            // Select channel on mux and settle
            mux_set(ch);
            sleep_us(MUX_SETTLE_US);
            // keep TinyUSB serviced while calibrating across many channels
            tud_task();

            uint16_t sample = sample_adc_avg_for_adc(adc_ch);
            if (sample < ADC_MIN_VALID) {
                // Floating/unconnected channel; skip calibration for this sensor
                continue;
            }

            uint8_t sidx = (uint8_t)(ref->sensor - 1);
            sensor_baseline[sidx] = sample;

            // threshold is percent below baseline
            uint32_t thr = ((uint32_t)sensor_baseline[sidx] * (100 - (uint32_t)SENSOR_THRESHOLD)) / 100;
            if (thr > 0xFFFF) thr = 0xFFFF;
            sensor_thresholds[sidx] = (uint16_t)thr;
        }
        // allow USB tasks between muxes
        tud_task();
    }
}
// -------------------------------------------------------------------------------

// Print the current mux output states (reads back the gpio pins so you can verify actual outputs)
// (removed debug print of select bits to keep output compact)

int main() {
    stdio_init_all();

    // Initialize USB (TinyUSB)
    tusb_init();

    // SPI setup
    spi_init(SPI_PORT, 1000 * 1000); // 1 MHz
    spi_set_format(SPI_PORT, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    gpio_set_function(PIN_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(PIN_MISO, GPIO_FUNC_SPI);

    // CS pin
    gpio_init(PIN_CS);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_put(PIN_CS, 1);

    // Configure mux select pins as outputs
    gpio_init(PIN_MUX_S0);
    gpio_set_dir(PIN_MUX_S0, GPIO_OUT);
    gpio_put(PIN_MUX_S0, 0);

    gpio_init(PIN_MUX_S1);
    gpio_set_dir(PIN_MUX_S1, GPIO_OUT);
    gpio_put(PIN_MUX_S1, 0);

    gpio_init(PIN_MUX_S2);
    gpio_set_dir(PIN_MUX_S2, GPIO_OUT);
    gpio_put(PIN_MUX_S2, 0);

    gpio_init(PIN_MUX_S3);
    gpio_set_dir(PIN_MUX_S3, GPIO_OUT);
    gpio_put(PIN_MUX_S3, 0);

    // Give USB time to connect — poll and service TinyUSB while waiting
    // This prevents long blocking sleeps from delaying USB stack servicing
    uint32_t usb_wait_ms = 5000u;
    uint32_t waited = 0u;
    while (!tud_mounted() && waited < usb_wait_ms) {
        tud_task();
        sleep_ms(10);
        waited += 10u;
    }
    if (tud_mounted()) {
        printf("USB mounted after %u ms\n", waited);
    } else {
        printf("USB not mounted after %u ms, continuing\n", waited);
    }

    // Run initial calibration to populate per-sensor baselines/thresholds
    mcp3208_hallscan_calibrate();

    // Auto-calibration timestamps (ms since boot)
    uint32_t last_activity_ms = to_ms_since_boot(get_absolute_time());
    uint32_t last_cal_ms = last_activity_ms;

    while (true) {
        // Allow TinyUSB background work
        tud_task();

        // pressed state tracking for sensors (1-based sensor ids)
        static bool prev_pressed[SENSOR_COUNT + 1] = {0};
        bool cur_pressed[SENSOR_COUNT + 1];
        for (int i = 0; i <= SENSOR_COUNT; i++) cur_pressed[i] = false;
        // Build one output block in a buffer and print it in a single call to avoid line-by-line prints
        // This reduces interleaving and sends the whole scan as one packet to the serial monitor.
        char outbuf[2048];
        size_t off = 0;
        size_t left = sizeof(outbuf);

        // Read all 16 select positions, capturing ADC0 and ADC1 for each select.
        uint16_t mux_vals[MUX_COUNT][16];
        for (uint8_t i = 0; i < MUX_COUNT; i++) for (int s = 0; s < 16; s++) mux_vals[i][s] = 0;

        for (uint8_t sel = 0; sel < 16; sel++) {
            mux_set(sel);
            // small settle time after switching the mux select lines
            sleep_us(MUX_SETTLE_US);
            // read both ADC inputs (ADC0 = MUX1, ADC1 = MUX2)
            uint16_t v0 = mcp3208_read(mux_to_adc[0]);
            uint16_t v1 = mcp3208_read(mux_to_adc[1]);
            mux_vals[0][sel] = v0;
            mux_vals[1][sel] = v1;
            // service TinyUSB frequently during the scan so enumeration/requests
            // are handled even with minimal idle delays.
            tud_task();
        }

        // Build current pressed set using HID_PRESS_THRESHOLD and the hallscan_keymap
        const mux16_ref_t *mux_maps[MUX_COUNT] = { mux1_channels, mux2_channels };
        for (uint8_t m = 0; m < MUX_COUNT; m++) {
            for (uint8_t s = 0; s < 16; s++) {
                sensor_id_t sid = mux_maps[m][s].sensor;
                if (sid != 0) {
                    uint8_t sidx = (uint8_t)(sid - 1);
                    uint16_t thr = sensor_thresholds[sidx];
                    if (thr != 0 && mux_vals[m][s] < thr) {
                        cur_pressed[sid] = true;
                    }
                }
            }
        }

        // If pressed set changed, build HID keyboard report (up to 6 keys)
        bool changed = false;
        for (int i = 1; i <= SENSOR_COUNT; i++) {
            if (cur_pressed[i] != prev_pressed[i]) { changed = true; break; }
        }

        if (changed) {
            if (!tud_hid_ready()) {
                // Diagnostic: HID not ready yet — print the USB/mount state
                printf("changed detected but tud_hid_ready()=false mounted=%d suspended=%d\n", tud_mounted(), tud_suspended());
            } else {
                uint8_t keys[6] = {0};
                int ki = 0;
                for (int i = 1; i <= SENSOR_COUNT && ki < 6; i++) {
                    if (cur_pressed[i]) {
                        uint8_t hidk = 0;
                        // map sensor id -> HID keycode (simple mapping)
                        switch (i) {
                            // letters
                            case S_A: hidk = HID_KEY_A; break;
                            case S_B: hidk = HID_KEY_B; break;
                            case S_C: hidk = HID_KEY_C; break;
                            case S_D: hidk = HID_KEY_D; break;
                            case S_E: hidk = HID_KEY_E; break;
                            case S_F: hidk = HID_KEY_F; break;
                            case S_G: hidk = HID_KEY_G; break;
                            case S_H: hidk = HID_KEY_H; break;
                            case S_I: hidk = HID_KEY_I; break;
                            case S_J: hidk = HID_KEY_J; break;
                            case S_K: hidk = HID_KEY_K; break;
                            case S_L: hidk = HID_KEY_L; break;
                            case S_M: hidk = HID_KEY_M; break;
                            case S_N: hidk = HID_KEY_N; break;
                            case S_O: hidk = HID_KEY_O; break;
                            case S_P: hidk = HID_KEY_P; break;
                            case S_Q: hidk = HID_KEY_Q; break;
                            case S_R: hidk = HID_KEY_R; break;
                            case S_S: hidk = HID_KEY_S; break;
                            case S_T: hidk = HID_KEY_T; break;
                            case S_U: hidk = HID_KEY_U; break;
                            case S_V: hidk = HID_KEY_V; break;
                            case S_W: hidk = HID_KEY_W; break;
                            case S_X: hidk = HID_KEY_X; break;
                            case S_Y: hidk = HID_KEY_Y; break;
                            case S_Z: hidk = HID_KEY_Z; break;
                            // punctuation
                            case S_COMM: hidk = HID_KEY_COMMA; break;
                            case S_DOT: hidk = HID_KEY_PERIOD; break;
                            case S_SCLN: hidk = HID_KEY_SEMICOLON; break;
                            case S_BSPC: hidk = HID_KEY_BACKSPACE; break;
                            case S_ENT: hidk = HID_KEY_ENTER; break;
                            case S_SPC1: hidk = HID_KEY_SPACE; break;
                            // arrows
                            case S_LEFT: hidk = HID_KEY_ARROW_LEFT; break;
                            case S_RGHT: hidk = HID_KEY_ARROW_RIGHT; break;
                            case S_UP: hidk = HID_KEY_ARROW_UP; break;
                            case S_DOWN: hidk = HID_KEY_ARROW_DOWN; break;
                            default: hidk = 0; break;
                        }
                        if (hidk) {
                            keys[ki++] = hidk;
                        }
                    }
                }
                // send report (modifier=0) using the keyboard report ID from descriptors
                tud_hid_keyboard_report(REPORT_ID_KEYBOARD, 0, keys);
                // Diagnostic print of sent keys
                printf("HID report sent keys:");
                for (int x = 0; x < 6; x++) if (keys[x]) printf(" %u", keys[x]);
                printf("\n");
            }
        }

        // copy cur->prev and detect activity
        bool any_pressed = false;
        for (int i = 1; i <= SENSOR_COUNT; i++) {
            prev_pressed[i] = cur_pressed[i];
            if (cur_pressed[i]) any_pressed = true;
        }

        // update last activity timestamp if a press is seen
        uint32_t now_ms = to_ms_since_boot(get_absolute_time());
        if (any_pressed) {
            last_activity_ms = now_ms;
        } else {
            // if we've been idle long enough and enough time passed since
            // last auto-calibration, perform a recalibration to adapt to drift
            if ((now_ms - last_activity_ms) >= AUTO_CALIBRATE_IDLE_MS && (now_ms - last_cal_ms) >= AUTO_CALIBRATE_INTERVAL_MS) {
                printf("Auto-calibrating after %u ms idle\n", (unsigned)(now_ms - last_activity_ms));
                mcp3208_hallscan_calibrate();
                last_cal_ms = to_ms_since_boot(get_absolute_time());
            }
        }

        // Now print one line per MUX containing all 16 channel readings (0..15)
        for (uint8_t mux_idx = 0; mux_idx < MUX_COUNT; mux_idx++) {
            int n = snprintf(outbuf + off, left, "MUX %u =", (unsigned)(mux_idx + 1));
            if (n < 0) n = 0;
            if ((size_t)n >= left) { off = sizeof(outbuf) - 1; left = 0; break; }
            off += (size_t)n; left -= (size_t)n;

            for (uint8_t sel = 0; sel < 16; sel++) {
                uint16_t raw = mux_vals[mux_idx][sel];
                if (left > 0) {
                    // print channel number (0-based) and zero-padded 4-digit value
                    n = snprintf(outbuf + off, left, " %s %u: %04u", (sel==0?"|":"|"), (unsigned)sel, (unsigned)raw);
                    if (n < 0) n = 0;
                    if ((size_t)n >= left) { off = sizeof(outbuf) - 1; left = 0; break; }
                    off += (size_t)n; left -= (size_t)n;
                }
            }

            if (left > 0) {
                int e = snprintf(outbuf + off, left, "\n");
                if (e < 0) e = 0;
                if ((size_t)e >= left) { off = sizeof(outbuf) - 1; left = 0; break; }
                off += (size_t)e; left -= (size_t)e;
            }
        }

        // append a separator line and print the entire block in a single call
        if (left > 0) {
            int s = snprintf(outbuf + off, left, "-----------\n");
            if (s > 0 && (size_t)s < left) { off += (size_t)s; left -= (size_t)s; }
        }
        if (off > 0) {
            // Ensure buffer is null-terminated
            outbuf[off < sizeof(outbuf) ? off : (sizeof(outbuf) - 1)] = '\0';
            printf("%s", outbuf);
        }
        // No extra idle delay between scans for maximum responsiveness.
        // We still call `tud_task()` at the top of the loop and during
        // ADC sampling/calibration so the USB stack is serviced.
    }
}
