import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(
  '/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules/playwright');

const url = process.env.MEASURE_URL;
const outFile = process.argv[2];
const caseName = process.env.MEASURE_CASE || 'system-prep-ok-lite';
const desktopTimeoutMs = Number(process.env.MEASURE_DESKTOP_TIMEOUT_MS || 30000);
const okTimeoutMs = Number(process.env.MEASURE_OK_TIMEOUT_MS || 120000);
const sampleMs = Number(process.env.MEASURE_SAMPLE_MS || 400);
const preActionIdleMs = Number(process.env.MEASURE_PRE_ACTION_IDLE_MS || 100);
const postOkIdleMs = Number(process.env.MEASURE_POST_OK_IDLE_MS || 1000);
const clickHoldMs = Number(process.env.MEASURE_CLICK_HOLD_MS || 0);
const clickRetryIntervalMs = Number(process.env.MEASURE_CLICK_RETRY_INTERVAL_MS || 0);
const clickRetryMax = Number(process.env.MEASURE_CLICK_RETRY_MAX || 0);
const waitGuestPointerDown =
  /^(1|true|on|yes)$/i.test(process.env.MEASURE_WAIT_GUEST_POINTER_DOWN || '');
const waitGuestPointerDownTimeoutMs =
  Number(process.env.MEASURE_WAIT_GUEST_POINTER_DOWN_TIMEOUT_MS || 5000);
const measureAction = process.env.MEASURE_ACTION || 'click';
const measureKey = process.env.MEASURE_KEY || 'Enter';
const measureKeyCombo = process.env.MEASURE_KEY_COMBO || 'Alt+F4';
const keyHoldMs = Number(process.env.MEASURE_KEY_HOLD_MS || clickHoldMs || 0);
const transitionWorkerSnapshotEnabled =
  /^(1|true|on|yes)$/i.test(process.env.MEASURE_TRANSITION_WORKER_SNAPSHOT || '');
const guestX = Number(process.env.MEASURE_GUEST_X || 545);
const guestY = Number(process.env.MEASURE_GUEST_Y || 499);

if (!url || !outFile) {
  console.error('usage: MEASURE_URL=... node measure-system-prep-ok-lite.mjs out.json');
  process.exit(2);
}

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

async function waitForWorker(page, timeout) {
  const started = Date.now();
  while (Date.now() - started < timeout) {
    const worker = page.workers()[0];
    if (worker) {
      return worker;
    }
    await sleep(100);
  }
  return null;
}

async function workerSnapshot(worker) {
  return worker.evaluate(() => {
    const clone = value => JSON.parse(JSON.stringify(value || null));
    return clone({
      at: Date.now(),
      tcg: globalThis.__qemuWasm64TcgStats || null,
      input: globalThis.__qemuWasm64InputStats || null,
      qemuInput: globalThis.__qemuWasm64QemuInputStats || null,
      usbHid: globalThis.__qemuWasm64UsbHidStats || null,
      xhci: globalThis.__qemuWasm64XhciStats || null,
      apic: globalThis.__qemuWasm64ApicStats || null,
      pit: globalThis.__qemuWasm64PitStats || null,
      hpet: globalThis.__qemuWasm64HpetStats || null,
      cpuIrq: globalThis.__qemuWasm64CpuIrqStats || null,
      tcgInterrupt: globalThis.__qemuWasm64TcgInterruptStats || null,
      x86Interrupt: globalThis.__qemuWasm64X86InterruptStats || null,
      x86Cpl: globalThis.__qemuWasm64X86CplStats || null,
      x86Return: globalThis.__qemuWasm64X86ReturnStats || null,
      x86Tb: globalThis.__qemuWasm64X86TbStats || null,
      wasmTb: globalThis.__qemuWasm64WasmTbStats || null,
      hostEventTcg: globalThis.__qemuWasm64HostEventTcgStats || null,
      block: globalThis.__qemuWasm64BlockStats || null,
      blockWorker: globalThis.__qemuWasm64BlockWorkerStats || null,
      migration: globalThis.__qemuWasm64MigrationStats || null,
      migrationWorker: globalThis.__qemuWasm64MigrationWorkerStats || null,
      overlay: globalThis.__qemuWasm64OverlayStats || null,
      hostEvents: globalThis.__qemuWasm64HostEventStats || null,
      runtime: globalThis.__qemuWasm64WorkerRuntime || null,
      display: globalThis.__qemuWasm64DisplayStats || null,
    });
  });
}

async function pageRuntime(page) {
  return page.evaluate(() => {
    const clone = value => JSON.parse(JSON.stringify(value || null));
    return clone(globalThis.__qemuWasm64WorkerRuntime || null);
  });
}

async function canvasMeasure(page, setBaseline = false) {
  const locator = page.locator('#display');
  const box = await locator.boundingBox().catch(() => null);
  if (!box || box.width <= 1 || box.height <= 1) {
    return {
      ready: false,
      classification: {
        state: 'no-display',
        okSignal: null,
        confidence: 0,
        reason: 'display canvas is not ready',
        metrics: {},
      },
      diff: null,
    };
  }
  let png;
  try {
    png = await locator.screenshot({ type: 'png', timeout: 5000 });
  } catch {
    return {
      ready: false,
      classification: {
        state: 'no-display',
        okSignal: null,
        confidence: 0,
        reason: 'display screenshot failed',
        metrics: {},
      },
      diff: null,
    };
  }
  const dataUrl = `data:image/png;base64,${png.toString('base64')}`;

  return page.evaluate(async ({ dataUrl, setBaseline }) => {
    const source = await new Promise((resolve, reject) => {
      const image = new Image();
      image.onload = () => resolve(image);
      image.onerror = () => reject(new Error('display screenshot decode failed'));
      image.src = dataUrl;
    });
    const canvas = document.createElement('canvas');
    canvas.width = source.naturalWidth || source.width;
    canvas.height = source.naturalHeight || source.height;
    if (!canvas.width || !canvas.height) {
      return {
        ready: false,
        classification: {
          state: 'no-display',
          okSignal: null,
          confidence: 0,
          reason: 'display canvas is not ready',
          metrics: {},
        },
        diff: null,
      };
    }
    const ctx = canvas.getContext('2d', { willReadFrequently: true });
    ctx.drawImage(source, 0, 0);
    const width = canvas.width;
    const height = canvas.height;
    const image = ctx.getImageData(0, 0, width, height);
    const data = image.data;
    const stride = 4;

    const countRegion = (x0, y0, x1, y1) => {
      const out = {
        total: 0,
        blue: 0,
        dark: 0,
        lightNeutral: 0,
        black: 0,
      };
      for (let y = Math.max(0, y0); y < Math.min(height, y1); y += stride) {
        for (let x = Math.max(0, x0); x < Math.min(width, x1); x += stride) {
          const i = (y * width + x) * 4;
          const r = data[i];
          const g = data[i + 1];
          const b = data[i + 2];
          const max = Math.max(r, g, b);
          const min = Math.min(r, g, b);
          out.total++;
          if (b > 80 && b > r * 1.25 && b > g * 1.02) {
            out.blue++;
          }
          if (r < 80 && g < 80 && b < 80) {
            out.dark++;
          }
          if (r > 165 && g > 165 && b > 165 && max - min < 55) {
            out.lightNeutral++;
          }
          if (r < 35 && g < 35 && b < 35) {
            out.black++;
          }
        }
      }
      return out;
    };

    const ratio = (n, d) => d ? n / d : 0;
    const full = countRegion(0, 0, width, height);
    const taskbar = countRegion(0, Math.floor(height * 0.88), width, height);
    const center = countRegion(
      Math.floor(width * 0.24), Math.floor(height * 0.28),
      Math.floor(width * 0.76), Math.floor(height * 0.76));
    const title = countRegion(
      Math.floor(width * 0.32), Math.floor(height * 0.30),
      Math.floor(width * 0.68), Math.floor(height * 0.40));

    const metrics = {
      width,
      height,
      taskbarDarkRatio: ratio(taskbar.dark, taskbar.total),
      centerLightNeutralRatio: ratio(center.lightNeutral, center.total),
      fullBlueRatio: ratio(full.blue, full.total),
      topWhiteRatio: ratio(countRegion(0, 0, width, Math.floor(height * 0.08)).lightNeutral,
                           countRegion(0, 0, width, Math.floor(height * 0.08)).total),
      centerTitleLightNeutralRatio: ratio(title.lightNeutral, title.total),
      centerBlackRatio: ratio(center.black, center.total),
    };

    let state = 'unknown';
    let okSignal = null;
    let reason = 'classification thresholds did not match';
    let confidence = 0.2;
    if (metrics.centerTitleLightNeutralRatio > 0.18 ||
        metrics.centerLightNeutralRatio > 0.045) {
      state = 'sysprep-dialog-open';
      okSignal = false;
      confidence = Math.max(0.55, Math.min(0.95,
        0.25 + metrics.centerTitleLightNeutralRatio + metrics.centerLightNeutralRatio));
      reason = 'centered light-neutral dialog/title bar remains visible';
    } else if (metrics.taskbarDarkRatio > 0.12 && metrics.fullBlueRatio > 0.45) {
      state = 'desktop-visible';
      okSignal = true;
      confidence = Math.max(0.55, Math.min(0.95,
        0.25 + metrics.taskbarDarkRatio + (1 - metrics.centerLightNeutralRatio) * 0.25));
      reason = 'desktop taskbar is visible and centered dialog is absent';
    }

    let diff = null;
    if (globalThis.__qemuWasm64MeasureBaseline &&
        globalThis.__qemuWasm64MeasureBaseline.length === data.length) {
      let changed = 0;
      let total = 0;
      const base = globalThis.__qemuWasm64MeasureBaseline;
      for (let y = 0; y < height; y += stride) {
        for (let x = 0; x < width; x += stride) {
          const i = (y * width + x) * 4;
          const delta = Math.abs(data[i] - base[i]) +
            Math.abs(data[i + 1] - base[i + 1]) +
            Math.abs(data[i + 2] - base[i + 2]);
          if (delta > 45) {
            changed++;
          }
          total++;
        }
      }
      diff = ratio(changed, total);
    }
    if (setBaseline) {
      globalThis.__qemuWasm64MeasureBaseline = new Uint8ClampedArray(data);
    }

    return {
      ready: true,
      diff,
      classification: {
        state,
        okSignal,
        confidence,
        reason,
        metrics,
      },
    };
  }, { dataUrl, setBaseline });
}

async function waitForDisplay(page, timeout) {
  const started = Date.now();
  let last = null;
  while (Date.now() - started < timeout) {
    const runtime = await pageRuntime(page);
    const measure = await canvasMeasure(page, false);
    last = { runtime, measure };
    if (runtime?.display?.updates > 0 && measure.ready &&
        measure.classification.state !== 'no-display') {
      return last;
    }
    await sleep(100);
  }
  return last;
}

async function waitForGuestPointerDown(worker, timeout) {
  if (!worker) {
    return { observed: false, elapsedMs: 0, reason: 'no-worker' };
  }
  const started = Date.now();
  while (Date.now() - started < timeout) {
    const observed = await worker.evaluate(() => {
      const hid = globalThis.__qemuWasm64UsbHidStats || {};
      if ((Number(hid.lastPointerButtons) | 0) & 1) {
        return true;
      }
      const reports = hid.recentReports || [];
      const last = reports[reports.length - 1];
      return !!(last && last.kind === 2 && ((Number(last.bytes?.[0]) | 0) & 1));
    }).catch(() => false);
    if (observed) {
      return { observed: true, elapsedMs: Date.now() - started };
    }
    await sleep(25);
  }
  return { observed: false, elapsedMs: Date.now() - started, reason: 'timeout' };
}

async function clickGuest(page, x, y, worker = null) {
  const box = await page.locator('#display').boundingBox();
  if (!box || box.width <= 1 || box.height <= 1) {
    throw new Error('display canvas has no clickable bounding box');
  }
  const runtime = await pageRuntime(page);
  const display = runtime?.display || {};
  const canvasWidth = display.width || 1024;
  const canvasHeight = display.height || 768;
  const absoluteX = box.x + (x / canvasWidth) * box.width;
  const absoluteY = box.y + (y / canvasHeight) * box.height;
  await page.mouse.move(absoluteX, absoluteY);
  await page.mouse.down();
  const guestPointerDown = waitGuestPointerDown ?
    await waitForGuestPointerDown(worker, waitGuestPointerDownTimeoutMs) : null;
  if (clickHoldMs > 0) {
    await sleep(clickHoldMs);
  }
  await page.mouse.up();
  return {
    x,
    y,
    absoluteX,
    absoluteY,
    guest: {
      x,
      y,
      canvasWidth,
      canvasHeight,
      clientWidth: box.width,
      clientHeight: box.height,
    },
    guestPointerDown,
  };
}

async function pressGuestKey(page, key) {
  await page.evaluate(() => window.focus());
  await page.keyboard.down(key);
  if (keyHoldMs > 0) {
    await sleep(keyHoldMs);
  }
  await page.keyboard.up(key);
  return {
    key,
    holdMs: keyHoldMs,
  };
}

async function pressGuestKeyCombo(page, combo) {
  await page.evaluate(() => window.focus());
  const parts = String(combo || '').split('+').map(s => s.trim()).filter(Boolean);
  if (!parts.length) {
    throw new Error('empty key combo');
  }
  for (const key of parts) {
    await page.keyboard.down(key);
  }
  if (keyHoldMs > 0) {
    await sleep(keyHoldMs);
  }
  for (const key of [...parts].reverse()) {
    await page.keyboard.up(key);
  }
  return {
    combo,
    keys: parts,
    holdMs: keyHoldMs,
  };
}

async function performGuestAction(page, worker, reason, index) {
  const startedAt = Date.now();
  const event = { index, elapsedMs: null, reason, mode: measureAction };
  if (measureAction === 'key') {
    event.key = await pressGuestKey(page, measureKey);
  } else if (measureAction === 'key-combo') {
    event.keyCombo = await pressGuestKeyCombo(page, measureKeyCombo);
  } else if (measureAction === 'click-key') {
    event.click = await clickGuest(page, guestX, guestY, worker);
    event.key = await pressGuestKey(page, measureKey);
  } else {
    event.click = await clickGuest(page, guestX, guestY, worker);
  }
  event.finishedAt = Date.now();
  event.durationMs = event.finishedAt - startedAt;
  return event;
}

function storageStats(snapshot) {
  const sums = {
    block: { reads: 0, readBytes: 0, writes: 0, writeBytes: 0, rangeFetches: 0, rangeBytes: 0, overlayHits: 0, errorCount: 0 },
    migration: { reads: 0, readBytes: 0, rangeFetches: 0, rangeBytes: 0, cacheHits: 0, cacheMisses: 0, cacheReadBytes: 0, cacheWrites: 0, cacheWriteBytes: 0, cacheErrors: 0, cacheWarmFetches: 0, cacheWarmBytes: 0, cacheWarmWrites: 0, pendingWrites: 0, errorCount: 0 },
    overlay: { reads: 0, writes: 0, overlayHits: 0, dirtyChunks: 0, pendingWrites: 0 },
  };
  const add = (obj, dst, keys) => {
    for (const entry of Object.values(obj || {})) {
      for (const key of keys) {
        dst[key] += Number(entry?.[key] || 0);
      }
    }
  };
  add(snapshot?.block?.backends, sums.block, Object.keys(sums.block));
  add(snapshot?.migration?.incoming, sums.migration, Object.keys(sums.migration));
  add(snapshot?.migrationWorker?.incoming, sums.migration, Object.keys(sums.migration));
  add(snapshot?.overlay?.stores, sums.overlay, Object.keys(sums.overlay));
  return sums;
}

function resultStats(result) {
  const transitionMs = result.transition ? [result.transition.elapsedMs] : [];
  const ok = result.displayClassification?.okSignal;
  const state = result.displayClassification?.state || 'unknown';
  return {
    schemaVersion: 'qemu-wasm64-measure-v1',
    runCount: 1,
    transitionMs,
    minTransitionMs: transitionMs.length ? Math.min(...transitionMs) : null,
    maxTransitionMs: transitionMs.length ? Math.max(...transitionMs) : null,
    avgTransitionMs: transitionMs.length ?
      transitionMs.reduce((a, b) => a + b, 0) / transitionMs.length : null,
    avgRendererCpuPercent: null,
    displayClassification: {
      byState: { [state]: 1 },
      okSignals: {
        true: ok === true ? 1 : 0,
        false: ok === false ? 1 : 0,
        null: ok == null ? 1 : 0,
      },
    },
    storage: storageStats(result.workerAfter),
  };
}

const browser = await chromium.launch({ headless: true });
const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
const errors = [];
page.on('pageerror', error => errors.push(String(error?.stack || error)));
page.on('console', msg => {
  if (msg.type() === 'error') {
    errors.push(msg.text());
  }
});

const createdAt = new Date().toISOString();
const runStartedAt = Date.now();
let result = null;

try {
  await page.goto(url, { waitUntil: 'domcontentloaded', timeout: 120000 });
  const worker = await waitForWorker(page, 60000);
  if (!worker) {
    throw new Error('worker did not appear');
  }

  const displayReady = await waitForDisplay(page, desktopTimeoutMs);
  const desktopMs = Date.now() - runStartedAt;
  const workerBefore = await workerSnapshot(worker);
  await canvasMeasure(page, true);
  await sleep(preActionIdleMs);
  const actionStartedAt = Date.now();
  const initialAction = await performGuestAction(page, worker, 'initial', 0);
  initialAction.elapsedMs = 0;
  const click = initialAction.click || null;
  const clickEvents = [initialAction];

  const firstSamples = [];
  const okSignalSamples = [];
  const workerTimeline = [];
  let transition = null;
  let transitionWorkerSnapshot = null;
  let okSignalTransition = null;
  let okSignalWorkerSnapshot = null;
  let maxDiff = 0;
  let lastMeasure = null;
  let retryCount = 0;
  let nextRetryAt = clickRetryIntervalMs > 0 ?
    actionStartedAt + clickRetryIntervalMs : Infinity;
  const until = actionStartedAt + okTimeoutMs;

  while (Date.now() < until) {
    const elapsedMs = Date.now() - actionStartedAt;
    const measure = await canvasMeasure(page, false);
    lastMeasure = measure;
    if (measure.diff != null) {
      maxDiff = Math.max(maxDiff, measure.diff);
      const sample = { elapsedMs, diff: measure.diff, phase: 'post-action' };
      if (firstSamples.length < 32) {
        firstSamples.push(sample);
      }
      if (!transition && measure.diff >= 0.05) {
        transition = sample;
        if (transitionWorkerSnapshotEnabled) {
          transitionWorkerSnapshot = await workerSnapshot(worker);
        }
      }
    }
    const classified = {
      elapsedMs,
      waitedMs: Math.max(0, Date.now() - actionStartedAt -
        (transition?.elapsedMs ?? elapsedMs)),
      classification: measure.classification,
    };
    okSignalSamples.push(classified);
    if (measure.classification.okSignal === true) {
      okSignalTransition = classified;
      okSignalWorkerSnapshot = await workerSnapshot(worker);
      break;
    }
    if (retryCount < clickRetryMax && Date.now() >= nextRetryAt) {
      const retryStartedAt = Date.now();
      retryCount++;
      const retryAction = await performGuestAction(page, worker, 'retry', retryCount);
      retryAction.elapsedMs = retryStartedAt - actionStartedAt;
      clickEvents.push(retryAction);
      nextRetryAt = retryStartedAt + clickRetryIntervalMs;
    }
    if (workerTimeline.length < 160) {
      workerTimeline.push(await workerSnapshot(worker));
    }
    await sleep(sampleMs);
  }

  await sleep(postOkIdleMs);
  const workerAfter = await workerSnapshot(worker);
  const finalState = await pageRuntime(page);
  const finalMeasure = await canvasMeasure(page, false);
  const displayClassification =
    finalMeasure.classification.okSignal != null ? finalMeasure.classification :
    lastMeasure?.classification || displayReady?.measure?.classification || null;
  const screenshotPath = path.join(
    path.dirname(outFile),
    `${path.basename(outFile, '.json')}.png`);
  try {
    await page.locator('#display').screenshot({ path: screenshotPath });
  } catch {
    await page.screenshot({ path: screenshotPath, fullPage: true });
  }

  result = {
    runIndex: 1,
    caseName,
    actionName: `browser-${measureAction}-ok-guest-${guestX}-${guestY}`,
    url,
    desktopMs,
    postDesktopIdleMs: preActionIdleMs,
    preActionPrewarm: null,
    click,
    clickEvents,
    clickRetryConfig: {
      holdMs: clickHoldMs,
      intervalMs: clickRetryIntervalMs,
      maxRetries: clickRetryMax,
    },
    chromeArgs: [],
    transition,
    transitionWorkerSnapshot,
    firstLowDiff: firstSamples[0] || null,
    transitionScreenshotPath: screenshotPath,
    transitionClassification: transition ? displayClassification : null,
    transitionScreenshotError: null,
    okSignalTransition,
    okSignalWorkerSnapshot,
    okSignalSamples,
    okSignalWaitError: okSignalTransition ? null : 'timeout',
    diffThresholds: { transition: 0.05 },
    pageEvents: [],
    firstSamples,
    maxDiff,
    actionStartedAt,
    workerBefore,
    workerAfter,
    workerTimeline,
    workerSelfTimeline: [],
    actionQmp: null,
    cpu: null,
    finalState,
    finalStatus: finalState?.status || null,
    finalDisplay: finalState?.display || null,
    finalStats: finalState?.stats || null,
    screenshotPath,
    displayClassification,
    stats: workerAfter,
    errors,
  };
} finally {
  await browser.close();
}

const top = {
  createdAt,
  schemaVersion: 'qemu-wasm64-measure-v1-lite',
  caseName,
  results: [result],
  stats: resultStats(result),
};

fs.writeFileSync(outFile, `${JSON.stringify(top, null, 2)}\n`);
console.log(outFile);
