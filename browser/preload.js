// Tells RetroBuddy when a text box is chosen, so it can offer the on-screen keyboard. Nothing else on the page is looked at.
const { ipcRenderer } = require('electron');
const KINDS = ['text', 'search', 'url', 'email', 'tel', 'number', 'password', ''];
function box(e) {
  if (!e || !e.tagName) return null;
  if (e.tagName === 'TEXTAREA') return { kind: 'text', value: e.value };
  if (e.tagName === 'INPUT' && KINDS.includes((e.getAttribute('type') || '').toLowerCase()) && !e.readOnly && !e.disabled) { const k = (e.getAttribute('type') || 'text').toLowerCase(); return { kind: k, value: k === 'password' ? '' : e.value }; }
  return e.isContentEditable ? { kind: 'text', value: '' } : null;
}
window.addEventListener('mouseup', ev => { if (!ev.isTrusted) return; const t = ev.composedPath()[0]; setTimeout(() => { const b = box(document.activeElement); if (b && (t === document.activeElement || document.activeElement.contains(t) || (t.closest && (t.closest('form') || t.closest('label'))))) ipcRenderer.send('box', b); }, 60); }, true);
window.addEventListener('click', ev => { const t = ev.target; if (t && t.tagName === 'INPUT' && t.type === 'file') ev.preventDefault(); }, true);      // no uploads from here
