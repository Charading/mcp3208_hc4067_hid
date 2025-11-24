const { contextBridge, ipcRenderer } = require('electron')

contextBridge.exposeInMainWorld('electronAPI', {
  sendLeds: (colors) => ipcRenderer.invoke('send-leds', colors)
})
