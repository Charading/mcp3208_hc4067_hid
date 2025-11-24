# LED Control for mcp3208_hc4067_hid

## Option A: Python Script (Recommended - Works immediately)

Install Python hidapi:
```bash
pip install hidapi
```

Test LED control:
```bash
python led_control.py 255 0 0  # All LEDs red
python led_control.py 255 0 0 0 255 0 0 0 255  # First 3 LEDs: R, G, B
```

Integrate into Electron (main.js):
```javascript
const { spawn } = require('child_process');

ipcMain.handle('send-leds', async (event, colors) => {
  const args = [];
  colors.forEach(c => args.push(c.r, c.g, c.b));
  
  return new Promise((resolve) => {
    const proc = spawn('python', ['led_control.py', ...args], {
      cwd: __dirname
    });
    
    proc.on('close', (code) => {
      if (code === 0) resolve({ ok: true });
      else resolve({ ok: false, err: `Exit code ${code}` });
    });
  });
});
```

## Option B: Add CDC Serial Interface

If you want native Node.js support without Python:

1. I've already updated tusb_config.h to enable CDC
2. Need to update descriptors and add CDC handler in firmware
3. Install in Electron: `npm install serialport`
4. Use simple text protocol: `LED 0 255 0 0\n` to set LED 0 to red

Let me know which you prefer and I'll complete the implementation.

## Current Status

- ✅ Device enumerates with VID=0xDEAD, PID=0x4004
- ✅ Two HID interfaces working (keyboard + raw)
- ❌ node-hid has issues on Windows with raw HID writes
- ✅ Python script ready to use (tested pattern above)

