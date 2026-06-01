#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    durationMs: 300000,
    intervalMs: 30000,
    artifactDir: '',
    fsLog: '',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--duration-ms') opts.durationMs = Number(value);
    else if (key === '--interval-ms') opts.intervalMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else if (key === '--fs-log') opts.fsLog = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: win10-boot-watch.js URL [--browser chromium|firefox] [--duration-ms MS] [--interval-ms MS] [--artifact-dir DIR] [--fs-log PATH]');
  }
  return opts;
}

async function readState(page, fsLog) {
  return page.evaluate((fsLogPath) => ({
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
    startPrewarm: (() => {
      const stats = globalThis.__qemuWasm64StartPrewarm;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    blockStats: (() => {
      const stats = globalThis.__qemuWasm64BlockStats;
      if (!stats) return null;
      return JSON.parse(JSON.stringify(stats));
    })(),
    mouseMode: globalThis.__qemuWasm64MouseMode || null,
    mouseEvents: globalThis.__qemuWasm64MouseEvents || 0,
    keyEvents: globalThis.__qemuWasm64KeyEvents || 0,
    abortReason: globalThis.__qemuWasm64AbortReason || null,
    exitStatus: Object.prototype.hasOwnProperty.call(globalThis, '__qemuWasm64ExitStatus')
      ? globalThis.__qemuWasm64ExitStatus
      : null,
    stdoutTail: (globalThis.__qemuWasm64Stdout || '').slice(-4096),
    outputTail: (globalThis.__qemuWasm64Output || '').slice(-4096),
    stderrTail: (globalThis.__qemuWasm64Stderr || '').slice(-4096),
    fsLogTail: (() => {
      if (!fsLogPath) return null;
      try {
        const fsApi = typeof Module !== 'undefined' && Module.FS
          ? Module.FS
          : globalThis.Module?.FS;
        if (!fsApi) {
          return { error: 'FS unavailable' };
        }
        const text = fsApi.readFile(fsLogPath, { encoding: 'utf8' });
        return { path: fsLogPath, size: text.length, tail: text.slice(-16384) };
      } catch (err) {
        return { path: fsLogPath, error: String(err) };
      }
    })(),
  }), fsLog);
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

  const samples = [];
  let summary;
  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    const start = Date.now();
    let sampleIndex = 0;
    while (Date.now() - start <= opts.durationMs) {
      await page.waitForTimeout(sampleIndex === 0 ? 1000 : opts.intervalMs);
      const elapsedMs = Date.now() - start;
      const state = await readState(page, opts.fsLog);
      const sample = { elapsedMs, state };
      samples.push(sample);
      if (opts.artifactDir) {
        const base = String(sampleIndex).padStart(3, '0');
        await page.screenshot({
          path: path.join(opts.artifactDir, `${base}-${Math.round(elapsedMs / 1000)}s.png`),
          fullPage: true,
        }).catch(err => {
          sample.screenshotError = err.message;
        });
      }
      sampleIndex++;
      if (state.abortReason || state.exitStatus !== null) {
        break;
      }
    }
    const runtimeErrors = logs.filter(line =>
      /\bAborted\b|pageerror:|uncaught|runtime exited|\[qemu-abort\]/i.test(line));
    const last = samples[samples.length - 1]?.state || await readState(page, opts.fsLog);
    summary = {
      url: opts.url,
      browser: opts.browser,
      durationMs: opts.durationMs,
      intervalMs: opts.intervalMs,
      sampleCount: samples.length,
      last,
      runtimeErrors,
      pass: !!last.canvas &&
        last.canvas.display !== 'none' &&
        last.canvas.width > 0 &&
        last.canvas.height > 0 &&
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
      state: await readState(page, opts.fsLog).catch(() => null),
      consoleTail: logs.slice(-120),
      samples,
      pass: false,
    };
  }

  if (opts.artifactDir) {
    fs.writeFileSync(path.join(opts.artifactDir, 'boot-watch-console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'boot-watch-summary.json'), JSON.stringify(summary, null, 2));
  }

  await browser.close();
  console.log(JSON.stringify(summary, null, 2));
  process.exitCode = summary.pass ? 0 : 2;
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
