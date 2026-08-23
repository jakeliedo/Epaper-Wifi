'use strict';

const BUF_SIZE = 3813; // ceil(122×250/8) — physical panel, always fixed

/* ── State ── */
let orientation = 'portrait';
let activeTab   = 'text';
let uploadedImage = null;
let clockSynced   = false;

function isLandscape() { return orientation === 'landscape'; }
function DRAW_W()  { return isLandscape() ? 250 : 122; }
function DRAW_H()  { return isLandscape() ? 122 : 250; }

/* ── DOM refs ── */
const preview        = document.getElementById('preview');
const previewLabel   = document.getElementById('preview-label');
const renderCanvas   = document.getElementById('render-canvas');
const textInput      = document.getElementById('text-input');
const fontSizeEl     = document.getElementById('font-size');
const textAlignV     = document.getElementById('text-align-v');
const textColorEl    = document.getElementById('text-color');
const boldCheck      = document.getElementById('bold-check');
const imageInput     = document.getElementById('image-input');
const ditherCheck    = document.getElementById('dither-check');
const invertCheck    = document.getElementById('invert-check');
const sendBtn        = document.getElementById('send-btn');
const progressBar    = document.getElementById('progress-bar');
const progressFill   = document.getElementById('progress-fill');
const messageEl      = document.getElementById('message');
const statusDot      = document.getElementById('status-dot');
const statusText     = document.getElementById('status-text');
const clockLayout    = document.getElementById('clock-layout');
const clockShowDate  = document.getElementById('clock-show-date');
const clockShowInfo  = document.getElementById('clock-show-info');
const clockInfoText  = document.getElementById('clock-info-text');
const clockSubText   = document.getElementById('clock-sub-text');
const clockInfoField = document.getElementById('clock-info-field');
const clockSubField  = document.getElementById('clock-sub-field');
const clockModeToggle= document.getElementById('clock-mode-toggle');
const clockSendBtn   = document.getElementById('clock-send-btn');
const clockLiveEl    = document.getElementById('clock-live');
const clockSyncEl    = document.getElementById('clock-sync-status');
const clockClassicOpts = document.getElementById('clock-classic-opts');

/* ── Canvas size ── */
function updateCanvasSize() {
  const W = DRAW_W(), H = DRAW_H();
  renderCanvas.width  = W;
  renderCanvas.height = H;
  const scale = isLandscape() ? Math.min(1.8, 340/W) : 1.5;
  preview.width  = Math.round(W * scale);
  preview.height = Math.round(H * scale);
  previewLabel.textContent = isLandscape()
    ? 'Xem trước — Landscape 250 × 122 px'
    : 'Xem trước — Portrait 122 × 250 px';
}

/* ── Orientation toggle ── */
document.querySelectorAll('.orient-btn').forEach(btn => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.orient-btn').forEach(b => b.classList.remove('active'));
    btn.classList.add('active');
    orientation = btn.dataset.orient;
    updateCanvasSize();
    renderPreview();
  });
});

/* ── Content tabs ── */
document.querySelectorAll('.tab').forEach(btn => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.tab').forEach(b => b.classList.remove('active'));
    document.querySelectorAll('.tab-content').forEach(c => c.classList.remove('active'));
    btn.classList.add('active');
    activeTab = btn.dataset.tab;
    document.getElementById('tab-' + activeTab).classList.add('active');
    document.body.classList.toggle('clock-active', activeTab === 'clock');
    renderPreview();
  });
});

/* ── Image upload ── */
imageInput.addEventListener('change', e => {
  const file = e.target.files[0];
  if (!file) return;
  const img = new Image();
  img.onload = () => { uploadedImage = img; renderPreview(); };
  img.src = URL.createObjectURL(file);
});

/* ── Clock option watchers ── */
function updateClockFieldVis() {
  const layout = parseInt(clockLayout.value);
  clockClassicOpts.style.display = layout === 1 ? 'none' : '';
  clockSubField.style.display    = layout >= 2 ? '' : 'none';
  clockInfoField.style.display   = clockShowInfo.checked ? '' : 'none';
}

[clockLayout, clockShowDate, clockShowInfo, clockInfoText, clockSubText].forEach(el => {
  el.addEventListener('change', () => { updateClockFieldVis(); renderPreview(); });
  el.addEventListener('input',  () => { renderPreview(); });
});

/* ── Floyd-Steinberg dithering ── */
function ditherGrayscale(data, w, h) {
  const g = new Float32Array(w * h);
  for (let i = 0; i < w*h; i++)
    g[i] = 0.299*data[i*4] + 0.587*data[i*4+1] + 0.114*data[i*4+2];
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const idx=y*w+x, old=g[idx], nv=old<128?0:255;
    g[idx]=nv; const err=old-nv;
    if(x+1<w)      g[idx+1]   +=err*7/16;
    if(y+1<h){
      if(x>0)       g[idx+w-1] +=err*3/16;
                    g[idx+w]   +=err*5/16;
      if(x+1<w)     g[idx+w+1] +=err*1/16;
    }
  }
  return g;
}

/* ══════════════════════════════════════════════════════════════════════
   7-SEGMENT CLOCK RENDERER (mirrors clock_face.cpp)
   Portrait  digits: W=20, H=76, T=5, G=1
   Landscape digits: W=18, H=72, T=4, G=1
   ══════════════════════════════════════════════════════════════════════ */
const SEG = [0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07,0x7F,0x6F];

// Rounded segment: fill rect then clear corners for a softer look
function fillSeg(ctx, x, y, w, h) {
  if (w <= 0 || h <= 0) return;
  const r = Math.min(Math.floor(Math.min(w, h) / 2), 3);
  if (ctx.roundRect) {
    ctx.beginPath(); ctx.roundRect(x, y, w, h, r); ctx.fill();
  } else {
    // Fallback: fill + clear four corners
    ctx.fillRect(x, y, w, h);
    ctx.clearRect(x, y, 1, 1); ctx.clearRect(x+w-1, y, 1, 1);
    ctx.clearRect(x, y+h-1, 1, 1); ctx.clearRect(x+w-1, y+h-1, 1, 1);
  }
}

function drawSeg(ctx, x, y, d, DW, DH, T, G) {
  if (d < 0 || d > 9) return;
  const s = SEG[d]; ctx.fillStyle = '#000';
  if(s&0x01) fillSeg(ctx, x+T+G, y,          DW-2*T-2*G, T);
  if(s&0x02) fillSeg(ctx, x+DW-T,y+T+G,      T,           DH/2-T-2*G);
  if(s&0x04) fillSeg(ctx, x+DW-T,y+DH/2+G,   T,           DH/2-T-2*G);
  if(s&0x08) fillSeg(ctx, x+T+G, y+DH-T,     DW-2*T-2*G, T);
  if(s&0x10) fillSeg(ctx, x,     y+DH/2+G,   T,           DH/2-T-2*G);
  if(s&0x20) fillSeg(ctx, x,     y+T+G,      T,           DH/2-T-2*G);
  if(s&0x40) fillSeg(ctx, x+T+G, y+DH/2-Math.floor(T/2), DW-2*T-2*G, T);
}

function drawColon(ctx, x, y, DH, S) {
  ctx.fillStyle = '#000';
  ctx.fillRect(x, y + Math.floor(DH/4 - S/2), S, S);
  ctx.fillRect(x, y + Math.floor(3*DH/4 - S/2), S, S);
}

function drawHHMM(ctx, h, m, dy, DW, DH, T, G, startX, colW, colS) {
  drawSeg(ctx, startX,             dy, Math.floor(h/10), DW, DH, T, G);
  drawSeg(ctx, startX+DW+3,        dy, h%10,             DW, DH, T, G);
  drawColon(ctx, startX+2*DW+6,    dy, DH, colS);
  drawSeg(ctx, startX+2*DW+6+colW, dy, Math.floor(m/10), DW, DH, T, G);
  drawSeg(ctx, startX+3*DW+9+colW, dy, m%10,             DW, DH, T, G);
}

/* ── 5×7 pixel font ── */
const F5X7 = [
  [0,0,0,0,0],[0,0,0x5F,0,0],[0,7,0,7,0],[0x14,0x7F,0x14,0x7F,0x14],
  [0x24,0x2A,0x7F,0x2A,0x12],[0x23,0x13,8,0x64,0x62],[0x36,0x49,0x55,0x22,0x50],
  [0,5,3,0,0],[0,0x1C,0x22,0x41,0],[0,0x41,0x22,0x1C,0],[0x14,8,0x3E,8,0x14],
  [8,8,0x3E,8,8],[0,0x50,0x30,0,0],[8,8,8,8,8],[0,0x60,0x60,0,0],
  [0x20,0x10,8,4,2],[0x3E,0x51,0x49,0x45,0x3E],[0,0x42,0x7F,0x40,0],
  [0x72,0x49,0x49,0x49,0x46],[0x21,0x41,0x49,0x4D,0x33],[0x18,0x14,0x12,0x7F,0x10],
  [0x27,0x45,0x45,0x45,0x39],[0x3C,0x4A,0x49,0x49,0x30],[1,0x71,9,5,3],
  [0x36,0x49,0x49,0x49,0x36],[6,0x49,0x49,0x29,0x1E],[0,0x36,0x36,0,0],
  [0,0x56,0x36,0,0],[8,0x14,0x22,0x41,0],[0x14,0x14,0x14,0x14,0x14],
  [0,0x41,0x22,0x14,8],[2,1,0x51,9,6],[0x32,0x49,0x79,0x41,0x3E],
  [0x7E,0x11,0x11,0x11,0x7E],[0x7F,0x49,0x49,0x49,0x36],[0x3E,0x41,0x41,0x41,0x22],
  [0x7F,0x41,0x41,0x22,0x1C],[0x7F,0x49,0x49,0x49,0x41],[0x7F,9,9,9,1],
  [0x3E,0x41,0x49,0x49,0x7A],[0x7F,8,8,8,0x7F],[0,0x41,0x7F,0x41,0],
  [0x20,0x40,0x41,0x3F,1],[0x7F,8,0x14,0x22,0x41],[0x7F,0x40,0x40,0x40,0x40],
  [0x7F,2,0x0C,2,0x7F],[0x7F,4,8,0x10,0x7F],[0x3E,0x41,0x41,0x41,0x3E],
  [0x7F,9,9,9,6],[0x3E,0x41,0x51,0x21,0x5E],[0x7F,9,0x19,0x29,0x46],
  [0x46,0x49,0x49,0x49,0x31],[1,1,0x7F,1,1],[0x3F,0x40,0x40,0x40,0x3F],
  [0x1F,0x20,0x40,0x20,0x1F],[0x3F,0x40,0x38,0x40,0x3F],[0x63,0x14,8,0x14,0x63],
  [7,8,0x70,8,7],[0x61,0x51,0x49,0x45,0x43],
];

// Black text on white (standard)
function drawChar(ctx, x, y, ch, color) {
  const c = ch.toUpperCase().charCodeAt(0);
  if (c < 32 || c > 90) return;
  const g = F5X7[c-32]; ctx.fillStyle = color || '#000';
  for (let col=0;col<5;col++) for (let row=0;row<7;row++)
    if (g[col]&(1<<row)) ctx.fillRect(x+col, y+row, 1, 1);
}

function drawStr(ctx, str, x, y, color) {
  let px = x;
  for (const ch of str) { drawChar(ctx, px, y, ch, color); px += 6; }
}

function drawStrC(ctx, str, cx, y, color) {
  const w = str.length * 6;
  drawStr(ctx, str, cx - Math.floor(w/2), y, color);
}

// White text on dark background
function drawCharW(ctx, x, y, ch) { drawChar(ctx, x, y, ch, '#fff'); }
function drawStrW(ctx, str, x, y)  { drawStr(ctx, str, x, y, '#fff'); }
function drawStrCW(ctx, str, cx, y) { drawStrC(ctx, str, cx, y, '#fff'); }

// Weekday abbreviation
function getWeekday(date) {
  return ['SUN','MON','TUE','WED','THU','FRI','SAT'][date.getDay()];
}

// Battery icon: 14px wide × 8px tall
function drawBattery(ctx, x, y, pct, white) {
  ctx.fillStyle = white ? '#fff' : '#000';
  ctx.fillRect(x, y, 12, 1); ctx.fillRect(x, y+7, 12, 1);
  ctx.fillRect(x, y, 1, 8);  ctx.fillRect(x+11, y, 1, 8);
  ctx.fillRect(x+12, y+2, 2, 4);
  const fw = Math.max(1, Math.round(pct/100 * 8));
  ctx.fillRect(x+2, y+2, fw, 4);
}

/* ══════════════════════════════════════════════════════════════════════
   PORTRAIT LAYOUT RENDERERS (122×250)
   ══════════════════════════════════════════════════════════════════════ */

// Layout 2 — Banner: dark header (22px) + time + info footer
function renderPortBanner(ctx, h, m, now, showDate, showInfo, info) {
  const CX = 61, wd = getWeekday(now);
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');

  ctx.fillStyle='#000'; ctx.fillRect(0, 0, 122, 22);
  if (showDate) {
    drawStrW(ctx, wd, 6, 8);
    drawStrCW(ctx, ds, CX + 10, 8);
  }
  drawHHMM(ctx, h, m, 30, 20, 76, 5, 1, 12, 8, 6);
  ctx.fillStyle='#000'; ctx.fillRect(4, 112, 114, 1);
  if (showInfo && info) drawStrC(ctx, info.toUpperCase(), CX, 119);
}

// Layout 3 — Compact: date top + divider + time + divider + info rows
function renderPortCompact(ctx, h, m, now, showDate, showInfo, info, sub) {
  const CX = 61, wd = getWeekday(now);
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');
  const mer = h < 12 ? 'AM' : 'PM';

  if (showDate) {
    drawStr(ctx, wd, 4, 5);
    drawStrC(ctx, ds, CX + 10, 5);
  }
  ctx.fillStyle='#000'; ctx.fillRect(4, 15, 114, 1);
  drawHHMM(ctx, h, m, 19, 20, 76, 5, 1, 12, 8, 6);
  drawStr(ctx, mer, 107, 25);
  ctx.fillRect(4, 99, 114, 1);
  if (showInfo && info) drawStrC(ctx, info.toUpperCase(), CX, 106);
  if (showInfo && sub)  drawStrC(ctx, sub.toUpperCase(), CX, 118);
}

/* ══════════════════════════════════════════════════════════════════════
   LANDSCAPE LAYOUT RENDERERS (250×122)
   ══════════════════════════════════════════════════════════════════════ */

// Layout 2 — Info Rail: time left (168px) | sidebar (82px)
function renderLandInfoRail(ctx, h, m, now, showDate, showInfo, info, sub) {
  const CX_L=84, CX_R=209, wd=getWeekday(now);
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');
  const mer = h < 12 ? 'AM' : 'PM';

  // Vertical divider
  ctx.fillStyle='#000'; ctx.fillRect(168, 0, 1, 122);

  // Left: time centered in 168px (startX=39)
  drawHHMM(ctx, h, m, 25, 18, 72, 4, 1, 39, 8, 5);
  if (showDate) {
    drawStrC(ctx, wd + '  ' + ds, CX_L, 108);
  }

  // Sidebar dividers
  ctx.fillRect(169, 48, 81, 1);
  ctx.fillRect(169, 96, 81, 1);

  // Cell 1: LUNAR label + meridiem + info
  drawStr(ctx, 'LUNAR', 173, 8);
  drawStr(ctx, mer, 212, 8);
  if (showInfo && info) drawStrC(ctx, info.toUpperCase(), CX_R, 23);
  if (showInfo && sub)  drawStrC(ctx, sub.toUpperCase(), CX_R, 35);

  // Cell 2: solar term placeholder
  drawStrC(ctx, 'SOLAR TERM', CX_R, 64);

  // Cell 3: battery
  drawBattery(ctx, 196, 105, 60, false);
}

// Layout 3 — Banded: dark header (22px) + centered time + footer
function renderLandBanded(ctx, h, m, now, showDate, showInfo, info, sub) {
  const CX=125, wd=getWeekday(now);
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');
  const mer = h < 12 ? 'AM' : 'PM';

  ctx.fillStyle='#000'; ctx.fillRect(0, 0, 250, 22);
  if (showDate) {
    drawStrW(ctx, ds, 8, 8);
    drawStrW(ctx, wd, 250 - wd.length*6 - 8, 8);
  }
  drawBattery(ctx, 228, 7, 60, true);

  // Time: startX=80, dy=28
  drawHHMM(ctx, h, m, 28, 18, 72, 4, 1, 80, 8, 5);
  drawStr(ctx, mer, 228, 38);
  if (sub) drawStr(ctx, sub.toUpperCase(), 250 - sub.length*6 - 4, 52);

  ctx.fillStyle='#000'; ctx.fillRect(4, 104, 242, 1);
  if (showInfo && info) drawStrC(ctx, info.toUpperCase(), CX, 112);
}

// Layout 4 — Oversized: date tiny + left-aligned time + dark footer (28px)
function renderLandOversized(ctx, h, m, now, showDate, showInfo, info, sub) {
  const wd=getWeekday(now);
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');
  const mer = h < 12 ? 'AM' : 'PM';

  if (showDate) {
    drawStr(ctx, ds, 6, 5);
    if (sub) drawStr(ctx, sub.toUpperCase(), 250 - sub.length*6 - 6, 5);
  }
  ctx.fillStyle='#000'; ctx.fillRect(4, 15, 242, 1);

  // Time: dy=19, left-aligned startX=4
  drawHHMM(ctx, h, m, 19, 18, 72, 4, 1, 4, 8, 5);
  drawStr(ctx, mer, 228, 30);
  drawStr(ctx, wd, 250 - wd.length*6 - 4, 44);

  // Dark footer
  ctx.fillRect(0, 94, 250, 28);
  if (showInfo && info) drawStrCW(ctx, info.toUpperCase(), 125, 105);
}

/* ── Clock face dispatch ── */
function renderClockFace(ctx, now, layout, showDate, showInfo, infoText, subText) {
  const W=DRAW_W(), H=DRAW_H(), CX=Math.floor(W/2);
  const h=now.getHours(), m=now.getMinutes();
  const yr=now.getFullYear(), mo=now.getMonth()+1, d=now.getDate();
  const ds=yr+'-'+String(mo).padStart(2,'0')+'-'+String(d).padStart(2,'0');

  if (!isLandscape()) {
    // Portrait (122×250)
    switch (layout) {
      case 0:
        if (showDate) drawStrC(ctx, ds, CX, 6);
        ctx.fillStyle='#000'; ctx.fillRect(4,18,W-8,1);
        drawHHMM(ctx, h, m, 25, 20, 76, 5, 1, 12, 8, 6);
        ctx.fillStyle='#000'; ctx.fillRect(4,107,W-8,1);
        if (showInfo && infoText) drawStrC(ctx, infoText.toUpperCase(), CX, 113);
        break;
      case 1:
        drawHHMM(ctx, h, m, Math.floor((H-76)/2), 20, 76, 5, 1, 12, 8, 6);
        break;
      case 2:
        renderPortBanner(ctx, h, m, now, showDate, showInfo, infoText);
        break;
      case 3:
        renderPortCompact(ctx, h, m, now, showDate, showInfo, infoText, subText);
        break;
      default:
        drawHHMM(ctx, h, m, Math.floor((H-76)/2), 20, 76, 5, 1, 12, 8, 6);
    }
  } else {
    // Landscape (250×122)
    switch (layout) {
      case 0:
        if (showDate) drawStrC(ctx, ds, CX, 6);
        ctx.fillStyle='#000'; ctx.fillRect(4,18,W-8,1);
        drawHHMM(ctx, h, m, 25, 18, 72, 4, 1, 80, 8, 5);
        ctx.fillStyle='#000'; ctx.fillRect(4,103,W-8,1);
        if (showInfo && infoText) drawStrC(ctx, infoText.toUpperCase(), CX, 110);
        break;
      case 1:
        drawHHMM(ctx, h, m, Math.floor((H-72)/2), 18, 72, 4, 1, 80, 8, 5);
        break;
      case 2:
        renderLandInfoRail(ctx, h, m, now, showDate, showInfo, infoText, subText);
        break;
      case 3:
        renderLandBanded(ctx, h, m, now, showDate, showInfo, infoText, subText);
        break;
      case 4:
        renderLandOversized(ctx, h, m, now, showDate, showInfo, infoText, subText);
        break;
      default:
        drawHHMM(ctx, h, m, Math.floor((H-72)/2), 18, 72, 4, 1, 80, 8, 5);
    }
  }
}

/* ── Render frame ── */
function renderFrame() {
  const W=DRAW_W(), H=DRAW_H();
  const ctx = renderCanvas.getContext('2d');
  ctx.fillStyle = '#fff'; ctx.fillRect(0,0,W,H);

  if (activeTab === 'text') {
    const sz   = parseInt(fontSizeEl.value);
    const bold = boldCheck.checked ? 'bold ' : '';
    const color= textColorEl.value==='white' ? '#fff' : '#000';
    const bg   = textColorEl.value==='white' ? '#000' : '#fff';
    ctx.fillStyle=bg; ctx.fillRect(0,0,W,H);
    ctx.fillStyle=color; ctx.font=`${bold}${sz}px sans-serif`; ctx.textAlign='center';
    const lines=textInput.value.split('\n'), lH=sz*1.3, totalH=lines.length*lH;
    let sy;
    switch(textAlignV.value){
      case'top':    sy=sz+4; break;
      case'bottom': sy=H-totalH+sz-4; break;
      default:      sy=(H-totalH)/2+sz;
    }
    lines.forEach((l,i) => ctx.fillText(l, W/2, sy+i*lH));

  } else if (activeTab === 'image' && uploadedImage) {
    ctx.drawImage(uploadedImage, 0, 0, W, H);
    const id = ctx.getImageData(0,0,W,H);
    const gray = ditherCheck.checked ? ditherGrayscale(id.data,W,H) : (() => {
      const g=new Float32Array(W*H);
      for(let i=0;i<g.length;i++) g[i]=0.299*id.data[i*4]+0.587*id.data[i*4+1]+0.114*id.data[i*4+2];
      return g;
    })();
    for(let i=0;i<W*H;i++){
      const v=gray[i]<128?0:255;
      id.data[i*4]=id.data[i*4+1]=id.data[i*4+2]=v; id.data[i*4+3]=255;
    }
    ctx.putImageData(id,0,0);
    if(invertCheck.checked){
      const d2=ctx.getImageData(0,0,W,H);
      for(let i=0;i<d2.data.length;i+=4) d2.data[i]=d2.data[i+1]=d2.data[i+2]=255-d2.data[i];
      ctx.putImageData(d2,0,0);
    }

  } else if (activeTab === 'clock') {
    renderClockFace(ctx, new Date(),
      parseInt(clockLayout.value), clockShowDate.checked,
      clockShowInfo.checked, clockInfoText.value,
      clockSubText.value);
  }
}

/* ── Canvas → 1-bit bitmap (physical panel 122×250, always 3813 bytes) ── */
function canvasToBitmap() {
  const W=DRAW_W(), H=DRAW_H();
  const ctx = renderCanvas.getContext('2d');
  const data = ctx.getImageData(0,0,W,H).data;
  const buf = new Uint8Array(BUF_SIZE);

  if (!isLandscape()) {
    for (let y=0;y<H;y++) for (let x=0;x<W;x++) {
      if (data[(y*W+x)*4] >= 128) {
        const idx=y*W+x;
        buf[Math.floor(idx/8)] |= (1<<(7-idx%8));
      }
    }
  } else {
    // 90° CW rotation: src(sx,sy) → dest(121-sy, sx)
    for (let sy=0;sy<H;sy++) for (let sx=0;sx<W;sx++) {
      if (data[(sy*W+sx)*4] >= 128) {
        const dx=121-sy, dy=sx;
        const idx=dy*122+dx;
        buf[Math.floor(idx/8)] |= (1<<(7-idx%8));
      }
    }
  }
  return buf;
}

/* ── Preview (scaled) ── */
function renderPreview() {
  renderFrame();
  const pCtx = preview.getContext('2d');
  pCtx.imageSmoothingEnabled = false;
  pCtx.drawImage(renderCanvas, 0,0,DRAW_W(),DRAW_H(), 0,0,preview.width,preview.height);
}

/* ── Base64 ── */
function toBase64(buf) {
  const C='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
  let o='';
  for(let i=0;i<buf.length;i+=3){
    const a=buf[i],b=buf[i+1]??0,c=buf[i+2]??0;
    o+=C[a>>2]; o+=C[((a&3)<<4)|(b>>4)];
    o+=i+1<buf.length?C[((b&15)<<2)|(c>>6)]:'=';
    o+=i+2<buf.length?C[c&63]:'=';
  }
  return o;
}

/* ── Status ── */
function setStatus(state, msg) {
  statusDot.className = 'dot ' + state;
  statusText.textContent = messageEl.textContent = msg;
}

function setProgress(pct) { progressFill.style.width = pct + '%'; }

/* ── Send bitmap (text/image tabs) ── */
sendBtn.addEventListener('click', async () => {
  renderFrame();
  const b64 = toBase64(canvasToBitmap());
  sendBtn.disabled = true;
  progressBar.classList.remove('hidden');
  setProgress(0);
  setStatus('busy', 'Đang gửi...');
  let p=0;
  const t = setInterval(() => { p=Math.min(p+3,90); setProgress(p); }, 200);
  try {
    const res = await fetch('/update', {
      method: 'POST',
      headers: {'Content-Type':'application/json'},
      body: JSON.stringify({bitmap: b64})
    });
    clearInterval(t);
    if (res.ok) {
      setProgress(100);
      setStatus('idle', 'Màn hình đang cập nhật (~3 giây)...');
      setTimeout(() => { progressBar.classList.add('hidden'); setStatus('idle','Hoàn thành!'); }, 3500);
    } else {
      setStatus('error', 'Lỗi: ' + await res.text());
      progressBar.classList.add('hidden');
    }
  } catch {
    clearInterval(t);
    setStatus('error', 'Không kết nối được với thiết bị');
    progressBar.classList.add('hidden');
  }
  sendBtn.disabled = false;
});

/* ── Clock sync & send ── */
async function syncTime() {
  const res = await fetch('/settime', {
    method: 'POST',
    headers: {'Content-Type':'application/json'},
    body: JSON.stringify({unix: Math.floor(Date.now()/1000)})
  });
  if (res.ok) {
    clockSynced = true;
    clockSyncEl.textContent = 'Đã đồng bộ';
    clockSyncEl.classList.add('ok');
  }
}

async function pushClockMode() {
  await fetch('/clockmode', {
    method: 'POST',
    headers: {'Content-Type':'application/json'},
    body: JSON.stringify({
      enabled:   clockModeToggle.checked,
      layout:    parseInt(clockLayout.value),
      rotation:  isLandscape() ? 1 : 0,
      show_date: clockShowDate.checked,
      show_info: clockShowInfo.checked,
      info:      clockInfoText.value.toUpperCase(),
      sub:       clockSubText.value.toUpperCase()
    })
  });
}

clockSendBtn.addEventListener('click', async () => {
  clockSendBtn.disabled = true;
  setStatus('busy', 'Đang đồng bộ giờ & gửi...');
  progressBar.classList.remove('hidden'); setProgress(20);
  try {
    await syncTime();          setProgress(40);
    await pushClockMode();     setProgress(60);
    renderFrame();
    const b64 = toBase64(canvasToBitmap()); setProgress(70);
    const res = await fetch('/update', {
      method: 'POST',
      headers: {'Content-Type':'application/json'},
      body: JSON.stringify({bitmap: b64})
    });
    setProgress(100);
    if (res.ok) {
      setStatus('idle', clockModeToggle.checked
        ? 'Chế độ đồng hồ đang chạy — cập nhật mỗi phút'
        : 'Đã gửi khung đồng hồ');
    } else {
      setStatus('error', 'Lỗi: ' + await res.text());
    }
  } catch {
    setStatus('error', 'Không kết nối được với thiết bị');
  }
  setTimeout(() => progressBar.classList.add('hidden'), 3500);
  clockSendBtn.disabled = false;
});

clockModeToggle.addEventListener('change', async () => {
  if (clockSynced) await pushClockMode();
});

/* ── Live clock ticker ── */
setInterval(() => {
  const n = new Date();
  clockLiveEl.textContent =
    String(n.getHours()).padStart(2,'0')+':'+
    String(n.getMinutes()).padStart(2,'0')+':'+
    String(n.getSeconds()).padStart(2,'0');
  if (activeTab === 'clock') renderPreview();
}, 1000);

/* ── Init ── */
updateClockFieldVis();
updateCanvasSize();
renderPreview();
