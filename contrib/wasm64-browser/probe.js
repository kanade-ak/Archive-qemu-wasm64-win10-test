#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    runMs: 15000,
    artifactDir: '',
    expectLd2: 'ignore',
    expectSt2: 'ignore',
    expectTexts: [],
    rejectTexts: [],
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--run-ms') opts.runMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else if (key === '--expect-ld2') opts.expectLd2 = value;
    else if (key === '--expect-st2') opts.expectSt2 = value;
    else if (key === '--expect-text') opts.expectTexts.push(value);
    else if (key === '--reject-text') opts.rejectTexts.push(value);
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: probe.js URL [--browser chromium|firefox] [--run-ms MS] [--artifact-dir DIR]');
  }
  for (const key of ['expectLd2', 'expectSt2']) {
    if (!['present', 'absent', 'ignore'].includes(opts[key])) {
      throw new Error(`${key} must be present, absent, or ignore`);
    }
  }
  return opts;
}

function parseOpStats(lines) {
  const ops = new Map();
  for (const line of lines) {
    const m = line.match(
      /\[wasm64-op-stats\] op=([^ ]+) gen=(\d+) tci_exec=(\d+) wasm_exec=(\d+)/,
    );
    if (!m) continue;
    ops.set(m[1], {
      op: m[1],
      gen: Number(m[2]),
      tciExec: Number(m[3]),
      wasmExec: Number(m[4]),
    });
  }
  return Array.from(ops.values()).sort((a, b) => a.op.localeCompare(b.op));
}

function opRow(ops, name) {
  return ops.find(row => row.op === name) || {
    op: name,
    gen: 0,
    tciExec: 0,
    wasmExec: 0,
  };
}

function expectationOk(row, expectation) {
  if (expectation === 'ignore') return true;
  const present = row.gen > 0 && row.wasmExec > 0;
  return expectation === 'present' ? present : !present;
}

function formatTopOps(ops) {
  const rows = [...ops]
    .filter(row => row.gen || row.tciExec || row.wasmExec)
    .sort((a, b) => {
      const ae = a.tciExec + a.wasmExec;
      const be = b.tciExec + b.wasmExec;
      return be - ae || b.gen - a.gen || a.op.localeCompare(b.op);
    })
    .slice(0, 40);
  return `${rows.map(row =>
    `${row.op} gen=${row.gen} tci_exec=${row.tciExec} wasm_exec=${row.wasmExec}`,
  ).join('\n')}\n`;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage();
  const logs = [];
  let readTerminal = async () => '';
  let support = null;

  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));

  const writeArtifacts = async (summary) => {
    if (!opts.artifactDir) return summary;
    fs.mkdirSync(opts.artifactDir, { recursive: true });

    const terminalText = await readTerminal().catch(e => {
      summary.terminalArtifactError = e.message;
      return '';
    });
    const allLines = [...logs, ...terminalText.split(/\r?\n/)];
    const ops = parseOpStats(allLines);

    summary.terminalTail = terminalText.slice(-3000);
    summary.consoleTail = logs.slice(-80);
    summary.opStatsCount = ops.length;
    summary.qemuLd2 = opRow(ops, 'qemu_ld2');
    summary.qemuSt2 = opRow(ops, 'qemu_st2');

    try {
      const screenshotPath = path.join(opts.artifactDir, 'screenshot.png');
      await page.screenshot({ path: screenshotPath, fullPage: true });
      summary.screenshotPath = screenshotPath;
    } catch (e) {
      summary.screenshotError = e.message;
    }

    fs.writeFileSync(path.join(opts.artifactDir, 'terminal.txt'), terminalText);
    fs.writeFileSync(path.join(opts.artifactDir, 'console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'op-stats.json'), JSON.stringify({ ops }, null, 2));
    fs.writeFileSync(path.join(opts.artifactDir, 'op-stats.txt'), formatTopOps(ops));
    fs.writeFileSync(path.join(opts.artifactDir, 'summary.json'), JSON.stringify(summary, null, 2));
    return summary;
  };

  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    support = await page.evaluate(() => ({
      crossOriginIsolated,
      sharedArrayBuffer: typeof SharedArrayBuffer !== 'undefined',
    }));
    await page.waitForSelector('.xterm-rows', { timeout: 30000 });
    await page.click('#terminal');
    readTerminal = async () => page.evaluate(() => {
      const term = window.__qemuWasm64Xterm;
      if (term?.buffer?.active) {
        const buffer = term.buffer.active;
        const lines = [];
        for (let i = 0; i < buffer.length; i++) {
          lines.push(buffer.getLine(i)?.translateToString(true) || '');
        }
        return lines.join('\n');
      }
      return Array.from(document.querySelectorAll('.xterm-rows > div'))
        .map(e => e.textContent || '')
        .join('\n');
    });

    await page.waitForTimeout(opts.runMs);
    const terminalText = await readTerminal();
    const combinedText = `${terminalText}\n${logs.join('\n')}`;
    const ops = parseOpStats(combinedText.split(/\r?\n/));
    const qemuLd2 = opRow(ops, 'qemu_ld2');
    const qemuSt2 = opRow(ops, 'qemu_st2');
    const missingTexts = opts.expectTexts.filter(text => !combinedText.includes(text));
    const rejectedTexts = opts.rejectTexts.filter(text => combinedText.includes(text));
    const ok =
      expectationOk(qemuLd2, opts.expectLd2) &&
      expectationOk(qemuSt2, opts.expectSt2) &&
      missingTexts.length === 0 &&
      rejectedTexts.length === 0;
    const summary = {
      url: opts.url,
      browser: opts.browser,
      runMs: opts.runMs,
      support,
      expectations: {
        qemuLd2: opts.expectLd2,
        qemuSt2: opts.expectSt2,
        texts: opts.expectTexts,
        rejectedTexts: opts.rejectTexts,
      },
      ok,
      qemuLd2,
      qemuSt2,
      missingTexts,
      rejectedTexts,
    };
    await writeArtifacts(summary);
    console.log(JSON.stringify(summary, null, 2));
    process.exitCode = ok ? 0 : 2;
  } catch (e) {
    const summary = {
      url: opts.url,
      browser: opts.browser,
      runMs: opts.runMs,
      support,
      ok: false,
      error: e && e.stack || String(e),
      consoleTail: logs.slice(-80),
    };
    await writeArtifacts(summary);
    console.log(JSON.stringify(summary, null, 2));
    process.exitCode = 1;
  } finally {
    await browser.close();
  }
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
