const LED_COUNT = 8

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
    colors[ev.target.dataset.idx] = hexToRgb(hex)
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
  
  const res = await window.electronAPI.sendLeds(colors)
  
  if (!res.ok) {
    statusDiv.textContent = 'Error: ' + res.err
    statusDiv.style.background = '#c00'
  } else {
    statusDiv.textContent = 'Success!'
    statusDiv.style.background = '#0c0'
    statusDiv.style.color = '#000'
  }
  
  setTimeout(() => statusDiv.remove(), 2000)
})
