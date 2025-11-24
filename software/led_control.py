#!/usr/bin/env python3
"""
Simple LED control via raw HID for mcp3208_hc4067_hid
Usage: python led_control.py <r> <g> <b> [<r2> <g2> <b2> ...]
Example: python led_control.py 255 0 0 0 255 0 0 0 255  # First 3 LEDs: red, green, blue
"""
import sys
import hid

VID = 0xDEAD
PID = 0x4004
REPORT_ID = 0x02
CMD_SET_LEDS = 0x01
LED_COUNT = 8

def main():
    if len(sys.argv) < 4:
        print("Usage: python led_control.py <r> <g> <b> [<r2> <g2> <b2> ...]")
        print("Example: python led_control.py 255 0 0  # Set all LEDs to red")
        sys.exit(1)
    
    # Parse RGB values
    values = [int(x) for x in sys.argv[1:]]
    if len(values) % 3 != 0:
        print("Error: RGB values must be in groups of 3")
        sys.exit(1)
    
    colors = []
    for i in range(0, len(values), 3):
        colors.append((values[i], values[i+1], values[i+2]))
    
    # Pad to 8 LEDs if fewer provided
    while len(colors) < LED_COUNT:
        colors.append((0, 0, 0))
    
    # Open HID device
    device = None
    try:
        # Find device with usage_page 0xFF00 (raw HID, not keyboard)
        devices = hid.enumerate(VID, PID)
        raw_device = None
        for d in devices:
            if d.get('usage_page') == 0xFF00:
                raw_device = d
                break
        
        if not raw_device:
            print(f"Error: Raw HID device not found (VID={VID:04X} PID={PID:04X})")
            print("Available devices:")
            for d in devices:
                print(f"  Path: {d.get('path', 'N/A')}, Usage Page: {d.get('usage_page', 0):04X}")
            sys.exit(1)
        
        device = hid.device()
        device.open_path(raw_device['path'])
        print(f"Opened: {raw_device['path']}")
        
        # Build report: [REPORT_ID, CMD, R0, G0, B0, R1, G1, B1, ...]
        report = [REPORT_ID, CMD_SET_LEDS]
        for r, g, b in colors[:LED_COUNT]:
            report.extend([r & 0xFF, g & 0xFF, b & 0xFF])
        
        # Pad to 64 bytes (65 with report ID)
        while len(report) < 65:
            report.append(0)
        
        print(f"Sending: {' '.join(f'{x:02X}' for x in report[:26])}")
        device.write(report)
        print("Success!")
        
    except Exception as e:
        print(f"Error: {e}")
        import traceback
        traceback.print_exc()
        sys.exit(1)
    finally:
        if device:
            device.close()

if __name__ == '__main__':
    main()
