'use strict';
(() => {
  const $ = id => document.getElementById(id);
  let state = {app: 'home', popup: false, loading: false, url: ''};
  let toastTimer, slotFrame, pendingUrlFocus = false;
  let overlaySnow = true;
  try { overlaySnow = localStorage.getItem('cronq.overlaySnow') !== '0'; } catch (_) {}
  let snowRaf = 0;
  const snowFlakes = [];
  const snowPuffs = [];
  const SNOW_BINS = 28;
  const snowBank = new Float32Array(SNOW_BINS);
  const snowVel = new Float32Array(SNOW_BINS);
  let snowBox = { w: 360, h: 280, floorY: 280, gradDark: null, gradLight: null };
  function syncOverlaySnow() {
    const on = overlaySnow && (state.appearance || 0) < 2 && !document.hidden;
    document.documentElement.dataset.snow = overlaySnow ? '1' : '0';
    const btn = $('snow-btn');
    if (btn) btn.setAttribute('aria-pressed', overlaySnow ? 'true' : 'false');
    const canvas = $('snow-canvas');
    if (!canvas) return;
    if (!on) {
      if (snowRaf) { cancelAnimationFrame(snowRaf); snowRaf = 0; }
      snowPuffs.length = 0;
      const ctx = canvas.getContext('2d');
      if (ctx) ctx.clearRect(0, 0, canvas.width, canvas.height);
      return;
    }
    const ctx = canvas.getContext('2d');
    if (!ctx) return;
    const resize = () => {
      const r = canvas.getBoundingClientRect();
      const w = Math.max(1, Math.floor(r.width));
      const h = Math.max(1, Math.floor(r.height));
      canvas.width = w;
      canvas.height = h;
      ctx.setTransform(1, 0, 0, 1, 0, 0);
      const nav = document.querySelector('.bottom-nav');
      const navRect = (nav && nav.offsetParent !== null) ? nav.getBoundingClientRect() : null;
      const floorY = navRect ? Math.max(40, navRect.top - r.top) : h;
      const gd = ctx.createLinearGradient(0, floorY - 5, 0, floorY + 2);
      gd.addColorStop(0, 'rgba(241, 247, 255, 0.82)');
      gd.addColorStop(0.7, 'rgba(219, 234, 254, 0.36)');
      gd.addColorStop(1, 'rgba(191, 219, 254, 0)');
      const gl = ctx.createLinearGradient(0, floorY - 5, 0, floorY + 2);
      gl.addColorStop(0, 'rgba(148, 163, 184, 0.5)');
      gl.addColorStop(1, 'rgba(148, 163, 184, 0)');
      snowBox = { w, h, floorY, gradDark: gd, gradLight: gl };
    };
    if (!canvas.dataset.bound) {
      canvas.dataset.bound = '1';
      window.addEventListener('resize', resize);
    }
    if (snowRaf) { resize(); return; }
    resize();
    if (!snowFlakes.length) {
      for (let i = 0; i < 22; i++) {
        snowFlakes.push({
          x: Math.random() * snowBox.w,
          y: Math.random() * Math.max(60, snowBox.floorY - 12),
          r: 0.9 + Math.random() * 1.2,
          vy: 13 + Math.random() * 16,
          vx: (Math.random() - 0.5) * 6,
          phase: Math.random() * Math.PI * 2,
          a: 0.28 + Math.random() * 0.52
        });
      }
    }
    const baseHeight = (u) => 1.8 + Math.sin(u * 10.0) * 0.9 + Math.sin(u * 21.0 + 1.0) * 0.55;
    let last = performance.now();
    let lastDraw = 0;
    const tick = (now) => {
      if (!overlaySnow || (state.appearance || 0) >= 2 || document.hidden) {
        snowRaf = 0;
        snowPuffs.length = 0;
        ctx.clearRect(0, 0, snowBox.w, snowBox.h);
        return;
      }
      if (now - lastDraw < 32) { snowRaf = requestAnimationFrame(tick); return; }
      lastDraw = now;
      const dt = Math.min(0.06, (now - last) / 1000);
      last = now;
      const w = snowBox.w, h = snowBox.h, floorY = snowBox.floorY;
      ctx.clearRect(0, 0, w, h);
      const isLight = !!(state.palette && state.palette.light);
      ctx.fillStyle = isLight ? '#64748b' : '#ffffff';

      for (let i = 0; i < SNOW_BINS; i++) {
        snowVel[i] += (-snowBank[i] * 14 - snowVel[i] * 6) * dt;
        snowBank[i] = Math.max(-1.5, Math.min(3.5, snowBank[i] + snowVel[i] * dt));
      }
      const groundAt = (x) => {
        const u = Math.max(0, Math.min(1, x / Math.max(1, w)));
        const idx = Math.min(SNOW_BINS - 1, Math.round(u * (SNOW_BINS - 1)));
        return floorY - baseHeight(u) - Math.max(0, snowBank[idx]);
      };

      for (let i = 0; i < snowFlakes.length; i++) {
        const f = snowFlakes[i];
        f.phase += dt * 1.1;
        f.x += (f.vx + Math.sin(f.phase) * 5) * dt;
        f.y += f.vy * dt;
        if (f.x > w + 4) f.x = -4;
        else if (f.x < -4) f.x = w + 4;
        const gy = groundAt(f.x);
        if (f.y >= gy) {
          const bin = Math.max(0, Math.min(SNOW_BINS - 1, Math.round((f.x / Math.max(1, w)) * (SNOW_BINS - 1))));
          snowVel[bin] += 5.5;
          if (snowPuffs.length < 36) {
            for (let k = 0; k < 2; k++) {
              snowPuffs.push({ x: f.x, y: gy, vx: (Math.random() - 0.5) * 26, vy: -(10 + Math.random() * 16), r: 0.6 + Math.random() * 0.5, life: 0.3, max: 0.3 });
            }
          }
          f.y = -4 - Math.random() * 12;
          f.x = Math.random() * w;
        }
        ctx.globalAlpha = f.a;
        ctx.beginPath();
        ctx.arc(f.x, f.y, f.r, 0, Math.PI * 2);
        ctx.fill();
      }
      for (let i = snowPuffs.length - 1; i >= 0; i--) {
        const p = snowPuffs[i];
        p.life -= dt;
        if (p.life <= 0) { snowPuffs[i] = snowPuffs[snowPuffs.length - 1]; snowPuffs.pop(); continue; }
        p.vy += 80 * dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        ctx.globalAlpha = 0.7 * (p.life / p.max);
        ctx.beginPath();
        ctx.arc(p.x, p.y, p.r, 0, Math.PI * 2);
        ctx.fill();
      }
      ctx.globalAlpha = 1;
      ctx.fillStyle = (isLight ? snowBox.gradLight : snowBox.gradDark) || 'rgba(226, 238, 255, 0.7)';
      ctx.beginPath();
      ctx.moveTo(0, floorY + 2);
      for (let i = 0; i < SNOW_BINS; i++) {
        const u = i / (SNOW_BINS - 1);
        ctx.lineTo(u * w, floorY - baseHeight(u) - snowBank[i]);
      }
      ctx.lineTo(w, floorY + 2);
      ctx.closePath();
      ctx.fill();
      snowRaf = requestAnimationFrame(tick);
    };
    snowRaf = requestAnimationFrame(tick);
  }
  const host = window.chrome && window.chrome.webview;
  const post = (type, fields = {}) => { if (host) host.postMessage({type, ...fields}); };
  const icon = (element, name) => element.replaceChildren($(name).content.cloneNode(true));
  let typerRevertTimer;
  function setTyperIcon(name) {
    const btn = $('typer');
    if (!btn) return;
    const oldSvg = btn.querySelector('svg');
    const tpl = $(name);
    if (oldSvg && tpl) oldSvg.replaceWith(tpl.content.cloneNode(true));
  }
  function setTyperState(st) {
    clearTimeout(typerRevertTimer);
    if (st === 'typing') setTyperIcon('icon-ghost-typing');
    else if (st === 'done') {
      setTyperIcon('icon-check');
      typerRevertTimer = setTimeout(() => setTyperIcon('icon-typer'), 2000);
    } else if (st === 'failed') {
      setTyperIcon('icon-failed');
      typerRevertTimer = setTimeout(() => setTyperIcon('icon-typer'), 2000);
    } else setTyperIcon('icon-typer');
  }
  function setSnapIcon(name) {
    const btn = $('snap');
    if (!btn) return;
    const oldSvg = btn.querySelector('svg');
    const tpl = $(name);
    if (oldSvg && tpl) oldSvg.replaceWith(tpl.content.cloneNode(true));
  }
  function setSnapState(st) {
    if (st === 'snapping') setSnapIcon('icon-snapping');
    else if (st === 'done') setSnapIcon('icon-check');
    else if (st === 'failed') setSnapIcon('icon-failed');
    else setSnapIcon('icon-camera');
  }
  function slot() {
    cancelAnimationFrame(slotFrame);
    slotFrame = requestAnimationFrame(() => {
      const target = state.popup ? $('popup-slot') : $(state.app)?.querySelector('.content-slot');
      if (!target) return;
      const r = target.getBoundingClientRect(), d = window.devicePixelRatio;
      // DECISION: reserve the toast row while visible; windowed content otherwise covers HTML.
      const bottom = $('toast').classList.contains('visible') ? Math.min(r.bottom, $('toast').getBoundingClientRect().top - 6) : r.bottom;
      post('slot', {app: state.app, popup: state.popup, x: Math.round(r.x*d), y: Math.round(r.y*d), w: Math.round(r.width*d), h: Math.max(0,Math.round((bottom-r.top)*d))});
    });
  }
  function apply(next) {
    const old = state;
    state = next;
    if (state.palette) {
      const root = document.documentElement;
      root.dataset.appearance = String(state.appearance >= 2 ? 2 : state.appearance);
      root.style.colorScheme = state.palette.light ? 'light' : 'dark';
      for (const key of ['background','surface','raised','text','muted','border']) {
        root.style.setProperty(`--theme-${key}`, state.palette[key]);
      }
      root.style.opacity = state.appearance >= 2 && state.opacity != null ? String(state.opacity) : '';
      const name = ['Dark','Light','Camo Light','Camo Dark'][state.appearance] || 'Dark';
      $('appearance').textContent = name;
      // No `title` tooltips anywhere: they are native windows that screen-capture exclusion cannot hide.
      $('appearance').setAttribute('aria-label', `Appearance: ${name}. Alt+X or Alt+Shift+C toggles transparent mode; Alt+T switches text color`);
    }
    for (const app of ['home','browser','chatgpt','claude','gemini','localai','live','ghost']) $(app).hidden = app !== state.app;
    $('mode').className = `nav-pill ${state.mode === 'exclusive' ? 'pill-excl' : 'pill-mirror'}`;
    $('mode').setAttribute('aria-label', state.mode === 'exclusive' ? 'Exclusive' : 'Mirror');
    $('ghost-pill').className = `nav-pill ${state.ghost ? 'pill-ghost' : 'pill-solid'}`;
    $('ghost-pill').setAttribute('aria-label', state.ghost ? 'Ghost' : 'Solid');
    $('grab').hidden = state.grab !== 'failed';
    $('back').disabled = state.app === 'home';
    for (const b of document.querySelectorAll('.bottom-nav [data-app]')) b.classList.toggle('nav-selected', b.dataset.app === state.app);
    // Do not overwrite an address that is being edited on unrelated state updates.
    if (old.url !== state.url) $('url').value = state.url;
    $('progress').hidden = !state.loading;
    $('progress').firstElementChild.style.width = `${Math.max(0,Math.min(1,state.progress))*100}%`;
    icon($('reload'), state.loading ? 'icon-stop' : 'icon-reload');
    $('reload').setAttribute('aria-label', state.loading ? 'Stop loading' : 'Reload page');
    $('popup').hidden = !state.popup;
    if (pendingUrlFocus && state.app === 'browser') { pendingUrlFocus = false; $('url').focus(); }
    syncOverlaySnow();
    slot();
  }
  function toast(text) {
    clearTimeout(toastTimer);
    $('toast').firstElementChild.textContent = text;
    $('toast').classList.add('visible');
    slot();
    toastTimer = setTimeout(() => { $('toast').classList.remove('visible'); slot(); }, 2200);
  }
  if (host) host.addEventListener('message', e => {
    const m = e.data;
    if (!m || typeof m !== 'object') return;
    if (m.type === 'state') apply(m);
    else if (m.type === 'toast') toast(m.text);
    else if (m.type === 'reset-editor') { $('editor').value = ''; $('url').value = ''; updateEditor(); }
    else if (m.type === 'snap-state') setSnapState(m.state);
    else if (m.type === 'localai-reply') handleLocalAiReply(m);
    else if (m.type === 'ghost-status') {
      $('ghost-status').textContent = m.text || 'Ready';
      if (m.eta) {
        $('eta').textContent = m.eta;
        $('eta').hidden = false;
      } else {
        $('eta').hidden = true;
      }
      if (m.button) $('start').textContent = m.button;
      setTyperState(m.state);
    } else if (m.type === 'ghost-settings') {
      $('human').checked = m.human;
      $('safe').checked = m.safe;
      $('human-options').hidden = !m.human;
      const eng = (m.engine !== undefined) ? Number(m.engine) : 0;
      for (const b of document.querySelectorAll('.engine-btn')) b.setAttribute('aria-checked', String(Number(b.dataset.engine) === eng));
      for (const b of document.querySelectorAll('[data-speed]')) b.setAttribute('aria-checked',String(Number(b.dataset.speed)===m.speed));
    } else if (m.type === 'set-text') {
      $('editor').value = m.value || '';
      updateEditor();
    }
  });
  for (const b of document.querySelectorAll('[data-app]')) {
    b.setAttribute('aria-label', b.textContent.trim());
    b.addEventListener('click', () => post('nav', {app: b.dataset.app}));
  }
  $('appearance').addEventListener('click', () => post('appearance', {mode: ((state.appearance || 0) + 1) % 4}));
  if ($('snow-btn')) $('snow-btn').addEventListener('click', () => {
    overlaySnow = !overlaySnow;
    try { localStorage.setItem('cronq.overlaySnow', overlaySnow ? '1' : '0'); } catch (_) {}
    syncOverlaySnow();
  });
  document.addEventListener('visibilitychange', syncOverlaySnow);
  syncOverlaySnow();
  for (const b of document.querySelectorAll('[data-action]')) b.addEventListener('click', () => post(b.dataset.action));
  for (const b of document.querySelectorAll('[data-pill]')) b.addEventListener('click', () => post('pill', {which: b.dataset.pill}));
  for (const b of document.querySelectorAll('[data-window]')) b.addEventListener('click', () => post('window', {action: b.dataset.window}));
  $('home-search').addEventListener('click', () => { pendingUrlFocus = true; post('search-home'); });
  $('url-form').addEventListener('submit', e => { e.preventDefault(); post('url', {value: $('url').value}); });
  $('url').addEventListener('focusin', () => post('focus', {where: 'url'}));
  $('url').addEventListener('focusout', () => post('focus', {where: 'page'}));
  $('reload').addEventListener('click', () => post(state.loading ? 'stop' : 'reload'));
  $('popup-close').addEventListener('click', () => post('popup-close'));
  $('handle').addEventListener('mousedown', e => { if (e.button === 0) { e.preventDefault(); post('drag', {kind:'move'}); } });
  $('handle').addEventListener('dblclick', () => post('dblclick-handle'));
  for (const edge of document.querySelectorAll('[data-edges]')) edge.addEventListener('mousedown', e => {
    if (e.button === 0) {e.preventDefault(); post('drag', {kind:'resize', edges:Number(edge.dataset.edges)});}
  });
  function updateEditor() {
    const text = $('editor').value, lines = text.split('\n').length;
    $('count').textContent = `${Array.from(text).length} chars · ${lines} line${lines === 1 ? '' : 's'}`;
    $('editor').style.height = '72px';
    $('editor').style.height = `${Math.min(180, Math.max(72, $('editor').scrollHeight+2))}px`;
  }
  let ghostTextTimer;
  function onEditorInput() {
    updateEditor();
    clearTimeout(ghostTextTimer);
    ghostTextTimer = setTimeout(() => {
      post('ghost-text', {value: $('editor').value});
    }, 100);
  }
  $('editor').addEventListener('input', onEditorInput);

  function sendGhostSettings() {
    let engine = 0;
    for (const b of document.querySelectorAll('.engine-btn')) {
      if (b.getAttribute('aria-checked') === 'true') {
        engine = Number(b.dataset.engine);
        break;
      }
    }
    const human = (engine === 1) ? false : $('human').checked;
    const safe = $('safe').checked;
    let speed = 0;
    for (const b of document.querySelectorAll('[data-speed]')) {
      if (b.getAttribute('aria-checked') === 'true') {
        speed = Number(b.dataset.speed);
        break;
      }
    }
    post('ghost-settings', {human, speed, safe, engine});
  }
  for (const b of document.querySelectorAll('.engine-btn')) {
    b.addEventListener('click', () => {
      for (const btn of document.querySelectorAll('.engine-btn')) btn.setAttribute('aria-checked', String(btn === b));
      const eng = Number(b.dataset.engine);
      if (eng === 1) { // ForcePaste Instant
        $('human').checked = false;
        $('human-options').hidden = true;
      } else if (eng === 0 || eng === 2) {
        $('human').checked = true;
        $('human-options').hidden = false;
      }
      sendGhostSettings();
    });
  }
  $('human').addEventListener('change', () => {
    $('human-options').hidden = !$('human').checked;
    sendGhostSettings();
  });
  $('safe').addEventListener('change', sendGhostSettings);
  for (const b of document.querySelectorAll('[data-speed]')) {
    b.addEventListener('click', () => {
      for (const mode of document.querySelectorAll('[data-speed]')) mode.setAttribute('aria-checked', String(mode === b));
      sendGhostSettings();
    });
  }
  $('start').addEventListener('click', () => { clearTimeout(ghostTextTimer); post('ghost-text',{value:$('editor').value}); post('ghost-start'); });
  new ResizeObserver(slot).observe($('viewport'));
  window.addEventListener('resize', slot);
  
  // Local AI Chat Logic
  const localMessages = $('local-messages');
  const localInput = $('local-input');
  const localSend = $('local-send');
  let localChatHistory = [];
  let isLocalGenerating = false;

  function appendLocalMessage(role, text) {
    if (!localMessages) return null;
    const msgDiv = document.createElement('div');
    msgDiv.className = `local-msg local-msg-${role}`;
    msgDiv.textContent = text;
    localMessages.appendChild(msgDiv);
    localMessages.scrollTop = localMessages.scrollHeight;
    return msgDiv;
  }

  let currentAssistantMsgDiv = null;

  function sendLocalChat() {
    if (!localInput || isLocalGenerating) return;
    const query = localInput.value.trim();
    if (!query) return;
    localInput.value = '';
    appendLocalMessage('user', query);
    
    isLocalGenerating = true;
    localSend.disabled = true;
    currentAssistantMsgDiv = appendLocalMessage('assistant', 'Thinking...');
    post('localai-query', {prompt: query});
  }

  function handleLocalAiReply(message) {
    let text = message.error;
    if (!text) {
      try {
        const answer = JSON.parse(message.response)?.choices?.[0]?.message?.content;
        if (typeof answer === 'string' && answer.trim()) text = answer;
      } catch {}
      if (!text) text = 'Local AI returned no readable answer.';
    }
    if (currentAssistantMsgDiv) {
      currentAssistantMsgDiv.textContent = text;
      localMessages.scrollTop = localMessages.scrollHeight;
    }
    isLocalGenerating = false;
    if (localSend) localSend.disabled = false;
    if (localInput) localInput.focus();
  }

  if (localSend) localSend.addEventListener('click', sendLocalChat);
  if (localInput) localInput.addEventListener('keydown', e => {
    if (e.key === 'Enter' && !e.shiftKey) {
      e.preventDefault();
      sendLocalChat();
    }
  });

  post('ready');
})();

// ---- CRONQ Live UI (ParakeetAI Layout) ----
(() => {
  const sendLive = (type, data) => {
    if (window.chrome && window.chrome.webview) {
      window.chrome.webview.postMessage(Object.assign({ type }, data || {}));
    }
  };
  const startBtn = document.getElementById('live-start');
  const pauseBtn = document.getElementById('live-pause');
  const stopBtn = document.getElementById('live-stop');
  const clearBtn = document.getElementById('live-clear');
  const answerNowBtn = document.getElementById('live-answer-now');
  const keysBtn = document.getElementById('live-keys-btn');
  const keysPanel = document.getElementById('live-keys-panel');
  const keysSave = document.getElementById('live-keys-save');
  const dgInput = document.getElementById('live-dg-key');
  const gmInput = document.getElementById('live-gm-key');
  const dot = document.getElementById('live-dot');
  const badge = document.getElementById('live-badge');
  const timerEl = document.getElementById('live-timer');
  const tList = document.getElementById('live-transcript-list');
  const interimEl = document.getElementById('live-interim');
  const ansView = document.getElementById('live-answer-view');
  const prevBtn = document.getElementById('live-prev');
  const nextBtn = document.getElementById('live-next');
  const copyAnsBtn = document.getElementById('live-copy-ans');
  const clearAnsBtn = document.getElementById('live-clear-ans');
  const errBtn = document.getElementById('live-err-btn');
  let lastLiveError = 'No error recorded yet.';
  const inputEl = document.getElementById('live-input');
  const sendBtn = document.getElementById('live-send');

  let qaList = [];
  let qaIndex = -1;
  let lastFinalText = '';
  let timerId = null;
  let seconds = 0;

  const nowTime = () => {
    const d = new Date();
    return String(d.getHours()).padStart(2, '0') + ':' + String(d.getMinutes()).padStart(2, '0');
  };

  const updateTimer = () => {
    const m = String(Math.floor(seconds / 60)).padStart(2, '0');
    const s = String(seconds % 60).padStart(2, '0');
    if (timerEl) timerEl.textContent = m + ':' + s;
  };

  const renderAnswer = () => {
    if (!ansView) return;
    if (qaIndex < 0 || qaIndex >= qaList.length) {
      ansView.innerHTML = '<div class="pk-empty">AI answers will stream here automatically when a question is detected.</div>';
      if (prevBtn) prevBtn.disabled = true;
      if (nextBtn) nextBtn.disabled = true;
      return;
    }
    const item = qaList[qaIndex];
    ansView.innerHTML = '';
    const qDiv = document.createElement('div');
    qDiv.className = 'pk-q';
    qDiv.textContent = '💬 Question: ' + item.q;
    const aDiv = document.createElement('div');
    aDiv.className = 'pk-a';
    aDiv.textContent = '⭐ Answer: ' + item.a;
    const mDiv = document.createElement('div');
    mDiv.className = 'pk-a-meta';
    mDiv.textContent = 'Answer (' + (qaIndex + 1) + '/' + qaList.length + ') · ' + item.time;
    ansView.appendChild(qDiv);
    ansView.appendChild(aDiv);
    ansView.appendChild(mDiv);
    ansView.scrollTop = ansView.scrollHeight;
    if (prevBtn) prevBtn.disabled = qaIndex <= 0;
    if (nextBtn) nextBtn.disabled = qaIndex >= qaList.length - 1;
  };

  if (startBtn) startBtn.onclick = () => sendLive('live-start');
  if (pauseBtn) pauseBtn.onclick = () => sendLive('live-pause');
  if (stopBtn) stopBtn.onclick = () => sendLive('live-stop');
  if (prevBtn) prevBtn.onclick = () => { if (qaIndex > 0) { qaIndex--; renderAnswer(); } };
  if (nextBtn) nextBtn.onclick = () => { if (qaIndex < qaList.length - 1) { qaIndex++; renderAnswer(); } };
  if (errBtn) errBtn.onclick = () => {
    if (ansView) {
      const details = document.createElement('div');
      details.className = 'pk-a';
      details.textContent = lastLiveError;
      ansView.replaceChildren(details);
    }
    if (navigator.clipboard) navigator.clipboard.writeText(lastLiveError);
  };
  if (clearAnsBtn) clearAnsBtn.onclick = () => { sendLive('live-clear'); qaList = []; qaIndex = -1; renderAnswer(); };
  if (copyAnsBtn) copyAnsBtn.onclick = () => {
    if (qaIndex >= 0 && qaList[qaIndex] && navigator.clipboard) {
      navigator.clipboard.writeText(qaList[qaIndex].a);
    }
  };
  if (keysBtn && keysPanel) keysBtn.onclick = () => { keysPanel.hidden = !keysPanel.hidden; };
  if (keysSave) keysSave.onclick = () => {
    sendLive('live-save-keys', { deepgram: dgInput ? dgInput.value.trim() : '', gemini: gmInput ? gmInput.value.trim() : '' });
    if (keysPanel) keysPanel.hidden = true;
  };
  if (answerNowBtn) answerNowBtn.onclick = () => {
    const txt = (lastFinalText || (interimEl && interimEl.textContent) || '').trim();
    if (txt) sendLive('live-ask', { text: txt });
  };
  if (clearBtn) clearBtn.onclick = () => {
    sendLive('live-clear');
    qaList = []; qaIndex = -1; lastFinalText = '';
    if (tList) tList.innerHTML = '<div class="pk-empty">Cleared.</div>';
    if (interimEl) { interimEl.textContent = ''; interimEl.hidden = true; }
    renderAnswer();
  };
  const submitManual = () => {
    const q = (inputEl && inputEl.value || '').trim();
    if (!q) return;
    inputEl.value = '';
    sendLive('live-ask', { text: q });
  };
  if (sendBtn) sendBtn.onclick = submitManual;
  if (inputEl) inputEl.onkeydown = (e) => { if (e.key === 'Enter') submitManual(); };

  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener('message', (ev) => {
      const msg = typeof ev.data === 'string' ? JSON.parse(ev.data) : ev.data;
      if (!msg || !msg.type) return;
      if (msg.type === 'live-state' && badge) {
        if (dot) dot.className = 'live-dot ' + msg.state;
        badge.textContent = msg.state === 'listening' ? 'Listening' : (msg.state === 'paused' ? 'Paused' : 'Ready');
        if (timerEl) timerEl.className = 'pk-timer-pill' + (msg.state === 'listening' ? ' active' : '');
        if (startBtn) startBtn.disabled = msg.state === 'listening';
        if (pauseBtn) pauseBtn.disabled = msg.state !== 'listening';
        if (stopBtn) stopBtn.disabled = msg.state === 'idle';
        if (msg.state === 'listening' && !timerId) {
          timerId = setInterval(() => { seconds++; updateTimer(); }, 1000);
        } else if (msg.state !== 'listening' && timerId) {
          clearInterval(timerId); timerId = null;
          if (msg.state === 'idle') { seconds = 0; updateTimer(); }
        }
      } else if (msg.type === 'live-transcript') {
        if (msg.final) {
          lastFinalText = msg.text;
          if (interimEl) { interimEl.textContent = ''; interimEl.hidden = true; }
          if (tList) {
            if (tList.querySelector('.pk-empty')) tList.innerHTML = '';
            const row = document.createElement('div');
            row.className = 'pk-t-item';
            row.textContent = msg.text;
            const meta = document.createElement('div');
            meta.className = 'pk-t-meta';
            meta.textContent = 'Live · ' + nowTime();
            row.appendChild(meta);
            tList.appendChild(row);
            tList.scrollTop = tList.scrollHeight;
          }
        } else if (interimEl) {
          interimEl.textContent = msg.text;
          interimEl.hidden = !msg.text;
        }
      } else if (msg.type === 'live-answer-start') {
        qaList.push({ id: msg.answerId, q: msg.question, a: '', time: nowTime() });
        qaIndex = qaList.length - 1;
        renderAnswer();
      } else if (msg.type === 'live-answer-delta') {
        const answer = qaList.find(item => item.id === msg.answerId);
        if (answer) {
          answer.a += msg.delta;
          if (answer === qaList[qaIndex]) renderAnswer();
        }
      } else if (msg.type === 'live-error' && ansView) {
        lastLiveError = msg.error || 'Live could not retrieve an answer.';
        const err = document.createElement('div');
        err.style.color = '#fca5a5';
        err.style.marginTop = '6px';
        err.textContent = lastLiveError;
        ansView.appendChild(err);
      }
    });
  }
})();

(() => {
  const sendApp = (type) => {
    if (window.chrome && window.chrome.webview) window.chrome.webview.postMessage({ type });
  };
  const cBtn = document.getElementById('btn-cicada');
  const clBtn = document.getElementById('btn-cicadalive');
  if (cBtn) cBtn.onclick = () => sendApp('launch-cicada');
  if (clBtn) clBtn.onclick = () => sendApp('launch-cicadalive');
})();

(() => {
  const pkBtn = document.getElementById('btn-pikabaka');
  if (pkBtn && window.chrome && window.chrome.webview) {
    pkBtn.onclick = () => window.chrome.webview.postMessage({ type: 'url', value: 'http://localhost:5180/' });
  }
})();

