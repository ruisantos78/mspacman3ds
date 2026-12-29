/* Ms Pac-Man 3DS — WebAssembly frontend (Keyboard + Mobile 4-Way D-Pad + Xbox Gamepad) */
(() => {
  const STORE_KEY = 'mspacman3ds_web_settings_v1';

  const FRUIT_EN = ['CHERRY', 'STRAWBERRY', 'ORANGE', 'APPLE'];
  const FRUIT_PT = ['CEREJA', 'MORANGO', 'LARANJA', 'MACA'];

  const I18N = {
    en: {
      'hud.score': 'SCORE',
      'hud.record': 'RECORD',
      'hud.level': 'LEVEL',
      'hud.dots': 'DOTS',
      'hud.lives': 'LIVES',
      'hud.power': 'POWER!',
      'menu.subtitle': 'UNIFIED C++17 / WEBASSEMBLY EDITION',
      'menu.highScore': 'HIGH SCORE:',
      'menu.rulesTitle': 'CAMERA-RELATIVE STEERING (KEYBOARD / MOBILE / XBOX)',
      'menu.moveK': 'FORWARD / REVERSE:',
      'menu.moveV': 'W/S, ↑/↓, D-Pad / Left Stick',
      'menu.turnK': 'TURN 90°:',
      'menu.turnV': 'A/D, ←/→ (buffered at intersections)',
      'menu.goalK': 'GOAL:',
      'menu.goalV': 'Eat every dot! Power pellets scare ghosts',
      'menu.extraK': 'EXTRA:',
      'menu.extraV': 'M/Y Map | P/Esc Pause | L Mute | Start/Select',
      'menu.start': 'START GAME',
      'menu.options': 'OPTIONS',
      'menu.optionsTitle': 'OPTIONS',
      'menu.back': 'BACK',
      'pause.title': 'PAUSED',
      'pause.resume': 'RESUME',
      'pause.restart': 'RESTART',
      'over.title': 'GAME OVER',
      'over.newRecord': '* NEW HIGH SCORE! *',
      'over.score': 'SCORE:',
      'over.level': 'LEVEL:',
      'over.highScore': 'RECORD:',
      'over.retry': 'PLAY AGAIN',
      'over.menu': 'MAIN MENU',
      'phase.ready': 'READY!',
      'phase.dying': 'CAUGHT!',
      'phase.clear': 'LEVEL CLEAR!',
      'popup.ghost': 'GHOST'
    },
    pt: {
      'hud.score': 'PONTOS',
      'hud.record': 'RECORDE',
      'hud.level': 'FASE',
      'hud.dots': 'BOLINHAS',
      'hud.lives': 'VIDAS',
      'hud.power': 'PODER!',
      'menu.subtitle': 'EDICAO UNIFICADA C++17 / WEBASSEMBLY',
      'menu.highScore': 'RECORDE:',
      'menu.rulesTitle': 'DIRECAO RELATIVA A CAMERA (TECLADO / MOBILE / XBOX)',
      'menu.moveK': 'FRENTE / RE:',
      'menu.moveV': 'W/S, ↑/↓, D-Pad / Analogico',
      'menu.turnK': 'VIRAR 90°:',
      'menu.turnV': 'A/D, ←/→ (bufferizado nas esquinas)',
      'menu.goalK': 'OBJETIVO:',
      'menu.goalV': 'Coma todos os pontos! Power assusta fantasmas',
      'menu.extraK': 'EXTRAS:',
      'menu.extraV': 'M/Y Mapa | P/Esc Pausa | L Som | Start/Select',
      'menu.start': 'INICIAR JOGO',
      'menu.options': 'OPCOES',
      'menu.optionsTitle': 'OPCOES',
      'menu.back': 'VOLTAR',
      'pause.title': 'PAUSADO',
      'pause.resume': 'CONTINUAR',
      'pause.restart': 'RECOMECAR',
      'over.title': 'FIM DE JOGO',
      'over.newRecord': '* NOVO RECORDE! *',
      'over.score': 'PONTOS:',
      'over.level': 'FASE:',
      'over.highScore': 'RECORDE:',
      'over.retry': 'JOGAR DE NOVO',
      'over.menu': 'MENU PRINCIPAL',
      'phase.ready': 'PREPARAR!',
      'phase.dying': 'PEGA!',
      'phase.clear': 'FASE LIMPA!',
      'popup.ghost': 'FANTASMA'
    }
  };

  function detectMobile() {
    return navigator.userAgentData?.mobile === true ||
      /Android|iPhone|iPad|iPod|Windows Phone|webOS|BlackBerry|Opera Mini/i.test(navigator.userAgent) ||
      (navigator.maxTouchPoints > 0 && window.matchMedia('(pointer: coarse)').matches);
  }

  function loadSettings() {
    try {
      const raw = JSON.parse(localStorage.getItem(STORE_KEY) || '{}');
      return {
        lang: raw.lang === 'pt' ? 'pt' : 'en',
        sound: raw.sound !== false,
        minimap: raw.minimap !== false,
        headBob: raw.headBob !== false,
        crt: raw.crt !== false,
        touch: typeof raw.touch === 'boolean' ? raw.touch : detectMobile(),
        highScore: Number.isFinite(raw.highScore) ? Math.max(0, raw.highScore | 0) : 0
      };
    } catch {
      return { lang: 'en', sound: true, minimap: true, headBob: true, crt: true, touch: detectMobile(), highScore: 0 };
    }
  }

  const prefs = loadSettings();
  function saveSettings() {
    try { localStorage.setItem(STORE_KEY, JSON.stringify(prefs)); } catch {}
  }

  const canvas = document.getElementById('webgl-canvas');
  const mapCanvas = document.getElementById('minimap-canvas');
  const mapCtx = mapCanvas.getContext('2d');
  const crtOverlay = document.getElementById('crt-overlay');
  const deathFade = document.getElementById('death-fade');
  const mobileControls = document.getElementById('mobile-controls');

  const startOverlay = document.getElementById('start-overlay');
  const menuMain = document.getElementById('menu-main');
  const menuOptions = document.getElementById('menu-options');
  const pauseOverlay = document.getElementById('pause-overlay');
  const gameoverOverlay = document.getElementById('gameover-overlay');

  const elScore = document.getElementById('score-display');
  const elRecord = document.getElementById('record-display');
  const elLevel = document.getElementById('level-display');
  const elDots = document.getElementById('dots-display');
  const elLives = document.getElementById('lives-display');
  const elHighScore = document.getElementById('highscore-display');
  const elFrightPrompt = document.getElementById('fright-prompt');
  const elFrightLabel = document.getElementById('fright-label');
  const elFrightBar = document.getElementById('fright-bar');
  const elBonusPopup = document.getElementById('bonus-popup');
  const elPhaseBanner = document.getElementById('phase-banner');

  let uiMode = 'menu'; // 'menu' | 'options' | 'playing' | 'paused' | 'gameover'
  let optionsFromPause = false;
  let focusIndex = 0;

  const input = {
    kbUp: false, kbDown: false, kbLeft: false, kbRight: false,
    touchUp: false, touchDown: false, touchLeft: false, touchRight: false,
    padUp: false, padDown: false, padLeft: false, padRight: false,
    padAxisX: 0.0, padAxisY: 0.0
  };
  const padPrev = { act: false, back: false, pause: false, map: false, navUp: false, navDn: false };

  function fmt6(n) { return String(Math.max(0, n | 0)).padStart(6, '0'); }

  function applyTexts() {
    const dict = I18N[prefs.lang] || I18N.en;
    document.documentElement.lang = prefs.lang === 'pt' ? 'pt-BR' : 'en';
    document.querySelectorAll('[data-i18n]').forEach((el) => {
      const k = el.getAttribute('data-i18n');
      if (dict[k]) el.textContent = dict[k];
    });
    const pt = prefs.lang === 'pt';
    document.getElementById('btn-lang').textContent = pt ? 'IDIOMA: PORTUGUES' : 'LANGUAGE: ENGLISH';
    document.getElementById('btn-sound').textContent = prefs.sound
      ? (pt ? 'SOM: LIGADO' : 'SOUND: ON') : (pt ? 'SOM: DESLIGADO' : 'SOUND: OFF');
    document.getElementById('btn-minimap').textContent = prefs.minimap
      ? (pt ? 'MINIMAPA: LIGADO' : 'MINIMAP: ON') : (pt ? 'MINIMAPA: DESLIGADO' : 'MINIMAP: OFF');
    document.getElementById('btn-headbob').textContent = prefs.headBob
      ? (pt ? 'BALANCO CAMERA: LIGADO' : 'CAMERA BOB: ON') : (pt ? 'BALANCO CAMERA: DESLIGADO' : 'CAMERA BOB: OFF');
    document.getElementById('btn-crt').textContent = prefs.crt ? 'CRT: ON' : 'CRT: OFF';
    document.getElementById('btn-touch-toggle').textContent = prefs.touch ? 'TOUCH: ON' : 'TOUCH: OFF';
    document.getElementById('btn-fullscreen').textContent = document.fullscreenElement
      ? (pt ? 'TELA CHEIA: ON' : 'FULLSCREEN: ON') : (pt ? 'TELA CHEIA: OFF' : 'FULLSCREEN: OFF');
    crtOverlay.classList.toggle('crt-off', !prefs.crt);
    mobileControls.classList.toggle('touch-visible', prefs.touch);
    document.body.classList.toggle('minimap-on', prefs.minimap);
    elHighScore.textContent = fmt6(prefs.highScore);
    elRecord.textContent = fmt6(prefs.highScore);
  }

  function activeMenuButtons() {
    if (uiMode === 'menu') return [...menuMain.querySelectorAll('.menu-item')];
    if (uiMode === 'options') return [...menuOptions.querySelectorAll('.opt-item')];
    if (uiMode === 'paused') return [...pauseOverlay.querySelectorAll('.pause-item')];
    if (uiMode === 'gameover') return [...gameoverOverlay.querySelectorAll('.over-item')];
    return [];
  }

  function updateMenuFocus() {
    document.querySelectorAll('.menu-focus').forEach((el) => el.classList.remove('menu-focus'));
    const btns = activeMenuButtons();
    if (btns.length === 0) return;
    focusIndex = ((focusIndex % btns.length) + btns.length) % btns.length;
    btns[focusIndex].classList.add('menu-focus');
  }

  function setUiMode(mode) {
    uiMode = mode;
    focusIndex = 0;
    document.body.classList.toggle('playing', mode === 'playing');
    startOverlay.classList.toggle('hidden', mode !== 'menu' && mode !== 'options');
    menuMain.classList.toggle('hidden', mode !== 'menu');
    menuOptions.classList.toggle('hidden', mode !== 'options');
    pauseOverlay.classList.toggle('hidden', mode !== 'paused');
    gameoverOverlay.classList.toggle('hidden', mode !== 'gameover');
    if (mode !== 'playing') elPhaseBanner.classList.add('hidden');
    updateMenuFocus();
  }

  const GHOST_COLORS = ['#ff2828', '#ffa9d2', '#28dcff', '#ffa028'];

  function drawMinimap(hud) {
    if (!prefs.minimap || uiMode !== 'playing' || !hud.grid) return;
    const W = mapCanvas.width;
    const H = mapCanvas.height;
    const ctx = mapCtx;
    const mw = hud.mazeW;
    const mh = hud.mazeH;
    const cell = hud.cell || 3.0;
    const cw = W / mw;
    const ch = H / mh;

    ctx.fillStyle = '#04040e';
    ctx.fillRect(0, 0, W, H);

    const powerOn = Math.sin(hud.time * 6.0) > -0.2;
    const grid = hud.grid;
    for (let r = 0; r < mh; r++) {
      const rowOff = r * mw;
      for (let c = 0; c < mw; c++) {
        const tile = grid[rowOff + c];
        const px = c * cw;
        const py = r * ch;
        if (tile === '#') {
          ctx.fillStyle = '#f08273';
          ctx.fillRect(px, py, cw + 0.3, ch + 0.3);
        } else if (tile === '-') {
          ctx.fillStyle = '#ff8cbe';
          ctx.fillRect(px, py + ch * 0.35, cw, ch * 0.3);
        } else if (tile === '.') {
          ctx.fillStyle = '#ffe182';
          ctx.fillRect(px + cw * 0.32, py + ch * 0.32, cw * 0.36, ch * 0.36);
        } else if (tile === 'o' && powerOn) {
          ctx.fillStyle = '#ffc81e';
          ctx.fillRect(px + cw * 0.16, py + ch * 0.16, cw * 0.68, ch * 0.68);
        }
      }
    }

    // Bonus fruit
    if (hud.fruitActive) {
      const fx = (hud.fruitX / cell) * cw;
      const fy = (hud.fruitZ / cell) * ch;
      ctx.fillStyle = '#ff2846';
      ctx.fillRect(fx - 3.5, fy - 3.5, 7, 7);
    }

    // Ghosts
    const frightened = hud.frightTimer > 0.0;
    const flashWhite = frightened && hud.frightTimer < 2.0 && Math.sin(hud.time * 12.0) > 0.0;
    for (const g of hud.ghosts) {
      const gx = (g.x / cell) * cw;
      const gy = (g.z / cell) * ch;
      let col = GHOST_COLORS[g.id & 3];
      if (g.st === 2 || g.st === 5) col = '#ffffff';
      else if (frightened && g.st === 0) col = flashWhite ? '#f0f5ff' : '#323cff';
      ctx.fillStyle = col;
      ctx.fillRect(gx - 3, gy - 3, 6, 6);
    }

    // Ms Pac-Man + facing tick
    const px = (hud.px / cell) * cw;
    const py = (hud.pz / cell) * ch;
    ctx.fillStyle = '#ffd700';
    ctx.fillRect(px - 3.5, py - 3.5, 7, 7);
    const fx = -Math.sin(hud.camYaw);
    const fz = -Math.cos(hud.camYaw);
    ctx.fillStyle = '#fff39c';
    ctx.fillRect(px + fx * 5.5 - 1.5, py + fz * 5.5 - 1.5, 3, 3);
  }

  function pollGamepad(api) {
    const pads = navigator.getGamepads ? navigator.getGamepads() : null;
    let gp = null;
    if (pads) {
      for (const p of pads) { if (p && p.connected) { gp = p; break; } }
    }
    if (!gp) {
      input.padUp = input.padDown = input.padLeft = input.padRight = false;
      input.padAxisX = 0.0;
      input.padAxisY = 0.0;
      return;
    }
    const btn = (i) => !!(gp.buttons[i] && gp.buttons[i].pressed);
    const ax = gp.axes.length > 0 ? gp.axes[0] : 0;
    const ayRaw = gp.axes.length > 1 ? gp.axes[1] : 0;
    // HTML5 Gamepad Y is down-positive; 3DS circleY is up-positive.
    const ay = -ayRaw;

    const dUp = btn(12);
    const dDn = btn(13);
    const dLt = btn(14);
    const dRt = btn(15);
    const act = btn(0);   // A
    const back = btn(1);  // B
    const mapBtn = btn(3) || btn(8); // Y or Back/Select
    const pause = btn(9); // Start

    const navUp = dUp || ay > 0.55;
    const navDn = dDn || ay < -0.55;

    if (uiMode === 'playing') {
      input.padUp = dUp;
      input.padDown = dDn;
      input.padLeft = dLt;
      input.padRight = dRt;
      input.padAxisX = ax;
      input.padAxisY = ay;
      if (pause && !padPrev.pause) { api.setPaused(1); setUiMode('paused'); }
      if (mapBtn && !padPrev.map) {
        prefs.minimap = !prefs.minimap;
        api.setMinimap(prefs.minimap ? 1 : 0);
        saveSettings();
        applyTexts();
      }
    } else {
      input.padUp = input.padDown = input.padLeft = input.padRight = false;
      input.padAxisX = 0.0;
      input.padAxisY = 0.0;
      const btns = activeMenuButtons();
      if (navUp && !padPrev.navUp) { focusIndex--; updateMenuFocus(); api.playClick(); }
      if (navDn && !padPrev.navDn) { focusIndex++; updateMenuFocus(); api.playClick(); }
      if (pause && !padPrev.pause) {
        if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
        else if (uiMode === 'menu' || uiMode === 'gameover') { api.startRun(); setUiMode('playing'); }
      }
      if (back && !padPrev.back) {
        if (uiMode === 'options') { setUiMode(optionsFromPause ? 'paused' : 'menu'); api.playClick(); }
        else if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
      } else if (act && !padPrev.act && btns[focusIndex]) {
        btns[focusIndex].click();
      }
    }

    padPrev.act = act;
    padPrev.back = back;
    padPrev.pause = pause;
    padPrev.map = mapBtn;
    padPrev.navUp = navUp;
    padPrev.navDn = navDn;
  }

  function resize(api) {
    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const w = Math.max(1, Math.floor(window.innerWidth * dpr));
    const h = Math.max(1, Math.floor(window.innerHeight * dpr));
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
    }
    api.resize(w, h);
  }

  window.Module = window.Module || {};
  window.Module.onRuntimeInitialized = () => {
    const api = {
      init: Module.cwrap('web_init', 'number', ['number', 'number']),
      resize: Module.cwrap('web_resize', null, ['number', 'number']),
      setInput: Module.cwrap('web_set_input', null, ['number', 'number', 'number', 'number', 'number', 'number']),
      startRun: Module.cwrap('web_start_run', null, []),
      setPaused: Module.cwrap('web_set_paused', null, ['number']),
      returnMenu: Module.cwrap('web_return_menu', null, []),
      setSound: Module.cwrap('web_set_sound', null, ['number']),
      setLang: Module.cwrap('web_set_lang', null, ['number']),
      setMinimap: Module.cwrap('web_set_minimap', null, ['number']),
      setHeadBob: Module.cwrap('web_set_headbob', null, ['number']),
      setHighScore: Module.cwrap('web_set_high_score', null, ['number']),
      playClick: Module.cwrap('web_play_click', null, []),
      stepAndRender: Module.cwrap('web_step_and_render', null, ['number']),
      getHudJson: Module.cwrap('web_get_hud_json', 'string', [])
    };

    const dpr = Math.min(window.devicePixelRatio || 1, 2);
    const iw = Math.max(1, Math.floor(window.innerWidth * dpr));
    const ih = Math.max(1, Math.floor(window.innerHeight * dpr));
    canvas.width = iw;
    canvas.height = ih;
    if (!api.init(iw, ih)) {
      alert('WebGL2 is required to run Ms Pac-Man 3DS Web.');
      return;
    }

    api.setLang(prefs.lang === 'pt' ? 0 : 1);
    api.setSound(prefs.sound ? 1 : 0);
    api.setMinimap(prefs.minimap ? 1 : 0);
    api.setHeadBob(prefs.headBob ? 1 : 0);
    api.setHighScore(prefs.highScore);
    applyTexts();
    setUiMode('menu');

    window.addEventListener('resize', () => resize(api));
    document.addEventListener('fullscreenchange', applyTexts);

    // Menu buttons
    document.getElementById('start-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('options-btn').addEventListener('click', () => { api.playClick(); optionsFromPause = false; setUiMode('options'); });
    document.getElementById('options-back-btn').addEventListener('click', () => { api.playClick(); setUiMode(optionsFromPause ? 'paused' : 'menu'); });
    document.getElementById('btn-hud-pause').addEventListener('click', () => {
      if (uiMode === 'playing') { api.setPaused(1); setUiMode('paused'); }
    });
    document.getElementById('resume-btn').addEventListener('click', () => { api.setPaused(0); setUiMode('playing'); });
    document.getElementById('pause-options-btn').addEventListener('click', () => { api.playClick(); optionsFromPause = true; setUiMode('options'); });
    document.getElementById('pause-restart-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('pause-menu-btn').addEventListener('click', () => { api.returnMenu(); setUiMode('menu'); });
    document.getElementById('restart-btn').addEventListener('click', () => { api.startRun(); setUiMode('playing'); });
    document.getElementById('menu-btn').addEventListener('click', () => { api.returnMenu(); setUiMode('menu'); });

    document.getElementById('btn-lang').addEventListener('click', () => {
      prefs.lang = prefs.lang === 'en' ? 'pt' : 'en';
      api.setLang(prefs.lang === 'pt' ? 0 : 1);
      api.playClick();
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-sound').addEventListener('click', () => {
      prefs.sound = !prefs.sound;
      api.setSound(prefs.sound ? 1 : 0);
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-minimap').addEventListener('click', () => {
      prefs.minimap = !prefs.minimap;
      api.setMinimap(prefs.minimap ? 1 : 0);
      api.playClick();
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-headbob').addEventListener('click', () => {
      prefs.headBob = !prefs.headBob;
      api.setHeadBob(prefs.headBob ? 1 : 0);
      api.playClick();
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-crt').addEventListener('click', () => {
      prefs.crt = !prefs.crt;
      api.playClick();
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-touch-toggle').addEventListener('click', () => {
      prefs.touch = !prefs.touch;
      api.playClick();
      saveSettings(); applyTexts();
    });
    document.getElementById('btn-fullscreen').addEventListener('click', () => {
      if (!document.fullscreenElement) document.documentElement.requestFullscreen?.().catch(() => {});
      else document.exitFullscreen?.().catch(() => {});
    });

    // Keyboard controls
    window.addEventListener('keydown', (e) => {
      if (['ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'Space'].includes(e.code)) e.preventDefault();
      if (e.code === 'KeyL') {
        prefs.sound = !prefs.sound;
        api.setSound(prefs.sound ? 1 : 0);
        saveSettings(); applyTexts();
        return;
      }
      if (e.code === 'KeyM' || e.code === 'KeyY') {
        if (uiMode === 'playing') {
          prefs.minimap = !prefs.minimap;
          api.setMinimap(prefs.minimap ? 1 : 0);
          saveSettings(); applyTexts();
        }
        return;
      }
      if (e.code === 'Escape' || e.code === 'KeyP') {
        if (uiMode === 'playing') { api.setPaused(1); setUiMode('paused'); }
        else if (uiMode === 'paused') { api.setPaused(0); setUiMode('playing'); }
        else if (uiMode === 'options') { api.playClick(); setUiMode(optionsFromPause ? 'paused' : 'menu'); }
        return;
      }
      if (uiMode !== 'playing') {
        const btns = activeMenuButtons();
        if (e.code === 'ArrowUp' || e.code === 'KeyW') { focusIndex--; updateMenuFocus(); api.playClick(); }
        else if (e.code === 'ArrowDown' || e.code === 'KeyS') { focusIndex++; updateMenuFocus(); api.playClick(); }
        else if ((e.code === 'Space' || e.code === 'Enter') && !e.repeat && btns[focusIndex]) btns[focusIndex].click();
        return;
      }
      if (e.code === 'KeyW' || e.code === 'ArrowUp') input.kbUp = true;
      else if (e.code === 'KeyS' || e.code === 'ArrowDown') input.kbDown = true;
      else if (e.code === 'KeyA' || e.code === 'ArrowLeft') input.kbLeft = true;
      else if (e.code === 'KeyD' || e.code === 'ArrowRight') input.kbRight = true;
    });
    window.addEventListener('keyup', (e) => {
      if (e.code === 'KeyW' || e.code === 'ArrowUp') input.kbUp = false;
      else if (e.code === 'KeyS' || e.code === 'ArrowDown') input.kbDown = false;
      else if (e.code === 'KeyA' || e.code === 'ArrowLeft') input.kbLeft = false;
      else if (e.code === 'KeyD' || e.code === 'ArrowRight') input.kbRight = false;
    });

    // Touch 4-way D-Pad (held state; C++ performs camera-relative edge detection)
    const bindHold = (id, field) => {
      const el = document.getElementById(id);
      const down = (e) => { e.preventDefault(); el.setPointerCapture?.(e.pointerId); input[field] = true; };
      const up = () => { input[field] = false; };
      el.addEventListener('pointerdown', down);
      ['pointerup', 'pointercancel', 'lostpointercapture', 'pointerleave'].forEach((ev) => el.addEventListener(ev, up));
    };
    bindHold('btn-up', 'touchUp');
    bindHold('btn-down', 'touchDown');
    bindHold('btn-left', 'touchLeft');
    bindHold('btn-right', 'touchRight');

    let lastMs = performance.now();
    function frame(nowMs) {
      const delta = Math.min(0.08, Math.max(0.0, (nowMs - lastMs) * 0.001));
      lastMs = nowMs;

      pollGamepad(api);
      api.setInput(
        (input.kbUp || input.touchUp || input.padUp) ? 1 : 0,
        (input.kbDown || input.touchDown || input.padDown) ? 1 : 0,
        (input.kbLeft || input.touchLeft || input.padLeft) ? 1 : 0,
        (input.kbRight || input.touchRight || input.padRight) ? 1 : 0,
        input.padAxisX,
        input.padAxisY
      );

      api.stepAndRender(delta);

      let hud;
      try { hud = JSON.parse(api.getHudJson()); } catch { hud = null; }
      if (hud) {
        if (hud.highScore > prefs.highScore) {
          prefs.highScore = hud.highScore;
          saveSettings();
          elHighScore.textContent = fmt6(prefs.highScore);
        }
        elScore.textContent = fmt6(hud.score);
        elRecord.textContent = fmt6(prefs.highScore);
        elLevel.textContent = `${hud.level} · ${(hud.rack & 3) + 1}/4`;
        elDots.textContent = String(hud.dots);

        const lifeCount = Math.max(0, Math.min(6, hud.lives));
        elLives.innerHTML = lifeCount > 0
          ? Array(lifeCount).fill('<span class="pac-life"></span>').join('')
          : '<span class="hud-val gold">0</span>';

        deathFade.style.opacity = String(Math.max(0, Math.min(1, 1.0 - hud.fade)));

        // Frightened timer bar
        if (uiMode === 'playing' && hud.frightTimer > 0 && hud.frightDur > 0) {
          const frac = Math.max(0, Math.min(1, hud.frightTimer / hud.frightDur));
          const flash = hud.frightTimer < 2.0 && Math.sin(hud.time * 12.0) > 0.0;
          elFrightPrompt.classList.remove('hidden');
          elFrightLabel.classList.toggle('flash', flash);
          elFrightBar.style.width = `${frac * 100}%`;
        } else {
          elFrightPrompt.classList.add('hidden');
        }

        // Fruit / ghost chain popups
        const dict = I18N[prefs.lang] || I18N.en;
        const fruitNames = prefs.lang === 'pt' ? FRUIT_PT : FRUIT_EN;
        if (uiMode === 'playing' && hud.fruitScoreTimer > 0) {
          elBonusPopup.classList.remove('hidden', 'ghost');
          elBonusPopup.textContent = `+${hud.lastFruitPts} ${fruitNames[hud.rack & 3]}`;
        } else if (uiMode === 'playing' && hud.lastEatTimer > 0) {
          elBonusPopup.classList.remove('hidden');
          elBonusPopup.classList.add('ghost');
          elBonusPopup.textContent = `${dict['popup.ghost']} +${hud.lastEatPts}`;
        } else {
          elBonusPopup.classList.add('hidden');
        }

        // Phase announcements
        if (uiMode === 'playing') {
          if (hud.phase === 0 && Math.sin(hud.time * 5.0) > -0.4) {
            elPhaseBanner.textContent = dict['phase.ready'];
            elPhaseBanner.className = 'ready';
          } else if (hud.phase === 2) {
            elPhaseBanner.textContent = dict['phase.dying'];
            elPhaseBanner.className = 'dying';
          } else if (hud.phase === 3) {
            elPhaseBanner.textContent = dict['phase.clear'];
            elPhaseBanner.className = 'clear';
          } else {
            elPhaseBanner.className = 'hidden';
          }
        }

        if (hud.state === 4 && uiMode !== 'gameover') {
          document.getElementById('new-record').classList.toggle('hidden', !hud.newRecord);
          document.getElementById('final-score').textContent = fmt6(hud.score);
          document.getElementById('final-level').textContent = String(hud.level);
          document.getElementById('final-highscore').textContent = fmt6(prefs.highScore);
          setUiMode('gameover');
        }

        drawMinimap(hud);
      }

      requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
  };
})();
