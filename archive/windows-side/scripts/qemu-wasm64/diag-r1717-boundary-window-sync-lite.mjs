import { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const { chromium } = require(
  '/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules/playwright');

const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
const sampleCount = Number(process.env.DIAG_SAMPLE_COUNT || 45);
const sampleIntervalMs = Number(process.env.DIAG_SAMPLE_INTERVAL_MS || 1000);
const startedAt = Date.now();

const browser = await chromium.launch({ headless: true });
const page = await browser.newPage({ viewport: { width: 1280, height: 800 } });
const errors = [];

page.on('pageerror', error => {
  errors.push(`pageerror: ${String(error?.stack || error)}`);
});
page.on('console', message => {
  if (message.type() === 'error' || message.type() === 'warning') {
    errors.push(`console ${message.type()}: ${message.text()}`);
  }
});
page.on('crash', () => {
  errors.push('page-crash');
});

try {
  await page.goto(process.env.DIAG_URL, {
    waitUntil: 'domcontentloaded',
    timeout: 120000,
  });
  console.log(JSON.stringify({
    event: 'goto-ok',
    elapsedMs: Date.now() - startedAt,
  }));
} catch (error) {
  console.log(JSON.stringify({
    event: 'goto-error',
    elapsedMs: Date.now() - startedAt,
    error: String(error?.stack || error),
    errors,
  }));
  await browser.close().catch(() => {});
  process.exit(1);
}

for (let i = 0; i < sampleCount; i++) {
  const snap = await page.evaluate(() => {
    const canvas = document.querySelector('#display');
    const box = canvas ? canvas.getBoundingClientRect() : null;
    const runtime =
      globalThis.qemuWasm64Runtime ||
      globalThis.__qemuWasm64Runtime ||
      null;
    return {
      title: document.title,
      hasDisplay: Boolean(canvas),
      box: box ? {
        x: box.x,
        y: box.y,
        width: box.width,
        height: box.height,
      } : null,
      bodyText: (document.body?.innerText || '').slice(0, 120),
      runtimeKeys: runtime ? Object.keys(runtime).slice(0, 20) : null,
      display: runtime?.display || null,
      worker: runtime?.worker ? 'present' : null,
    };
  }).catch(error => ({
    evalError: String(error?.stack || error),
  }));

  console.log(JSON.stringify({
    event: 'sample',
    elapsedMs: Date.now() - startedAt,
    snap,
    errors: errors.slice(-8),
  }));

  if (snap?.box?.width > 1 && snap?.box?.height > 1 &&
      Number(snap?.display?.updates || 0) > 0) {
    break;
  }
  await sleep(sampleIntervalMs);
}

await browser.close();
