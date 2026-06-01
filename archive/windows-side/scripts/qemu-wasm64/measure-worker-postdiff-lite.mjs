import fs from 'node:fs';
import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(
  '/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules/playwright');

const url = process.env.MEASURE_URL;
const outFile = process.argv[2];
const caseName = process.env.MEASURE_CASE || 'worker-postdiff-lite';
const preClickMs = Number(process.env.MEASURE_PRE_CLICK_MS || 20000);
const afterDisplayDelayMs = Number(process.env.MEASURE_AFTER_DISPLAY_DELAY_MS || 1000);
const timeoutMs = Number(process.env.MEASURE_TIMEOUT_MS || 45000);
const sampleMs = Number(process.env.MEASURE_SAMPLE_MS || 500);

if (!url || !outFile) {
  console.error('usage: MEASURE_URL=... node measure-worker-postdiff-lite.mjs out.json');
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
      wasmTb: globalThis.__qemuWasm64WasmTbStats || null,
      runtime: globalThis.__qemuWasm64WorkerRuntime || null,
      tcg: globalThis.__qemuWasm64TcgStats || null,
      display: globalThis.__qemuWasm64DisplayStats || null,
    });
  });
}

async function pageSnapshot(page) {
  return page.evaluate(() => {
    const display = document.getElementById('display');
    const rect = display ? display.getBoundingClientRect() : null;
    return JSON.parse(JSON.stringify({
      at: Date.now(),
      state: document.getElementById('state')?.textContent || null,
      runtime: globalThis.__qemuWasm64WorkerRuntime || null,
      displayRect: rect ? {
        x: rect.x,
        y: rect.y,
        width: rect.width,
        height: rect.height,
      } : null,
    }));
  });
}

async function clickPrimarySurface(page) {
  const selectors = ['#display', 'canvas', '#screen', 'body'];
  for (const selector of selectors) {
    const handle = await page.$(selector);
    if (!handle) {
      continue;
    }
    const box = await handle.boundingBox();
    if (box && box.width > 1 && box.height > 1) {
      await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
      return { selector, x: box.x + box.width / 2, y: box.y + box.height / 2 };
    }
  }
  await page.mouse.click(512, 384);
  return { selector: 'fallback', x: 512, y: 384 };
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

const startedAt = Date.now();
let click = null;
const samples = [];
let finalSnapshot = null;
let finalPageSnapshot = null;

try {
  await page.goto(url, { waitUntil: 'domcontentloaded', timeout: 120000 });
  const worker = await waitForWorker(page, 60000);
  if (!worker) {
    throw new Error('worker did not appear');
  }

  try {
    await page.waitForFunction(() => {
      const runtime = globalThis.__qemuWasm64WorkerRuntime || {};
      const display = runtime.display || {};
      const canvas = document.getElementById('display');
      const rect = canvas ? canvas.getBoundingClientRect() : null;
      return display.updates > 0 && rect && rect.width > 1 && rect.height > 1;
    }, { timeout: preClickMs });
  } catch {
    await sleep(preClickMs);
  }
  await sleep(afterDisplayDelayMs);
  click = await clickPrimarySurface(page);

  const until = Date.now() + timeoutMs;
  while (Date.now() < until) {
    const snapshot = await workerSnapshot(worker);
    samples.push({
      worker: snapshot,
      page: await pageSnapshot(page),
    });
    await sleep(sampleMs);
  }
  finalSnapshot = await workerSnapshot(worker);
  finalPageSnapshot = await pageSnapshot(page);
} finally {
  await browser.close();
}

const result = {
  createdAt: new Date().toISOString(),
  caseName,
  url,
  preClickMs,
  afterDisplayDelayMs,
  timeoutMs,
  sampleMs,
  elapsedMs: Date.now() - startedAt,
  click,
  errors,
  samples,
  finalSnapshot,
  finalPageSnapshot,
};

fs.writeFileSync(outFile, `${JSON.stringify(result, null, 2)}\n`);
console.log(outFile);
