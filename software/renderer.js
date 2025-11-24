const LED_COUNT = 8

// Lighting UI
const ledsDiv = document.getElementById('leds')
const colors = []
for (let i = 0; i < LED_COUNT; i++) {
  const wrapper = document.createElement('div')
  wrapper.className = 'led'
  const input = document.createElement('input')
  input.type = 'color'
  input.value = '#000000'
  input.dataset.idx = i
  input.addEventListener('input', (ev) => {
    const hex = ev.target.value
    colors[Number(ev.target.dataset.idx)] = hexToRgb(hex)
  })
  wrapper.appendChild(input)
  ledsDiv.appendChild(wrapper)
  colors.push({r:0,g:0,b:0})
}

function hexToRgb(hex) {
  const r = parseInt(hex.substr(1,2),16)
  const g = parseInt(hex.substr(3,2),16)
  const b = parseInt(hex.substr(5,2),16)
  return { r, g, b }
}

document.getElementById('send').addEventListener('click', async () => {
  const statusDiv = document.createElement('div')
  statusDiv.textContent = 'Sending...'
  statusDiv.style.cssText = 'position: fixed; top: 10px; right: 10px; background: #333; color: white; padding: 10px; border-radius: 5px;'
  document.body.appendChild(statusDiv)
  
  try {
    const res = await window.electronAPI.sendLeds(colors)
    if (!res.ok) {
      statusDiv.textContent = 'Error: ' + res.err
      statusDiv.style.background = '#c00'
    } else {
      statusDiv.textContent = 'Success!'
      statusDiv.style.background = '#0c0'
      statusDiv.style.color = '#000'
    }
  } catch (e) {
    statusDiv.textContent = 'Error: ' + String(e)
    statusDiv.style.background = '#c00'
  }
  
  setTimeout(() => statusDiv.remove(), 2000)
})

// Tab switching
const tabLighting = document.getElementById('tab-lighting')
const tabLayout = document.getElementById('tab-layout')
const panelLighting = document.getElementById('panel-lighting')
const panelLayout = document.getElementById('panel-layout')

function setActiveTab(tab) {
  if (tab === 'lighting') {
    tabLighting.classList.add('active')
    tabLayout.classList.remove('active')
    panelLighting.style.display = ''
    panelLayout.style.display = 'none'
  } else {
    tabLighting.classList.remove('active')
    tabLayout.classList.add('active')
    panelLighting.style.display = 'none'
    panelLayout.style.display = ''
  }
}

tabLighting.addEventListener('click', () => setActiveTab('lighting'))
tabLayout.addEventListener('click', () => {
  setActiveTab('layout')
  renderKLE()
})

// Simple KLE renderer - placeholder
function renderKLE() {
  const container = document.getElementById('kle-container')
  if (!container) return
  if (container.dataset.rendered) return
  container.innerHTML = ''

  // Simple sample layout: 3 rows, variable widths. Replace with real KLE JSON if available.
  const rows = [
    ['Esc','F1','F2','F3','F4','F5','F6','F7','F8','F9','F10','F11','F12','Prt'],
    ['`','1','2','3','4','5','6','7','8','9','0','-','=','Backspace'],
    ['Tab','Q','W','E','R','T','Y','U','I','O','P','[',']','\\']
  ]

  rows.forEach((r, ri) => {
    const row = document.createElement('div')
    row.className = 'kle-row'
    r.forEach((k, ki) => {
      const key = document.createElement('div')
      key.className = 'kle-key'
      // top-right key replacement: make last key in first row an encoder placeholder
      if (ri === 0 && ki === r.length - 1) {
        const enc = document.createElement('div')
        enc.className = 'encoder'
        enc.textContent = ''
        key.appendChild(enc)
      } else {
        key.textContent = k
      }
      row.appendChild(key)
    })
    container.appendChild(row)
  })

  container.dataset.rendered = '1'
}
