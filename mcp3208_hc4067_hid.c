// mcp3208_demo.c - cleaned single implementation
#include <stdio.h>
#include "pico/stdlib.h"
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

// HID/raw handler for vendor commands
#include "hid_reports.h"

// LED control
#include "lighting.h"

// Define per-sensor baseline and threshold arrays (hallscan_config.h declares them extern)
uint16_t sensor_baseline[SENSOR_COUNT];
uint16_t sensor_thresholds[SENSOR_COUNT];

// -----------------------------------------------------------------------------
// TinyUSB HID callback stubs
// Provide report GET/SET handlers. Route raw HID OUT reports to hid_reports.c

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
    // If host sent a raw HID report (REPORT_ID_RAW), forward it to handler
    if (report_id == REPORT_ID_RAW) {
        hid_raw_receive(instance, report_id, buffer, bufsize);
    }
    (void) instance; (void) report_type;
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
#define MUX_SETTLE_US 200u
// Delay between full scans in milliseconds (lower = faster updates)
#define SCAN_DELAY_MS 80u

// HID thresholds: treat values >= this as a press
#define HID_PRESS_THRESHOLD 1350u
// Cleaned single-file implementation
#include <stdio.h>
#include "pico/stdlib.h"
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

// HID/raw handler for vendor commands
#include "hid_reports.h"

// LED control
#include "lighting.h"

// Define per-sensor baseline and threshold arrays (hallscan_config.h declares them extern)
uint16_t sensor_baseline[SENSOR_COUNT];
uint16_t sensor_thresholds[SENSOR_COUNT];

// -----------------------------------------------------------------------------
// TinyUSB HID callback stubs
// Provide report GET/SET handlers. Route raw HID OUT reports to hid_reports.c

uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
    (void)instance; (void)report_id; (void)report_type; (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
    // If host sent a raw HID report (REPORT_ID_RAW), forward it to handler
    if (report_id == REPORT_ID_RAW) {
        hid_raw_receive(instance, report_id, buffer, bufsize);
    }
    (void) instance; (void) report_type;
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
#define MUX_SETTLE_US 200u
// Delay between full scans in milliseconds (lower = faster updates)
#define SCAN_DELAY_MS 80u

// HID thresholds: treat values >= this as a press
#define HID_PRESS_THRESHOLD 1350u
// ---------------------------------------------------------------------------------------
static uint16_t mcp3208_read(uint8_t ch) {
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
        sleep_us(500);
    }
    return (uint16_t)(sum / CALIBRATION_SAMPLES);
}

void mcp3208_hallscan_calibrate(void)
{
    const mux16_ref_t* mux_maps_local[MUX_COUNT] = { mux1_channels, mux2_channels };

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

            uint16_t sample = sample_adc_avg_for_adc(adc_ch);
            if (sample < ADC_MIN_VALID) {
                continue;
            }

            uint8_t sidx = (uint8_t)(ref->sensor - 1);
            sensor_baseline[sidx] = sample;

            uint32_t thr = ((uint32_t)sensor_baseline[sidx] * (100 - (uint32_t)SENSOR_THRESHOLD)) / 100;
            if (thr > 0xFFFF) thr = 0xFFFF;
            sensor_thresholds[sidx] = (uint16_t)thr;
        }
    }
}
// -------------------------------------------------------------------------------

int main() {
    stdio_init_all();

    // Initialize lighting early so LEDs respond to commands
    lighting_init();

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

    // Give USB time to connect
    sleep_ms(1000);

    // Run calibration to populate per-sensor baselines/thresholds
    mcp3208_hallscan_calibrate();

    while (true) {
        // Allow TinyUSB background work
        tud_task();

        // pressed state tracking for sensors (1-based sensor ids)
        static bool prev_pressed[SENSOR_COUNT + 1] = {0};
        bool cur_pressed[SENSOR_COUNT + 1];
        for (int i = 0; i <= SENSOR_COUNT; i++) cur_pressed[i] = false;
        char outbuf[2048];
        size_t off = 0;
        size_t left = sizeof(outbuf);

        uint16_t mux_vals[MUX_COUNT][16];
        for (uint8_t i = 0; i < MUX_COUNT; i++) for (int s = 0; s < 16; s++) mux_vals[i][s] = 0;

        for (uint8_t sel = 0; sel < 16; sel++) {
            mux_set(sel);
            // small settle time after switching the mux select lines
            sleep_us(MUX_SETTLE_US);
            // read both ADC inputs
            uint16_t v0 = mcp3208_read(mux_to_adc[0]);
            uint16_t v1 = mcp3208_read(mux_to_adc[1]);
            mux_vals[0][sel] = v0;
            mux_vals[1][sel] = v1;
        }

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

        bool changed = false;
        for (int i = 1; i <= SENSOR_COUNT; i++) {
            if (cur_pressed[i] != prev_pressed[i]) { changed = true; break; }
        }

        if (changed && tud_hid_ready()) {
            uint8_t keys[6] = {0};
            int ki = 0;
            for (int i = 1; i <= SENSOR_COUNT && ki < 6; i++) {
                if (cur_pressed[i]) {
                    uint8_t hidk = 0;
                    switch (i) {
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
                        case S_COMM: hidk = HID_KEY_COMMA; break;
                        case S_DOT: hidk = HID_KEY_PERIOD; break;
                        case S_SCLN: hidk = HID_KEY_SEMICOLON; break;
                        case S_BSPC: hidk = HID_KEY_BACKSPACE; break;
                        case S_ENT: hidk = HID_KEY_ENTER; break;
                        case S_SPC1: hidk = HID_KEY_SPACE; break;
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
            tud_hid_keyboard_report(0, 0, keys);
        }

        for (int i = 1; i <= SENSOR_COUNT; i++) prev_pressed[i] = cur_pressed[i];

        for (uint8_t mux_idx = 0; mux_idx < MUX_COUNT; mux_idx++) {
            int n = snprintf(outbuf + off, left, "MUX %u =", (unsigned)(mux_idx + 1));
            if (n < 0) n = 0;
            if ((size_t)n >= left) { off = sizeof(outbuf) - 1; left = 0; break; }
            off += (size_t)n; left -= (size_t)n;

            for (uint8_t sel = 0; sel < 16; sel++) {
                uint16_t raw = mux_vals[mux_idx][sel];
                if (left > 0) {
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

        if (left > 0) {
            int s = snprintf(outbuf + off, left, "-----------\n");
            if (s > 0 && (size_t)s < left) { off += (size_t)s; left -= (size_t)s; }
        }
        if (off > 0) {
            outbuf[off < sizeof(outbuf) ? off : (sizeof(outbuf) - 1)] = '\0';
            printf("%s", outbuf);
        }
        // small pause between full scans
        sleep_ms(SCAN_DELAY_MS);

        // keep loop cooperative for USB
        sleep_ms(0);
    }
}
