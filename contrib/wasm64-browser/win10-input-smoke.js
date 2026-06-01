#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    timeoutMs: 120000,
    artifactDir: '',
    sequence: 'all',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--timeout-ms') opts.timeoutMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else if (key === '--sequence') opts.sequence = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  const sequences = [
    'all',
    'mouse',
    'keys',
    'enter',
    'escape',
    'tab',
    'alt',
    'alt-tab',
  ];
  if (!sequences.includes(opts.sequence)) {
    throw new Error(`unknown sequence: ${opts.sequence}`);
  }
  if (!opts.url) {
    throw new Error(`usage: win10-input-smoke.js URL [--browser chromium|firefox] [--timeout-ms MS] [--sequence ${sequences.join('|')}] [--artifact-dir DIR]`);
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
    canvasLastUpdate: globalThis.__qemuWasm64CanvasLastUpdate || null,
    lazyFetchStats: (() => {
      const stats = globalThis.__qemuWasm64LazyFetchStats || globalThis.Module?.lazyFileStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    lazyOverlay: (() => {
      const stats = globalThis.__qemuWasm64LazyOverlay;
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
    mouseEvents: globalThis.__qemuWasm64MouseEvents || 0,
    lastMouse: globalThis.__qemuWasm64LastMouse || null,
    mouseMode: globalThis.__qemuWasm64MouseMode || null,
    keyEvents: globalThis.__qemuWasm64KeyEvents || 0,
    lastKeyCode: globalThis.__qemuWasm64LastKeyCode || null,
    lastKeyMapped: globalThis.__qemuWasm64LastKeyMapped || null,
    abortReason: globalThis.__qemuWasm64AbortReason || null,
    exitStatus: Object.prototype.hasOwnProperty.call(globalThis, '__qemuWasm64ExitStatus')
      ? globalThis.__qemuWasm64ExitStatus
      : null,
    stdoutTail: (globalThis.__qemuWasm64Stdout || '').slice(-4096),
    outputTail: (globalThis.__qemuWasm64Output || '').slice(-4096),
    stderrTail: (globalThis.__qemuWasm64Stderr || '').slice(-4096),
  }));
}

async function waitForCanvas(page, timeoutMs) {
  const deadline = Date.now() + timeoutMs;
  let state = await readState(page);
  while (Date.now() < deadline) {
    state = await readState(page);
    if (state.canvas &&
        state.canvas.display !== 'none' &&
        state.canvas.width > 0 &&
        state.canvas.height > 0) {
      return state;
    }
    await page.waitForTimeout(1000);
  }
  return state;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));

  let summary;
  try {
    await page.addInitScript(() => {
      globalThis.__qemuWasm64MouseDebug = true;
    });
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    const before = await waitForCanvas(page, opts.timeoutMs);

    if (!before.canvas || before.canvas.display === 'none') {
      throw new Error(`display canvas not ready, status=${before.status}`);
    }

    const box = await page.locator('#display-canvas').boundingBox();
    if (!box) {
      throw new Error('display canvas has no bounding box');
    }

    const center = {
      x: box.x + box.width / 2,
      y: box.y + box.height / 2,
    };
    const runMouse = opts.sequence === 'all' || opts.sequence === 'mouse';
    const runKeys = opts.sequence === 'all' || opts.sequence === 'keys';
    const runEnter = opts.sequence === 'enter';
    const runEscape = opts.sequence === 'escape';
    const runTab = opts.sequence === 'tab';
    const runAlt = opts.sequence === 'alt';
    const runAltTab = opts.sequence === 'all' || opts.sequence === 'alt-tab';

    if (runMouse || runKeys || runEnter || runEscape || runTab || runAlt || runAltTab) {
      await page.mouse.click(center.x, center.y);
    }
    if (runMouse) {
      await page.mouse.move(center.x - 80, center.y - 40);
      await page.mouse.down();
      await page.mouse.move(center.x + 80, center.y + 40, { steps: 8 });
      await page.mouse.up();
    }
    if (runKeys) {
      await page.keyboard.press('Enter');
      await page.keyboard.press('Escape');
      await page.keyboard.press('Tab');
    }
    if (runEnter) {
      await page.keyboard.press('Enter');
    }
    if (runEscape) {
      await page.keyboard.press('Escape');
    }
    if (runTab) {
      await page.keyboard.press('Tab');
    }
    if (runAlt) {
      await page.keyboard.down('Alt');
      await page.keyboard.up('Alt');
    }
    if (runAltTab) {
      await page.keyboard.down('Alt');
      await page.keyboard.press('Tab');
      await page.keyboard.up('Alt');
    }
    await page.waitForTimeout(1000);

    const after = await readState(page);
    const mouseDelta = after.mouseEvents - before.mouseEvents;
    const keyDelta = after.keyEvents - before.keyEvents;
    const runtimeErrors = logs.filter(line =>
      /\bAborted\b|pageerror:|uncaught|runtime exited|\[qemu-abort\]/i.test(line));
    const expectOnlyMouse = opts.sequence === 'mouse';

    summary = {
      url: opts.url,
      browser: opts.browser,
      sequence: opts.sequence,
      before,
      after,
      mouseDelta,
      keyDelta,
      runtimeErrors,
      pass:
        (expectOnlyMouse ? mouseDelta >= 4 : mouseDelta >= 1) &&
        (expectOnlyMouse ? keyDelta === 0 : keyDelta >= 2) &&
        runtimeErrors.length === 0,
      consoleTail: logs.slice(-80),
    };
  } catch (err) {
    summary = {
      url: opts.url,
      browser: opts.browser,
      sequence: opts.sequence,
      error: err && err.stack || String(err),
      state: await readState(page).catch(() => null),
      consoleTail: logs.slice(-80),
      pass: false,
    };
  }

  if (opts.artifactDir) {
    fs.mkdirSync(opts.artifactDir, { recursive: true });
    const screenshotPath = path.join(opts.artifactDir, 'input-smoke.png');
    await page.screenshot({ path: screenshotPath, fullPage: true }).catch(err => {
      summary.screenshotError = err.message;
    });
    summary.screenshotPath = screenshotPath;
    fs.writeFileSync(path.join(opts.artifactDir, 'input-smoke-console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'input-smoke-summary.json'), JSON.stringify(summary, null, 2));
  }

  await browser.close();
  console.log(JSON.stringify(summary, null, 2));
  process.exitCode = summary.pass ? 0 : 2;
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
