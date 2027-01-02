// RetroBuddy's browser. It shows pages in one of two ways. REAL: a plain window of its own, placed over RetroBuddy's, with
// everything about the browser left as standard. Otherwise pages are sent to RetroBuddy as pictures, which needs some adjustments.
// They talk over a connection that only this computer can reach.
const { app, BrowserWindow, WebContentsView, session, ipcMain, screen } = require('electron');
const net = require('net'), fs = require('fs'), path = require('path');
const E = process.env, PORT = +E.RB_PORT, TOKEN = E.RB_TOKEN || '', DOWN = E.RB_DOWN, REAL = E.RB_WINDOW === '1', BARS = REAL && E.RB_BARS === '1', HOME = E.RB_HOME || 'https://www.google.com/';
for (const k of ['RB_PORT', 'RB_TOKEN']) delete process.env[k];
if (!PORT || !DOWN) app.exit(1);
const COMING = path.join(DOWN, '.incoming');
app.setPath('userData', E.RB_PROFILE); if (E.RB_SOFT === '1') app.disableHardwareAcceleration(); if (!REAL) { app.commandLine.appendSwitch('disable-features', 'HardwareMediaKeyHandling,MediaSessionService,IsolateOrigins,site-per-process,IsolateSandboxedIframes,OriginKeyedProcessesByDefault'); app.commandLine.appendSwitch('disable-site-isolation-trials');      // pages drawn this way can't pass clicks to a box with a process of its own, and captchas live in boxes like that
 app.commandLine.appendSwitch('autoplay-policy', 'user-gesture-required'); }
if (!app.requestSingleInstanceLock()) app.exit(3);
const NEVER = new Set('.exe .msi .msix .bat .cmd .com .scr .pif .ps1 .vbs .vbe .js .jse .wsf .hta .lnk .url .reg .dll .sys .cpl .jar .sh .run .deb .rpm .appimage .flatpakref .desktop .apk .dmg .pkg .app'.split(' '));
let sock, win, wc, view, filling = false, edge = [0, 0], scale = 1, full = true, showing = true, asleep = '', size = [1280, 700], zoom = 1, hold = false, placed = false, grab = false, lastX = 0, lastY = 0, nextId = 1, quitting = false; const items = new Map();
const esc = s => String(s).replace(/\\/g, '\\\\').replace(/\t/g, '\\t').replace(/\r/g, '').replace(/\n/g, '\\n'), un = s => s.replace(/\\(.)/g, (m, c) => c === 't' ? '\t' : c === 'n' ? '\n' : c);
function send(type, buf) { if (!sock || sock.destroyed) return; const h = Buffer.alloc(5); h.write(type, 0, 'latin1'); h.writeUInt32LE(buf.length, 1); sock.write(h); sock.write(buf); }
const say = (...a) => send('T', Buffer.from(a.map(esc).join('\t'), 'utf8'));
const web = u => /^https?:\/\//i.test(u) || u === 'about:blank';
function paint(dirty, image) {
  if (!showing || asleep || !sock) return; const s = image.getSize(); if (sock.writableLength > 24e6) { full = true; setTimeout(() => wc && !wc.isDestroyed() && wc.invalidate(), 60); return; }
  let r = full ? { x: 0, y: 0, width: s.width, height: s.height } : dirty; r = { x: Math.max(0, r.x), y: Math.max(0, r.y), width: r.width, height: r.height }; r.width = Math.min(r.width, s.width - r.x); r.height = Math.min(r.height, s.height - r.y); if (r.width <= 0 || r.height <= 0) return; full = false;
  const b = image.getBitmap(), out = Buffer.allocUnsafe(24 + r.width * r.height * 4); [s.width, s.height, r.x, r.y, r.width, r.height].forEach((v, i) => out.writeUInt32LE(v, i * 4));
  for (let y = 0; y < r.height; y++) { const o = ((r.y + y) * s.width + r.x) * 4; b.copy(out, 24 + y * r.width * 4, o, o + r.width * 4); } send('F', out);
}
const where = () => { if (!asleep && wc && !wc.isDestroyed()) say('at', wc.getURL(), wc.getTitle(), wc.isLoading() ? 1 : 0, wc.navigationHistory.canGoBack() ? 1 : 0, wc.navigationHistory.canGoForward() ? 1 : 0); };
function go(t) {
  t = t.trim(); if (!t) return; let u = t; if (!/^https?:\/\//i.test(t)) u = /^[^\s/]+\.[a-z]{2,}(:\d+)?([/?#].*)?$/i.test(t) || /^(localhost|\d+\.\d+\.\d+\.\d+)(:\d+)?([/?#].*)?$/i.test(t) ? 'https://' + t : 'https://www.google.com/search?q=' + encodeURIComponent(t);
  wc.loadURL(u).catch(() => {});
}
// ---- downloads
const tell = (id, d) => say('dl', id, d.state, d.name, d.item.getReceivedBytes(), d.item.getTotalBytes(), d.file || '');
function freeName(name) { const x = path.extname(name), b = name.slice(0, name.length - x.length); let n = name; for (let k = 2; fs.existsSync(path.join(DOWN, n)) && k < 1000; k++) n = `${b} (${k})${x}`; return n; }
function clean(n) { n = path.basename(n.replace(/\\/g, '/')).replace(/[<>:"/\\|?*\x00-\x1f]/g, '_').replace(/^\.+/, '').replace(/[. ]+$/, ''); if (/^(con|prn|aux|nul|com\d|lpt\d)(\.|$)/i.test(n)) n = '_' + n; while (Buffer.byteLength(n) > 180) { const x = path.extname(n).slice(0, 12); n = n.slice(0, n.length - x.length - 4) + x; } return n || 'download'; }
function onDownload(ev, item) {
  const name = clean(item.getFilename()); if (NEVER.has(path.extname(name).toLowerCase())) { ev.preventDefault(); say('blocked', name); return; }
  const id = nextId++, tmp = path.join(COMING, id + '.part'), d = { item, name, state: 'on', tries: 0, user: false }; items.set(id, d); item.setSavePath(tmp); if (hold) { item.pause(); d.state = 'held'; } tell(id, d);
  let last = 0; item.on('updated', (e, st) => {
    if (d.state === 'done' || d.state === 'gone') return;
    if (st === 'interrupted') { if (item.canResume() && d.tries < 30) { d.state = 'waiting'; d.tries++; clearTimeout(d.timer); d.timer = setTimeout(() => { if (d.state === 'waiting' && !hold) item.resume(); }, Math.min(30000, 1500 * d.tries)); } else d.state = 'stuck'; tell(id, d); return; }
    if (!item.isPaused()) { if (d.state !== 'on') { d.state = 'on'; } const now = Date.now(); if (now - last > 400) { last = now; tell(id, d); } }
  });
  item.once('done', (e, st) => {
    clearTimeout(d.timer); if (st === 'completed') { try { const n = freeName(name); fs.renameSync(tmp, path.join(DOWN, n)); d.file = n; d.state = 'done'; } catch (x) { d.state = 'failed'; } } else { d.state = st === 'cancelled' ? 'gone' : 'failed'; fs.rm(tmp, { force: true }, () => {}); } tell(id, d); if (quitting) return; items.delete(id);
  });
}
function dl(id, what) {
  const d = items.get(+id); if (!d) return; clearTimeout(d.timer); if (what === 'pause') { d.user = true; d.item.pause(); d.state = 'paused'; } if (what === 'resume') { d.user = false; d.tries = 0; if (!hold) { d.item.resume(); d.state = 'on'; } else d.state = 'held'; } if (what === 'cancel') { d.item.cancel(); return; } tell(+id, d);
}
function setHold(on) { if (hold === on) return; hold = on; for (const [id, d] of items) { if (d.user) continue; if (on) { clearTimeout(d.timer); d.item.pause(); d.state = 'held'; } else { d.item.resume(); d.state = 'on'; } tell(id, d); } }
// ---- what RetroBuddy asks for
const KEY = { Enter: 'Return', Left: 'Left', Right: 'Right', Up: 'Up', Down: 'Down', Backspace: 'Backspace', Delete: 'Delete', Tab: 'Tab', Home: 'Home', End: 'End', PageUp: 'PageUp', PageDown: 'PageDown', Escape: 'Escape' };
function key(k, mods) { const m = mods ? mods.split(',') : []; const c = KEY[k] || k; wc.sendInputEvent({ type: 'rawKeyDown', keyCode: c, modifiers: m }); if (k === 'Enter') wc.sendInputEvent({ type: 'char', keyCode: '\r', modifiers: m }); wc.sendInputEvent({ type: 'keyUp', keyCode: c, modifiers: m }); }
// A page drawn this way is never told that it's the one being used, so some of its buttons and boxes act as if you'd gone elsewhere. This tells it, while it's on screen.
function inUse(on) { if (REAL) return; try { const d = wc.debugger; if (!d.isAttached()) d.attach('1.3'); d.sendCommand('Emulation.setFocusEmulationEnabled', { enabled: on }).catch(() => {}); } catch (e) { } }
// Types into whichever box is chosen, wherever on the page it is
function fill(t, all, enter) { const f = wc.focusedFrame || wc.mainFrame; f.executeJavaScript(`(() => { ${all ? "document.execCommand('selectAll');" : ''} ${t || !all ? `document.execCommand('insertText', false, ${JSON.stringify(t)})` : "document.execCommand('delete')"}; })()`, true).catch(() => {}).then(() => { if (enter) setTimeout(() => key('Enter'), 60); }); }
// BARS: the window covers all of RetroBuddy's, with the page in the middle, for screens that only show one window at a time
function fit() { if (!view) return; const [w, h] = win.getContentSize(), t = filling ? 0 : Math.round(edge[0] / scale), b = filling ? 0 : Math.round(edge[1] / scale); view.setBounds({ x: 0, y: t, width: w, height: Math.max(40, h - t - b) }); }
function visible() {
  if (REAL) { const on = showing && !asleep && placed; wc.setAudioMuted(!on); if (on) { if (!win.isVisible()) { win.show(); win.focus(); wc.focus(); } } else if (win.isVisible()) win.hide(); return; }
  inUse(showing && !asleep); if (showing && !asleep) { full = true; wc.startPainting(); wc.setFrameRate(30); wc.setAudioMuted(false); wc.invalidate(); } else { wc.stopPainting(); wc.setAudioMuted(true); } }
function resize() { win.setContentSize(size[0], size[1]); wc.setZoomFactor(zoom); full = true; wc.invalidate(); }
function command(a) {
  const n = i => Math.round(+a[i]) || 0; if (REAL && ['size', 'move', 'down', 'up', 'wheel'].includes(a[0])) return; switch (a[0]) {
    case 'place': { if (!REAL) break; let r = { x: n(1), y: n(2), width: Math.max(100, n(3)), height: Math.max(80, n(4)) }; if (process.platform === 'win32') r = screen.screenToDipRect(null, r); else if (BARS) { scale = screen.getPrimaryDisplay().scaleFactor || 1; for (const k in r) r[k] = Math.round(r[k] / scale); } win.setBounds(r); if (BARS) { edge = [n(6), n(7)]; fit(); } const f = BARS ? scale : process.platform === 'win32' ? screen.getDisplayMatching(r).scaleFactor || 1 : 1; zoom = Math.max(.5, Math.min(3, (+a[5] || 1) / f)); wc.setZoomFactor(zoom); placed = true; visible(); break; }
    case 'bar': { if (!BARS) break; const d = Buffer.from(a[4], 'base64'), w = n(2), h = n(3); if (d.length === w * h * 4) win.webContents.send('bar', a[1] === 't' ? 't' : 'b', d, w, h); break; }
    case 'focus': if (REAL && win.isVisible()) { win.focus(); wc.focus(); } break; case 'grab': grab = a[1] === '1'; break;
    case 'size': size = [Math.max(200, Math.min(4096, n(1))), Math.max(150, Math.min(4096, n(2)))]; zoom = Math.max(.5, Math.min(3, +a[3] || 1)); resize(); break;
    case 'go': if (asleep) { asleep = ''; visible(); } go(a[1]); break; case 'home': go(HOME); break;
    case 'back': if (wc.navigationHistory.canGoBack()) wc.navigationHistory.goBack(); break; case 'fwd': if (wc.navigationHistory.canGoForward()) wc.navigationHistory.goForward(); break; case 'reload': wc.reload(); break; case 'stop': wc.stop(); break;
    case 'move': wc.sendInputEvent({ type: 'mouseMove', x: n(1), y: n(2), globalX: n(1), globalY: n(2), movementX: n(1) - lastX, movementY: n(2) - lastY, modifiers: a[3] === '1' ? ['leftButtonDown'] : [] }); lastX = n(1); lastY = n(2); break;
    case 'down': case 'up': wc.focus(); wc.sendInputEvent({ type: a[0] === 'down' ? 'mouseDown' : 'mouseUp', x: n(1), y: n(2), globalX: n(1), globalY: n(2), button: 'left', clickCount: n(3) || 1 }); break;
    case 'wheel': wc.sendInputEvent({ type: 'mouseWheel', x: n(1), y: n(2), globalX: n(1), globalY: n(2), deltaX: n(3), deltaY: n(4), canScroll: true, hasPreciseScrollingDeltas: true }); break;
    case 'key': key(a[1], a[2]); break; case 'text': if (REAL) { fill(a[1], false, false); break; } wc.insertText(a[1]).catch(() => {}); break; case 'edit': if (['copy', 'paste', 'cut', 'selectAll', 'undo'].includes(a[1])) wc[a[1]](); break;
    case 'settext': if (REAL) { fill(a[1], true, a[2] === '1'); break; } wc.selectAll(); setTimeout(() => { if (a[1]) wc.insertText(a[1]).catch(() => {}); else wc.delete(); if (a[2] === '1') setTimeout(() => key('Enter'), 80); }, 30); break;
    case 'show': showing = a[1] === '1'; visible(); break;
    case 'sleep': if (a[1] === '1' && !asleep) { asleep = wc.getURL() || HOME; visible(); wc.loadURL('about:blank').catch(() => {}); } else if (a[1] !== '1' && asleep) { const u = asleep; asleep = ''; visible(); wc.loadURL(web(u) ? u : HOME).catch(() => {}); } break;
    case 'dl': dl(a[1], a[2]); break; case 'hold': setHold(a[1] === '1'); break; case 'forget': session.fromPartition('persist:web').clearStorageData().then(() => session.fromPartition('persist:web').clearCache()).then(() => say('forgot')); break; case 'quit': bye(); break;
  }
}
function bye() { if (quitting) return; quitting = true; for (const d of items.values()) try { d.item.cancel(); } catch (e) {} if (win && !win.isDestroyed()) win.destroy(); setTimeout(() => app.exit(0), 150); }
app.on('window-all-closed', () => {});
app.on('web-contents-created', (e, c) => {
  c.on('will-navigate', ev => { if (!web(ev.url)) ev.preventDefault(); }); c.on('will-frame-navigate', ev => { if (!/^(https?|about|data|blob):/i.test(ev.url)) ev.preventDefault(); }); c.on('will-attach-webview', ev => ev.preventDefault());
  // one page at a time: a link that wants a new tab opens here instead. Windows nobody asked for don't open.
  let lastClick = 0; c.on('input-event', (ev, i) => { if (i.type === 'mouseUp' || i.type === 'mouseDown' || i.type === 'rawKeyDown') lastClick = Date.now(); }); c.setWindowOpenHandler(d => { if (d.disposition !== 'new-window' && Date.now() - lastClick < 1500 && /^https?:/i.test(d.url)) setImmediate(() => c.loadURL(d.url, { httpReferrer: d.referrer }).catch(() => {})); else say('popup'); return { action: 'deny' }; });
});
app.whenReady().then(() => {
  fs.rmSync(COMING, { recursive: true, force: true }); fs.mkdirSync(COMING, { recursive: true });
  const ses = session.fromPartition('persist:web'), fine = p => REAL && ['clipboard-sanitized-write', 'fullscreen', 'storage-access', 'top-level-storage-access'].includes(p); ses.setPermissionRequestHandler((w, p, cb) => cb(fine(p))); ses.setPermissionCheckHandler((w, p) => fine(p)); ses.setDevicePermissionHandler(() => false); ses.on('will-download', onDownload); ses.setSpellCheckerEnabled(false);
  if (!REAL) ses.setUserAgent(ses.getUserAgent().replace(/ (Electron|retrobuddy-browser|RetroBuddy Browser|RetroBuddyBrowser)\/\S+/gi, ''));
  const PAGE = { session: ses, sandbox: true, contextIsolation: true, nodeIntegration: false, webviewTag: false, spellcheck: false, preload: path.join(__dirname, 'preload.js') };
  if (REAL) {
    win = new BrowserWindow({ show: false, width: size[0], height: size[1], useContentSize: true, frame: false, thickFrame: false, roundedCorners: false, hasShadow: false, resizable: false, movable: false, minimizable: false, maximizable: false, fullscreenable: false, skipTaskbar: true, backgroundColor: '#ffffff', title: 'RetroBuddy Browser', webPreferences: BARS ? { sandbox: true, contextIsolation: true, nodeIntegration: false, backgroundThrottling: false, preload: path.join(__dirname, 'bars.js') } : PAGE });
    if (BARS) {
      view = new WebContentsView({ webPreferences: PAGE }); wc = view.webContents; win.contentView.addChildView(view); win.on('resize', fit); win.on('focus', () => wc.focus()); wc.on('enter-html-full-screen', () => { filling = true; fit(); }); wc.on('leave-html-full-screen', () => { filling = false; fit(); });
      win.webContents.on('did-finish-load', () => say('bars')); win.loadURL('data:text/html,' + encodeURIComponent('<!doctype html><title>RetroBuddy Browser</title><body style="margin:0;background:#cdc8be;overflow:hidden;cursor:default"><canvas id=t style="position:absolute;left:0;top:0"></canvas><canvas id=b style="position:absolute;left:0;bottom:0"></canvas>'));
      ipcMain.on('bar', (e, k, x, y) => { if (e.sender !== win.webContents) return; const [w, h] = win.getContentSize(); say('bar', k, Math.round(x * w * scale), Math.round(y * h * scale)); if (k === 'down') setTimeout(() => wc && !wc.isDestroyed() && wc.focus(), 30); });
    } else wc = win.webContents; win.removeMenu(); win.on('focus', () => say('front', 1)); win.on('blur', () => say('front', 0)); win.on('close', ev => { if (!quitting) { ev.preventDefault(); say('hot', 'Escape', ''); } });
    const HOT = ['Escape', 'F1', 'F3', 'F5', 'F6', 'F11'], CTRL = ['l', 'j', 'r', '=', '+', '-'];      // RetroBuddy's own keys. While its address bar is in use, it gets the rest as well
    const keys = (ev, i) => { const c = i.control || i.meta, mods = (c ? 'c' : '') + (i.shift ? 's' : '') + (i.alt ? 'a' : ''); const ours = grab || (!mods && HOT.includes(i.key)) || (c && !i.alt && CTRL.includes(i.key.toLowerCase())) || (i.alt && !c && ['ArrowLeft', 'ArrowRight'].includes(i.key)); if (!ours) return; ev.preventDefault(); if (i.type === 'keyDown') { if (grab && !c && !i.alt && [...i.key].length === 1) say('typed', i.key); else say('hot', i.key, mods); } }; wc.on('before-input-event', keys); if (BARS) win.webContents.on('before-input-event', keys);
  } else win = new BrowserWindow({ show: false, width: size[0], height: size[1], useContentSize: true, frame: false, skipTaskbar: true, title: 'RetroBuddy Browser', webPreferences: { offscreen: true, session: ses, sandbox: true, contextIsolation: true, nodeIntegration: false, nodeIntegrationInSubFrames: true, webviewTag: false, spellcheck: false, disableDialogs: true, backgroundThrottling: false, preload: path.join(__dirname, 'preload.js') } });
  if (!REAL) { wc = win.webContents; wc.setFrameRate(30); wc.on('paint', (e, dirty, image) => paint(dirty, image)); }
  for (const ev of ['did-start-loading', 'did-stop-loading', 'did-navigate', 'did-navigate-in-page', 'page-title-updated']) wc.on(ev, () => setImmediate(where)); const again = () => { for (const t of [20, 250]) setTimeout(() => { if (!REAL && wc && !wc.isDestroyed() && showing && !asleep) { full = true; wc.invalidate(); } }, t); }; wc.on('did-stop-loading', again); ses.on('will-download', again);      // a link that turns out to be a download leaves a blank page until it's drawn again
  wc.on('did-finish-load', () => wc.setZoomFactor(zoom)); wc.on('did-navigate', () => wc.setZoomFactor(zoom));
  wc.on('did-fail-load', (e, code, text, url, main) => { if (main && code !== -3) say('fail', url, text || code); }); wc.on('will-prevent-unload', ev => ev.preventDefault()); wc.on('cursor-changed', (e, t) => say('cursor', t)); wc.on('render-process-gone', (e, d) => { console.error('page gone: ' + d.reason + ' ' + d.exitCode); say('crash', d.reason); });
  ipcMain.on('box', (e, b) => { if (b && typeof b.value === 'string') say('box', String(b.kind).slice(0, 12), b.value.slice(0, 2000)); });
  inUse(true); wc.on('did-navigate', () => inUse(showing && !asleep));
  sock = net.connect(PORT, '127.0.0.1', () => { sock.setNoDelay(true); sock.write(TOKEN + '\n'); say('ready', process.versions.electron); if (REAL) { const h = win.getNativeWindowHandle(); say('window', h.length >= 8 ? h.readBigUInt64LE() : h.readUInt32LE()); } });
  let buf = ''; sock.setEncoding('utf8'); sock.on('data', s => { buf += s; let i; while ((i = buf.indexOf('\n')) >= 0) { const l = buf.slice(0, i); buf = buf.slice(i + 1); try { command(l.split('\t').map(un)); } catch (x) { } } });
  sock.on('close', bye); sock.on('error', bye);      // RetroBuddy has gone, so there's nobody to show pages to
});
