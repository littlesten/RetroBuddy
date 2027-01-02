// The two bars around the page. RetroBuddy draws them; this shows its pictures and tells it where they're pointed at and pressed.
const { ipcRenderer } = require('electron');
ipcRenderer.on('bar', async (e, which, data, w, h) => {
  const c = document.getElementById(which); if (!c) return; const px = new ImageData(new Uint8ClampedArray(data), w, h); if (c.width !== w || c.height !== h) { c.width = w; c.height = h; } c.style.width = '100%'; c.style.height = h / (w / innerWidth) + 'px'; c.getContext('2d').putImageData(px, 0, 0);
});
const at = (k, e) => ipcRenderer.send('bar', k, e.clientX / innerWidth, e.clientY / innerHeight);
window.addEventListener('mousemove', e => at('move', e)); window.addEventListener('mousedown', e => { if (e.isTrusted && e.button === 0) at('down', e); e.preventDefault(); }); document.addEventListener('mouseleave', () => ipcRenderer.send('bar', 'leave', 0, 0)); window.addEventListener('contextmenu', e => e.preventDefault());
