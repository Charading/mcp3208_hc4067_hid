/**
 * receiver/main.c - Wireless HID Receiver
 * 
 * Receives keyboard HID reports via NRF24L01 and forwards them to USB HID.
 * - Blinks GP25 LED when data received
 * - Prints debug info to UART GP0/GP1
 * - Sends HID keyboard reports via TinyUSB
 * 
 * TEST MODE: When GP28 is LOW, sends a test packet to make TX LED blink
 */
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"

// TinyUSB
#include "tusb.h"
#include "class/hid/hid.h"

// NRF24L01 driver
#include "nrf24l01.h"

// Pin definitions
#define LED_PIN      25   // Onboard LED
#define OUTPUT_PIN   16   // Toggle when TX button pressed
#define BUTTON_PIN   28   // Button to send test packet back to TX

// Test packet command bytes
#define CMD_TEST_BUTTON  0xAA
#define CMD_LED_ON       0xBB
#define CMD_LED_OFF      0xCC

// HID report structure (matches what TX sends)
typedef struct {
    uint8_t modifier;
    uint8_t reserved;
    uint8_t keycodes[6];
} keyboard_report_t;

// USB callbacks (required by TinyUSB)
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, 
                                hid_report_type_t report_type, 
                                uint8_t* buffer, uint16_t reqlen) {
    (void)instance; (void)report_id; (void)report_type; 
    (void)buffer; (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                            hid_report_type_t report_type,
                            uint8_t const* buffer, uint16_t bufsize) {
    (void)instance; (void)report_id; (void)report_type;
    (void)buffer; (void)bufsize;
}

int main() {
    // Initialize stdio for UART debug on GP0/GP1
    stdio_init_all();
    
    // Give time for UART to stabilize
    sleep_ms(1000);
    
    printf("\n\n========================================\n");
    printf("Wireless HID Receiver - Starting\n");
    printf("========================================\n");
    
    // Initialize LED (GP25)
    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_put(LED_PIN, 0);
    
    // Initialize output pin (GP16) - controlled by TX button
    gpio_init(OUTPUT_PIN);
    gpio_set_dir(OUTPUT_PIN, GPIO_OUT);
    gpio_put(OUTPUT_PIN, 0);
    
    // Initialize button pin (GP28) with pull-up
    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);
    
    // Blink LED 3 times on startup
    printf("LED blink test...\n");
    for (int i = 0; i < 3; i++) {
        gpio_put(LED_PIN, 1);
        sleep_ms(200);
        gpio_put(LED_PIN, 0);
        sleep_ms(200);
    }
    printf("LED test done\n");
    
    // Initialize USB
    tusb_init();
    printf("USB initialized\n");
    
    // Wait for USB enumeration (with timeout)
    printf("Waiting for USB enumeration...\n");
    uint32_t usb_timeout = 5000; // 5 second timeout
    uint32_t start = to_ms_since_boot(get_absolute_time());
    while (!tud_mounted() && (to_ms_since_boot(get_absolute_time()) - start) < usb_timeout) {
        tud_task();
        sleep_ms(10);
    }
    if (tud_mounted()) {
        printf("USB mounted!\n");
    } else {
        printf("USB timeout - continuing anyway\n");
    }
    
    // Initialize NRF24L01
    printf("Initializing NRF24L01...\n");
    nrf24_init();
    printf("NRF24 SPI initialized\n");
    
    // Start in RX mode
    nrf24_init_rx();
    printf("NRF24L01 in RX mode\n");
    
    // Print status
    uint8_t status = nrf24_get_status();
    printf("NRF24 STATUS: 0x%02X\n", status);
    
    printf("\n*** READY ***\n");
    printf("- Press GP28 button to toggle TX LED\n");
    printf("- GP16 will toggle when TX sends button press\n\n");
    
    // Main loop variables
    keyboard_report_t last_report = {0};
    uint32_t rx_count = 0;
    uint32_t tx_count = 0;
    bool last_button = true; // Pull-up, so HIGH = not pressed
    static bool gp16_state = false;  // Track GP16 toggle state
    static bool tx_led_state = false; // Track what we're sending to TX
    
    while (true) {
        tud_task();
        
        // Check button (GP28) - toggle TX LED when pressed
        bool button_state = gpio_get(BUTTON_PIN);
        if (!button_state && last_button) {
            // Button just pressed (falling edge)
            tx_led_state = !tx_led_state;
            printf("Button pressed - sending %s to TX...\n", tx_led_state ? "LED_ON" : "LED_OFF");
            
            // Switch to TX mode briefly
            nrf24_init_tx();
            
            // Send test packet
            uint8_t test_payload[NRF_PAYLOAD_SIZE] = {0};
            test_payload[0] = tx_led_state ? CMD_LED_ON : CMD_LED_OFF;
            
            if (nrf24_send(test_payload, NRF_PAYLOAD_SIZE)) {
                tx_count++;
                printf("TX #%lu: sent OK\n", tx_count);
            } else {
                printf("TX: FAILED\n");
            }
            
            // Switch back to RX mode
            nrf24_init_rx();
            
            sleep_ms(50); // Debounce
        }
        last_button = button_state;
        
        // Check for received data
        if (nrf24_available()) {
            uint8_t payload[NRF_PAYLOAD_SIZE];
            nrf24_read(payload, NRF_PAYLOAD_SIZE);
            
            rx_count++;
            
            // Check if it's a test command (0xAA, 0xBB, 0xCC)
            if (payload[0] == CMD_TEST_BUTTON) {
                // TX button was pressed - toggle GP16
                gp16_state = !gp16_state;
                gpio_put(OUTPUT_PIN, gp16_state);
                gpio_put(LED_PIN, 1);
                printf("[RX #%lu] Test button -> GP16 %s\n", rx_count, gp16_state ? "HIGH" : "LOW");
                sleep_ms(50);
                gpio_put(LED_PIN, 0);
            } else if (payload[0] == CMD_LED_ON || payload[0] == CMD_LED_OFF) {
                // Command from other device - ignore on receiver
                printf("[RX #%lu] Command: 0x%02X\n", rx_count, payload[0]);
            } else {
                // Regular keyboard report - check if it has any actual keys
                keyboard_report_t report;
                report.modifier = payload[0];
                report.reserved = payload[1];
                memcpy(report.keycodes, &payload[2], 6);
                
                // Only process if different from last report
                if (memcmp(&report, &last_report, sizeof(report)) != 0) {
                    // Blink LED
                    gpio_put(LED_PIN, 1);
                    
                    // Check if there are actual keys pressed
                    bool has_keys = (report.modifier != 0);
                    for (int i = 0; i < 6 && !has_keys; i++) {
                        if (report.keycodes[i]) has_keys = true;
                    }
                    
                    if (has_keys) {
                        printf("[RX #%lu] Keys: mod=0x%02X ", rx_count, report.modifier);
                        for (int i = 0; i < 6; i++) {
                            if (report.keycodes[i]) printf("0x%02X ", report.keycodes[i]);
                        }
                        printf("\n");
                    } else {
                        printf("[RX #%lu] Key release\n", rx_count);
                    }
                    
                    // Send HID report
                    if (tud_hid_ready()) {
                        tud_hid_keyboard_report(0, report.modifier, report.keycodes);
                    }
                    
                    last_report = report;
                    sleep_ms(20);
                    gpio_put(LED_PIN, 0);
                }
                // If same as last report, silently ignore (no spam)
            }
        }
        
        sleep_ms(1);
    }
    
    return 0;
}
