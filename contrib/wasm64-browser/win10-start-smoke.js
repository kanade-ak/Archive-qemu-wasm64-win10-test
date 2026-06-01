#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    desktopTimeoutMs: 900000,
    desktopOnly: false,
    postDesktopMs: 0,
    postDesktopPollMs: 5000,
    idleBeforeStartMs: 0,
    startTimeoutMs: 60000,
    pollMs: 5000,
    startInputMode: 'click',
    startGuestX: 25,
    startGuestY: 760,
    clickHoldMs: 500,
    attemptWaitMs: 10000,
    artifactDir: '',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    if (key === '--desktop-only') {
      opts.desktopOnly = true;
      continue;
    }
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--desktop-timeout-ms') opts.desktopTimeoutMs = Number(value);
    else if (key === '--post-desktop-ms') opts.postDesktopMs = Number(value);
    else if (key === '--post-desktop-poll-ms') opts.postDesktopPollMs = Number(value);
    else if (key === '--idle-before-start-ms') opts.idleBeforeStartMs = Number(value);
    else if (key === '--start-timeout-ms') opts.startTimeoutMs = Number(value);
    else if (key === '--poll-ms') opts.pollMs = Number(value);
    else if (key === '--start-input-mode') opts.startInputMode = value;
    else if (key === '--start-guest-x') opts.startGuestX = Number(value);
    else if (key === '--start-guest-y') opts.startGuestY = Number(value);
    else if (key === '--click-hold-ms') opts.clickHoldMs = Number(value);
    else if (key === '--attempt-wait-ms') opts.attemptWaitMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: win10-start-smoke.js URL [--browser chromium|firefox] [--desktop-timeout-ms MS] [--desktop-only] [--post-desktop-ms MS] [--post-desktop-poll-ms MS] [--idle-before-start-ms MS] [--start-timeout-ms MS] [--poll-ms MS] [--start-input-mode click|cdp-click|double-click|win-key|ctrl-esc|hmp-meta|click-then-win-key] [--start-guest-x X] [--start-guest-y Y] [--click-hold-ms MS] [--attempt-wait-ms MS] [--artifact-dir DIR]');
  }
  return opts;
}

function deltaCounters(before = {}, after = {}, fields) {
  const delta = {};
  for (const field of fields) {
    const beforeValue = Number(before?.[field] || 0);
    const afterValue = Number(after?.[field] || 0);
    delta[field] = afterValue - beforeValue;
  }
  return delta;
}

function deltaMap(beforeMap = {}, afterMap = {}, fields) {
  const names = new Set([
    ...Object.keys(beforeMap || {}),
    ...Object.keys(afterMap || {}),
  ]);
  const out = {};
  for (const name of names) {
    out[name] = {
      ...deltaCounters(beforeMap?.[name], afterMap?.[name], fields),
      final: afterMap?.[name] || null,
    };
  }
  return out;
}

function ioDelta(beforeState, afterState) {
  return {
    block: deltaMap(
      beforeState?.blockStats?.backends,
      afterState?.blockStats?.backends,
      [
        'reads',
        'readBytes',
        'rangeFetches',
        'rangeBytes',
        'writes',
        'writeBytes',
        'cacheHits',
        'overlayHits',
        'errorCount',
        'totalLatencyMs',
      ]),
    migration: deltaMap(
      beforeState?.migrationStats?.incoming,
      afterState?.migrationStats?.incoming,
      [
        'reads',
        'readBytes',
        'rangeFetches',
        'rangeBytes',
        'errorCount',
        'totalLatencyMs',
        'offset',
      ]),
    browserOverlay: {
      ...deltaCounters(
        beforeState?.browserOverlay,
        afterState?.browserOverlay,
        [
          'loadedChunks',
          'storedChunks',
          'dirtyChunks',
          'pendingChunks',
          'activeWrites',
          'writeChains',
          'persistedLength',
        ]),
      final: afterState?.browserOverlay || null,
    },
  };
}

async function readState(page) {
  return page.evaluate(() => ({
    status: document.getElementById('status')?.textContent || '',
    canvas: (() => {
      const c = document.getElementById('display-canvas');
      if (!c) return null;
      const r = c.getBoundingClientRect();
      return {
        width: c.width,
        height: c.height,
        clientWidth: r.width,
        clientHeight: r.height,
        display: getComputedStyle(c).display,
      };
    })(),
    support: {
      crossOriginIsolated,
      sharedArrayBuffer: typeof SharedArrayBuffer !== 'undefined',
    },
    canvasUpdates: globalThis.__qemuWasm64CanvasUpdates || 0,
    canvasLastUpdate: globalThis.__qemuWasm64CanvasLastUpdate || null,
    canvasStats: (() => {
      const stats = globalThis.__qemuWasm64CanvasStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    lazyFetchStats: (() => {
      const stats = globalThis.__qemuWasm64LazyFetchStats || globalThis.Module?.lazyFileStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    browserOverlay: (() => {
      const stats = globalThis.__qemuWasm64BrowserOverlay;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    blockStats: (() => {
      const stats = globalThis.__qemuWasm64BlockStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    migrationStats: (() => {
      const stats = globalThis.__qemuWasm64MigrationStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    migrationWorkerStats: (() => {
      const stats = globalThis.__qemuWasm64MigrationWorkerStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    mouseMode: globalThis.__qemuWasm64MouseMode || null,
    mouseEvents: globalThis.__qemuWasm64MouseEvents || 0,
    lastMouse: globalThis.__qemuWasm64LastMouse || null,
    startClickMetaEvents: globalThis.__qemuWasm64StartClickMetaEvents || 0,
    keyEvents: globalThis.__qemuWasm64KeyEvents || 0,
    abortReason: globalThis.__qemuWasm64AbortReason || null,
    exitStatus: Object.prototype.hasOwnProperty.call(globalThis, '__qemuWasm64ExitStatus')
      ? globalThis.__qemuWasm64ExitStatus
      : null,
    stdoutTail: (globalThis.__qemuWasm64Stdout || '').slice(-4096),
    outputTail: (globalThis.__qemuWasm64Output || '').slice(-4096),
    stderrTail: (globalThis.__qemuWasm64Stderr || '').slice(-4096),
  }));
}

async function canvasMetrics(page, storeBaseline = false) {
  return page.evaluate((saveBaseline) => {
    const canvas = document.getElementById('display-canvas');
    if (!canvas || canvas.width <= 0 || canvas.height <= 0 ||
        getComputedStyle(canvas).display === 'none') {
      return null;
    }
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    const image = ctx.getImageData(0, 0, canvas.width, canvas.height);
    const data = image.data;
    let lumTotal = 0;
    let dark = 0;
    let diffTotal = 0;
    let changed = 0;
    const baseline = globalThis.__qemuWasm64StartSmokeBaseline;
    for (let i = 0; i < data.length; i += 4) {
      const r = data[i];
      const g = data[i + 1];
      const b = data[i + 2];
      const lum = (r * 299 + g * 587 + b * 114) / 1000;
      lumTotal += lum;
      if (lum < 24) dark++;
      if (baseline && baseline.length === data.length) {
        const delta =
          Math.abs(r - baseline[i]) +
          Math.abs(g - baseline[i + 1]) +
          Math.abs(b - baseline[i + 2]);
        diffTotal += delta / 3;
        if (delta > 30) changed++;
      }
    }
    if (saveBaseline) {
      globalThis.__qemuWasm64StartSmokeBaseline = new Uint8ClampedArray(data);
    }
    const pixels = data.length / 4;
    return {
      width: canvas.width,
      height: canvas.height,
      avgLum: lumTotal / pixels,
      darkPercent: dark / pixels,
      meanAbsDiff: baseline ? diffTotal / pixels : 0,
      changedPercent: baseline ? changed / pixels : 0,
    };
  }, storeBaseline);
}

function isDesktopLike(metrics) {
  return !!metrics &&
    metrics.width >= 1024 &&
    metrics.height >= 768 &&
    metrics.avgLum >= 40 &&
    metrics.darkPercent <= 0.60;
}

function isStartChanged(metrics) {
  return !!metrics &&
    (metrics.meanAbsDiff >= 10 || metrics.changedPercent >= 0.08);
}

async function screenshot(page, artifactDir, name) {
  if (!artifactDir) return null;
  const out = path.join(artifactDir, name);
  await page.screenshot({ path: out, fullPage: true });
  return out;
}

async function dispatchCdpClick(cdp, x, y, holdMs, repeat = 1) {
  for (let i = 0; i < repeat; i++) {
    await cdp.send('Input.dispatchMouseEvent', {
      type: 'mouseMoved',
      x,
      y,
      button: 'none',
      buttons: 0,
    });
    await cdp.send('Input.dispatchMouseEvent', {
      type: 'mousePressed',
      x,
      y,
      button: 'left',
      buttons: 1,
      clickCount: 1,
    });
    await new Promise(resolve => setTimeout(resolve, holdMs));
    await cdp.send('Input.dispatchMouseEvent', {
      type: 'mouseReleased',
      x,
      y,
      button: 'left',
      buttons: 0,
      clickCount: 1,
    });
    if (i + 1 < repeat) {
      await new Promise(resolve => setTimeout(resolve, 750));
    }
  }
}

async function dispatchCdpKey(cdp, key, code, keyCode, holdMs = 100) {
  await cdp.send('Input.dispatchKeyEvent', {
    type: 'keyDown',
    key,
    code,
    windowsVirtualKeyCode: keyCode,
    nativeVirtualKeyCode: keyCode,
  });
  await new Promise(resolve => setTimeout(resolve, holdMs));
  await cdp.send('Input.dispatchKeyEvent', {
    type: 'keyUp',
    key,
    code,
    windowsVirtualKeyCode: keyCode,
    nativeVirtualKeyCode: keyCode,
  });
}

async function sendHmpMeta(page) {
  return page.evaluate(() => {
    const command = 'sendkey meta_l\n';
    let sent = false;
    if (typeof globalThis.__qemuWasm64SendMonitorCommand === 'function') {
      globalThis.__qemuWasm64SendMonitorCommand(command);
      sent = true;
    }
    if (typeof globalThis.__qemuWasm64SendPtyTextAll === 'function') {
      globalThis.__qemuWasm64SendPtyTextAll(command);
      sent = true;
    }
    return sent;
  });
}

async function dispatchStartInput(page, cdp, mode, click, opts) {
  const actions = [];
  const canvas = page.locator('#display-canvas');
  await canvas.focus().catch(() => {});

  const clickWithPlaywright = async () => {
    await page.mouse.move(click.x, click.y);
    await page.mouse.down();
    await page.waitForTimeout(opts.clickHoldMs);
    await page.mouse.up();
    actions.push({ type: 'click', transport: 'playwright', holdMs: opts.clickHoldMs });
  };
  const clickWithCdp = async (repeat = 1) => {
    if (!cdp) {
      throw new Error(`${mode} requires chromium/CDP`);
    }
    await dispatchCdpClick(cdp, click.x, click.y, opts.clickHoldMs, repeat);
    actions.push({ type: repeat > 1 ? 'double-click' : 'click', transport: 'cdp', holdMs: opts.clickHoldMs });
  };
  const winKeyWithCdp = async () => {
    if (!cdp) {
      throw new Error(`${mode} requires chromium/CDP`);
    }
    await dispatchCdpKey(cdp, 'Meta', 'MetaLeft', 91);
    actions.push({ type: 'key', transport: 'cdp', key: 'MetaLeft' });
  };
  const ctrlEscWithCdp = async () => {
    if (!cdp) {
      throw new Error(`${mode} requires chromium/CDP`);
    }
    await cdp.send('Input.dispatchKeyEvent', {
      type: 'keyDown',
      key: 'Control',
      code: 'ControlLeft',
      windowsVirtualKeyCode: 17,
      nativeVirtualKeyCode: 17,
    });
    await dispatchCdpKey(cdp, 'Escape', 'Escape', 27);
    await cdp.send('Input.dispatchKeyEvent', {
      type: 'keyUp',
      key: 'Control',
      code: 'ControlLeft',
      windowsVirtualKeyCode: 17,
      nativeVirtualKeyCode: 17,
    });
    actions.push({ type: 'key', transport: 'cdp', key: 'Control+Escape' });
  };

  if (mode === 'click') {
    await clickWithPlaywright();
  } else if (mode === 'cdp-click') {
    await clickWithCdp();
  } else if (mode === 'double-click') {
    await clickWithCdp(2);
  } else if (mode === 'win-key') {
    await winKeyWithCdp();
  } else if (mode === 'ctrl-esc') {
    await ctrlEscWithCdp();
  } else if (mode === 'hmp-meta') {
    const sent = await sendHmpMeta(page);
    actions.push({ type: 'hmp', command: 'sendkey meta_l', sent });
  } else if (mode === 'click-then-win-key') {
    await clickWithCdp();
    await new Promise(resolve => setTimeout(resolve, 500));
    await winKeyWithCdp();
  } else {
    throw new Error(`unknown start input mode: ${mode}`);
  }

  return actions;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  const cdp = opts.browser === 'chromium' ? await page.context().newCDPSession(page) : null;
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));
  if (opts.artifactDir) {
    fs.mkdirSync(opts.artifactDir, { recursive: true });
  }

  const samples = [];
  let summary;
  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    const start = Date.now();
    let desktop = null;
    while (Date.now() - start <= opts.desktopTimeoutMs) {
      await page.waitForTimeout(samples.length === 0 ? 1000 : opts.pollMs);
      const elapsedMs = Date.now() - start;
      const state = await readState(page);
      const metrics = await canvasMetrics(page, false);
      const sample = { elapsedMs, state, metrics };
      samples.push(sample);
      if (opts.artifactDir && (samples.length === 1 || samples.length % 6 === 0)) {
        sample.screenshotPath = await screenshot(
          page, opts.artifactDir, `${String(samples.length - 1).padStart(3, '0')}-${Math.round(elapsedMs / 1000)}s.png`);
      }
      if (state.abortReason || state.exitStatus !== null) {
        break;
      }
      if (isDesktopLike(metrics)) {
        desktop = sample;
        break;
      }
    }

    const postDesktopSamples = [];
    if (desktop && opts.postDesktopMs > 0) {
      const postStart = Date.now();
      while (Date.now() - postStart < opts.postDesktopMs) {
        await page.waitForTimeout(Math.min(
          Math.max(1, opts.postDesktopPollMs),
          opts.postDesktopMs - (Date.now() - postStart)));
        const elapsedMs = Date.now() - start;
        const elapsedSinceDesktopMs = Date.now() - postStart;
        const state = await readState(page);
        const metrics = await canvasMetrics(page, false);
        const sample = {
          phase: 'post-desktop',
          elapsedMs,
          elapsedSinceDesktopMs,
          state,
          metrics,
        };
        postDesktopSamples.push(sample);
        samples.push(sample);
        if (opts.artifactDir && (postDesktopSamples.length === 1 ||
            postDesktopSamples.length % 6 === 0 ||
            elapsedSinceDesktopMs >= opts.postDesktopMs)) {
          sample.screenshotPath = await screenshot(
            page,
            opts.artifactDir,
            `post-desktop-${String(postDesktopSamples.length - 1).padStart(3, '0')}-${Math.round(elapsedSinceDesktopMs / 1000)}s.png`);
        }
        if (state.abortReason || state.exitStatus !== null) {
          break;
        }
      }
    }

    let startResult = null;
    if (desktop && !opts.desktopOnly) {
      if (opts.idleBeforeStartMs > 0) {
        await page.waitForTimeout(opts.idleBeforeStartMs);
      }
      const baselineMetrics = await canvasMetrics(page, true);
      const preStartState = await readState(page);
      const beforeMouseEvents = preStartState.mouseEvents;
      const beforeKeyEvents = preStartState.keyEvents;
      let monitorCommands = 0;
      const beforePath = await screenshot(page, opts.artifactDir, 'start-before.png');
      const box = await page.locator('#display-canvas').boundingBox();
      if (!box) throw new Error('display canvas has no bounding box');
      const click = {
        x: box.x + box.width * (opts.startGuestX / 1024),
        y: box.y + box.height * (opts.startGuestY / 768),
      };
      const attempts = [];
      const clickStartedAt = Date.now();
      for (let attempt = 1; Date.now() - clickStartedAt <= opts.startTimeoutMs; attempt++) {
        const actions = await dispatchStartInput(page, cdp, opts.startInputMode, click, opts);
        monitorCommands += actions.filter(action => action.type === 'hmp' && action.sent).length;
        await page.waitForTimeout(Math.min(opts.attemptWaitMs, opts.startTimeoutMs));
        const state = await readState(page);
        const metrics = await canvasMetrics(page, false);
        const record = { attempt, elapsedMs: Date.now() - clickStartedAt, actions, state, metrics };
        attempts.push(record);
        if (isStartChanged(metrics)) {
          startResult = {
            opened: true,
            inputMode: opts.startInputMode,
            click,
            beforePath,
            afterPath: await screenshot(page, opts.artifactDir, 'start-after.png'),
            baselineMetrics,
            attempts,
            mouseDelta: state.mouseEvents - beforeMouseEvents,
            keyDelta: state.keyEvents - beforeKeyEvents,
            monitorCommands,
          };
          break;
        }
      }
      if (!startResult) {
        const state = await readState(page);
        startResult = {
          opened: false,
          inputMode: opts.startInputMode,
          click,
          beforePath,
          afterPath: await screenshot(page, opts.artifactDir, 'start-after-failed.png'),
          baselineMetrics,
          attempts,
          mouseDelta: state.mouseEvents - beforeMouseEvents,
          keyDelta: state.keyEvents - beforeKeyEvents,
          monitorCommands,
        };
      }
    }

    const runtimeErrors = logs.filter(line =>
      /\bAborted\b|pageerror:|uncaught|runtime exited|\[qemu-abort\]/i.test(line));
    const last = samples[samples.length - 1]?.state || await readState(page);
    summary = {
      url: opts.url,
      browser: opts.browser,
      desktopTimeoutMs: opts.desktopTimeoutMs,
      desktopOnly: opts.desktopOnly,
      postDesktopMs: opts.postDesktopMs,
      postDesktopPollMs: opts.postDesktopPollMs,
      idleBeforeStartMs: opts.idleBeforeStartMs,
      startTimeoutMs: opts.startTimeoutMs,
      startInputMode: opts.startInputMode,
      startGuestX: opts.startGuestX,
      startGuestY: opts.startGuestY,
      clickHoldMs: opts.clickHoldMs,
      attemptWaitMs: opts.attemptWaitMs,
      sampleCount: samples.length,
      desktopReady: !!desktop,
      desktop,
      postDesktop: desktop && opts.postDesktopMs > 0 ? {
        sampleCount: postDesktopSamples.length,
        requestedMs: opts.postDesktopMs,
        actualMs: postDesktopSamples.at(-1)?.elapsedSinceDesktopMs || 0,
        first: postDesktopSamples[0] || null,
        last: postDesktopSamples.at(-1) || null,
        ioDelta: ioDelta(desktop.state, postDesktopSamples.at(-1)?.state || desktop.state),
      } : null,
      startResult,
      last,
      runtimeErrors,
      pass: !!desktop &&
        (opts.desktopOnly ||
          (!!startResult?.opened &&
            (startResult.mouseDelta > 0 ||
              startResult.keyDelta > 0 ||
              startResult.monitorCommands > 0))) &&
        runtimeErrors.length === 0 &&
        !last.abortReason,
      consoleTail: logs.slice(-120),
      samples,
    };
  } catch (err) {
    summary = {
      url: opts.url,
      browser: opts.browser,
      error: err && err.stack || String(err),
      state: await readState(page).catch(() => null),
      consoleTail: logs.slice(-120),
      samples,
      pass: false,
    };
  }

  if (opts.artifactDir) {
    fs.writeFileSync(path.join(opts.artifactDir, 'start-smoke-console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'start-smoke-summary.json'), JSON.stringify(summary, null, 2));
  }

  await browser.close();
  console.log(JSON.stringify(summary, null, 2));
  process.exitCode = summary.pass ? 0 : 2;
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
