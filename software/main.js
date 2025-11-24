const { app, BrowserWindow, ipcMain } = require('electron')
const path = require('path')
const { spawn } = require('child_process')



function createWindow () {
  const win = new BrowserWindow({
    width: 600,
    height: 400,
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      nodeIntegration: false,
      contextIsolation: true
    }
  })

  win.loadFile('index.html')
}

app.whenReady().then(() => {
  createWindow()

  app.on('activate', function () {
    if (BrowserWindow.getAllWindows().length === 0) createWindow()
  })
})

app.on('window-all-closed', function () {
  if (process.platform !== 'darwin') app.quit()
})

ipcMain.handle('send-leds', async (event, colors) => {
  // colors: array of {r,g,b} length 8
  // Build args for Python script: r g b r g b ...
  const args = [];
  colors.forEach(c => {
    args.push(String(c.r), String(c.g), String(c.b));
  });

  return new Promise((resolve) => {
    const scriptPath = path.join(__dirname, 'led_control.py');
    console.log('Calling Python:', 'python', scriptPath, args.slice(0, 9).join(' '));
    
    const proc = spawn('python', [scriptPath, ...args]);
    
    let stdout = '';
    let stderr = '';
    
    proc.stdout.on('data', (data) => {
      stdout += data.toString();
    });
    
    proc.stderr.on('data', (data) => {
      stderr += data.toString();
    });
    
    proc.on('close', (code) => {
      if (stdout) console.log('Python output:', stdout);
      if (stderr) console.error('Python error:', stderr);
      
      if (code === 0) {
        resolve({ ok: true });
      } else {
        resolve({ ok: false, err: stderr || `Exit code ${code}` });
      }
    });
    
    proc.on('error', (err) => {
      console.error('Failed to start Python:', err);
      resolve({ ok: false, err: `Failed to start Python: ${err.message}` });
    });
  });
})
