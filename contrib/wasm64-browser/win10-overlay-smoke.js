#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    firstMs: 60000,
    secondMs: 30000,
    artifactDir: '',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--first-ms') opts.firstMs = Number(value);
    else if (key === '--second-ms') opts.secondMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: win10-overlay-smoke.js URL [--browser chromium|firefox] [--first-ms MS] [--second-ms MS] [--artifact-dir DIR]');
  }
  return opts;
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
    abortReason: globalThis.__qemuWasm64AbortReason || null,
    exitStatus: Object.prototype.hasOwnProperty.call(globalThis, '__qemuWasm64ExitStatus')
      ? globalThis.__qemuWasm64ExitStatus
      : null,
    stderrTail: (globalThis.__qemuWasm64Stderr || '').slice(-4096),
    outputTail: (globalThis.__qemuWasm64Output || '').slice(-4096),
  }));
}

async function waitAndSample(page, durationMs, label, artifactDir) {
  const startedAt = Date.now();
  let state = await readState(page);
  let screenshotPath = '';
  while (Date.now() - startedAt < durationMs) {
    await page.waitForTimeout(Math.min(5000, durationMs));
    state = await readState(page);
    if (state.abortReason || state.exitStatus !== null) {
      break;
    }
  }
  if (artifactDir) {
    screenshotPath = path.join(artifactDir, `${label}.png`);
    await page.screenshot({ path: screenshotPath, fullPage: true }).catch(err => {
      state.screenshotError = err.message;
    });
  }
  return { elapsedMs: Date.now() - startedAt, state, screenshotPath };
}

function firstBackend(blockStats) {
  const backends = blockStats?.backends || {};
  const keys = Object.keys(backends);
  return keys.length ? backends[keys[0]] : null;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));

  if (opts.artifactDir) {
    fs.mkdirSync(opts.artifactDir, { recursive: true });
  }

  let summary;
  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    const first = await waitAndSample(page, opts.firstMs, 'overlay-first', opts.artifactDir);
    const flushed = await page.evaluate(async () => {
      if (typeof globalThis.__qemuWasm64FlushBrowserOverlays === 'function') {
        await globalThis.__qemuWasm64FlushBrowserOverlays();
      }
      return {
        browserOverlay: JSON.parse(JSON.stringify(globalThis.__qemuWasm64BrowserOverlay || null)),
        blockStats: JSON.parse(JSON.stringify(globalThis.__qemuWasm64BlockStats || null)),
      };
    });

    await page.reload({ waitUntil: 'domcontentloaded', timeout: 30000 });
    const second = await waitAndSample(page, opts.secondMs, 'overlay-reload', opts.artifactDir);

    const firstBackendStats = firstBackend(first.state.blockStats);
    const flushedBackendStats = firstBackend(flushed.blockStats);
    const secondBackendStats = firstBackend(second.state.blockStats);
    const runtimeErrors = logs.filter(line =>
      /\bAborted\b|pageerror:|uncaught|runtime exited|\[qemu-abort\]/i.test(line));
    const firstDirty = (flushed.browserOverlay?.dirtyChunks || 0) > 0 ||
      (first.state.browserOverlay?.dirtyChunks || 0) > 0 ||
      (flushedBackendStats?.dirtyChunks || 0) > 0;
    const firstStored = (flushed.browserOverlay?.storedChunks || 0) > 0 ||
      (first.state.browserOverlay?.storedChunks || 0) > 0;
    const reloadLoaded = (second.state.browserOverlay?.loadedChunks || 0) > 0 ||
      (secondBackendStats?.loadedChunks || 0) > 0;
    const reloadOverlayHit = (secondBackendStats?.overlayHits || 0) > 0;

    summary = {
      url: opts.url,
      browser: opts.browser,
      first,
      flushed,
      second,
      firstBackend: firstBackendStats,
      flushedBackend: flushedBackendStats,
      secondBackend: secondBackendStats,
      checks: {
        firstDirty,
        firstStored,
        reloadLoaded,
        reloadOverlayHit,
      },
      runtimeErrors,
      pass: firstDirty &&
        firstStored &&
        reloadLoaded &&
        reloadOverlayHit &&
        runtimeErrors.length === 0 &&
        !second.state.abortReason,
      consoleTail: logs.slice(-120),
    };
  } catch (err) {
    summary = {
      url: opts.url,
      browser: opts.browser,
      error: err && err.stack || String(err),
      state: await readState(page).catch(() => null),
      consoleTail: logs.slice(-120),
      pass: false,
    };
  }

  if (opts.artifactDir) {
    fs.writeFileSync(path.join(opts.artifactDir, 'overlay-smoke-console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'overlay-smoke-summary.json'), JSON.stringify(summary, null, 2));
  }

  await browser.close();
  console.log(JSON.stringify(summary, null, 2));
  process.exitCode = summary.pass ? 0 : 2;
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
