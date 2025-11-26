# Changelog — 2025-11-26

Summary of work done today on this repository (wireless keyboard with NRF24L01 + MCP3208 hall scan):

## Wireless & driver
- Added a self-contained NRF24L01 driver:
  - `nrf24l01.h`, `nrf24l01.c`.
  - Uses SPI1 (GP10=SCK, GP11=MOSI, GP12=MISO, GP13=CSN, GP14=CE, GP15=IRQ).
  - Address: `{'K','E','Y','0','1'}` (5 bytes), payload size = 8, channel = 76, 1 Mbps.
  - Low-level SPI helpers, read/write/command helpers, debug register read/write verification.
  - Temporarily disabled auto-ack for reliable debug; TX checks `TX_DS` and RX checks `RX_DR`.

## Transmitter (`main_firmware`)
- `main_firmware.c` updates:
  - Init NRF24L01 early so the TX works when powered via `VSYS` (no USB data connection required).
  - `GP23` test button (active LOW) sends `CMD_TEST_BUTTON` (0xAA) to the receiver.
  - Separated USB HID send from RF send: USB HID is sent only when `tud_hid_ready()`, RF always transmits key changes.
  - Removed blocking wait for USB enumeration (2s timeout instead of indefinite wait).
  - Added status LED blinks to indicate NRF init and ready state.

## Receiver (`receiver/main.c`)
- `receiver/main.c` updates:
  - Stays in RX mode and listens; added debug prints.
  - `GP28` button toggles sending `CMD_LED_ON`/`CMD_LED_OFF` back to TX.
  - `CMD_TEST_BUTTON` (0xAA) from TX toggles `GP16` on the receiver (toggle behavior implemented).
  - HID forwarding: only forward reports when the report differs from the last to prevent spam of empty releases.
  - LED blinks and clearer logging for payloads and HID events.

## Hallscan / HID integration
- The hallscan sensor scan loop sends keyboard HID reports (6-key) and now **always** forwards them over RF even if USB is not present.
- USB HID reports are still only sent when host is connected.

## Fixes & debugging
- Cleaned up and fully rewrote a corrupted `nrf24l01.c` implementation.
- Added register readback checks (e.g., `SETUP_AW`) to detect wiring issues (cfg=0x00 indicates no response).
- Reworked `nrf24_send()` to flush FIFOs and check `TX_DS` reliably.
- `nrf24_available()` now checks `RX_DR` (STATUS bit) only to avoid false positives that caused spamming.
- Removed noisy per-send prints; added useful diagnostics for init and failures.

## Build outputs
- Two UF2 targets generated in `build/`:
  - `main_firmware.uf2` (TX)
  - `receiver.uf2` (RX)
- Build via VS Code "Compile Project" task (uses `ninja`/CMake). The UF2 files are in `build/`.

## Known limitations & recommendations
- Auto-ACK is currently disabled to simplify debugging. To improve reliability, re-enable auto-ack and implement IRQ-driven TX/RX switching (or keep RX always listening on the receiver side and use acknowledgements there).
- Powering via `VSYS` or external regulators: ensure a stable 3.3V supply for the NRF24L01 (use a decoupling capacitor, e.g., 10µF at the module VCC/GND).
- Consider adding IRQ-based handling to avoid polling and mode switching delays.
- Consider adding backoff/retry strategies when `nrf24_send()` fails.

## What I wish to implement
- SignalRGB
- VIA support
- Communication to board over wireless*
- SRGB working over wireless*
- Implement wireless into Shego75
- Battery logic
**not 100% neccessary but would be nice*

## Quick rebuild & flash commands
- Rebuild (from project root):

```powershell
# from Windows PowerShell in the project folder
cmake -S . -B build
cmake --build build --target main_firmware
cmake --build build --target receiver
```

- Flash:
  - Copy `build\main_firmware.uf2` to TX Pico (boot into UF2) or use `picotool` if available.
  - Copy `build\receiver.uf2` to RX Pico (boot into UF2) or use `picotool`.

---

If you want, I can:
- Re-enable auto-ack and implement IRQ-driven ACK handling.
- Add a small serial-logging Python script to visualize TX/RX exchanges.
- Add a `README.md` entry documenting wiring and test steps (power/VSYS notes).

Pick one and I'll implement it next.