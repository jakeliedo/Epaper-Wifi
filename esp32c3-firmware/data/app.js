'use strict';

const EPD_W = 122, EPD_H = 250;
const BUF_SIZE = Math.ceil(EPD_W * EPD_H / 8);  // 3813

/* ── DOM refs ── */
const preview      = document.getElementById('preview');
const renderCanvas = document.getElementById('render-canvas');
const textInput    = document.getElementById('text-input');
const fontSize     = document.getElementById('font-size');
const textAlignV   = document.getElementById('text-align-v');
const textColor    = document.getElementById('text-color');
const boldCheck    = document.getElementById('bold-check');
const imageInput   = document.getElementById('image-input');
const ditherCheck  = document.getElementById('dither-check');
const invertCheck  = document.getElementById('invert-check');
const sendBtn      = document.getElementById('send-btn');
const progressBar  = document.getElementById('progress-bar');
const progressFill = document.getElementById('progress-fill');
const messageEl    = document.getElementById('message');
const statusDot    = document.getElementById('status-dot');
const statusText   = document.getElementById('status-text');

let activeTab = 'text';
let uploadedImage = null;

/* ── Tabs ── */
document.querySelectorAll('.tab').forEach(btn => {
  btn.addEventListener('click', () => {
    document.querySelectorAll('.tab').forEach(b => b.classList.remove('active'));
    document.querySelectorAll('.tab-content').forEach(c => c.classList.remove('active'));
    btn.classList.add('active');
    activeTab = btn.dataset.tab;
    document.getElementById(`tab-${activeTab}`).classList.add('active');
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

/* ── Live preview on any input change ── */
[textInput, fontSize, textAlignV, textColor, boldCheck,
 ditherCheck, invertCheck].forEach(el => {
  el.addEventListener('input', renderPreview);
  el.addEventListener('change', renderPreview);
});

/* ── Floyd-Steinberg dithering ── */
function ditherGrayscale(data, w, h) {
  const gray = new Float32Array(w * h);
  for (let i = 0; i < w * h; i++)
    gray[i] = 0.299 * data[i*4] + 0.587 * data[i*4+1] + 0.114 * data[i*4+2];

  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const idx = y * w + x;
      const old = gray[idx];
      const nv  = old < 128 ? 0 : 255;
      gray[idx] = nv;
      const err = old - nv;
      if (x+1 < w)        gray[idx+1]     += err * 7/16;
      if (y+1 < h) {
        if (x > 0)         gray[idx+w-1]   += err * 3/16;
                           gray[idx+w]     += err * 5/16;
        if (x+1 < w)       gray[idx+w+1]   += err * 1/16;
      }
    }
  }
  return gray;
}

/* ── Render to renderCanvas (122×250) ── */
function renderFrame() {
  const ctx = renderCanvas.getContext('2d');
  ctx.fillStyle = '#ffffff';
  ctx.fillRect(0, 0, EPD_W, EPD_H);

  if (activeTab === 'text') {
    const sz    = parseInt(fontSize.value);
    const bold  = boldCheck.checked ? 'bold ' : '';
    const color = textColor.value === 'white' ? '#ffffff' : '#000000';
    const bg    = textColor.value === 'white' ? '#000000' : '#ffffff';

    ctx.fillStyle = bg;
    ctx.fillRect(0, 0, EPD_W, EPD_H);

    ctx.fillStyle = color;
    ctx.font      = `${bold}${sz}px sans-serif`;
    ctx.textAlign = 'center';

    const lines = textInput.value.split('\n');
    const lineH = sz * 1.3;
    const totalH = lines.length * lineH;
    let startY;
    switch (textAlignV.value) {
      case 'top':    startY = sz + 4; break;
      case 'bottom': startY = EPD_H - totalH + sz - 4; break;
      default:       startY = (EPD_H - totalH) / 2 + sz;
    }
    lines.forEach((line, i) => ctx.fillText(line, EPD_W / 2, startY + i * lineH));

  } else if (activeTab === 'image' && uploadedImage) {
    ctx.drawImage(uploadedImage, 0, 0, EPD_W, EPD_H);

    const imgData = ctx.getImageData(0, 0, EPD_W, EPD_H);
    const gray    = ditherCheck.checked
      ? ditherGrayscale(imgData.data, EPD_W, EPD_H)
      : (() => {
          const g = new Float32Array(EPD_W * EPD_H);
          for (let i = 0; i < g.length; i++)
            g[i] = 0.299*imgData.data[i*4] + 0.587*imgData.data[i*4+1] + 0.114*imgData.data[i*4+2];
          return g;
        })();

    for (let i = 0; i < EPD_W * EPD_H; i++) {
      const v = gray[i] < 128 ? 0 : 255;
      imgData.data[i*4] = imgData.data[i*4+1] = imgData.data[i*4+2] = v;
      imgData.data[i*4+3] = 255;
    }
    ctx.putImageData(imgData, 0, 0);
  }

  /* Invert */
  if (invertCheck.checked) {
    const imgData = ctx.getImageData(0, 0, EPD_W, EPD_H);
    for (let i = 0; i < imgData.data.length; i += 4) {
      imgData.data[i]   ^= 255;
      imgData.data[i+1] ^= 255;
      imgData.data[i+2] ^= 255;
    }
    ctx.putImageData(imgData, 0, 0);
  }
}

/* ── Canvas → 1-bit bitmap (MSB first, 0=black, 1=white) ── */
function canvasToBitmap() {
  const ctx  = renderCanvas.getContext('2d');
  const data = ctx.getImageData(0, 0, EPD_W, EPD_H).data;
  const buf  = new Uint8Array(BUF_SIZE);

  for (let y = 0; y < EPD_H; y++) {
    for (let x = 0; x < EPD_W; x++) {
      const px = data[(y * EPD_W + x) * 4];   /* red channel = grayscale */
      const bit = px >= 128 ? 1 : 0;           /* 1=white, 0=black */
      const byteIdx = Math.floor((y * EPD_W + x) / 8);
      const bitIdx  = 7 - ((y * EPD_W + x) % 8);
      if (bit) buf[byteIdx] |= (1 << bitIdx);
    }
  }
  return buf;
}

/* ── Base64 encode ── */
function toBase64(buf) {
  const chars = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
  let out = '';
  for (let i = 0; i < buf.length; i += 3) {
    const a = buf[i], b = buf[i+1] ?? 0, c = buf[i+2] ?? 0;
    out += chars[a >> 2];
    out += chars[((a & 3) << 4) | (b >> 4)];
    out += i+1 < buf.length ? chars[((b & 15) << 2) | (c >> 6)] : '=';
    out += i+2 < buf.length ? chars[c & 63] : '=';
  }
  return out;
}

/* ── Render preview (scaled up 1.5×) ── */
function renderPreview() {
  renderFrame();
  const pCtx = preview.getContext('2d');
  pCtx.imageSmoothingEnabled = false;
  pCtx.drawImage(renderCanvas, 0, 0, EPD_W, EPD_H,
                               0, 0, preview.width, preview.height);
}

/* ── Send ── */
function setStatus(state, msg) {
  statusDot.className = `dot ${state}`;
  statusText.textContent = msg;
  messageEl.textContent  = msg;
}

sendBtn.addEventListener('click', async () => {
  renderFrame();
  const bitmap = canvasToBitmap();
  const b64    = toBase64(bitmap);

  sendBtn.disabled = true;
  progressBar.classList.remove('hidden');
  progressFill.style.width = '0%';
  setStatus('busy', 'Đang gửi...');

  /* Fake progress while waiting */
  let prog = 0;
  const ticker = setInterval(() => {
    prog = Math.min(prog + 3, 90);
    progressFill.style.width = prog + '%';
  }, 200);

  try {
    const res = await fetch('/update', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ bitmap: b64 })
    });
    clearInterval(ticker);
    if (res.ok) {
      progressFill.style.width = '100%';
      setStatus('idle', 'Màn hình đang cập nhật (~3 giây)...');
      setTimeout(() => {
        progressBar.classList.add('hidden');
        setStatus('idle', 'Hoàn thành!');
      }, 3500);
    } else {
      const txt = await res.text();
      setStatus('error', 'Lỗi: ' + txt);
      progressBar.classList.add('hidden');
    }
  } catch (err) {
    clearInterval(ticker);
    setStatus('error', 'Không kết nối được với thiết bị');
    progressBar.classList.add('hidden');
  }

  sendBtn.disabled = false;
});

/* ── Init ── */
renderPreview();
