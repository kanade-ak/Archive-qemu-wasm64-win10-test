#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { chromium, firefox } = require('playwright');

function parseArgs(argv) {
  const opts = {
    browser: 'chromium',
    timeoutMs: 300000,
    promptTimeoutMs: 60000,
    soakMs: 300000,
    sampleMs: 60000,
    artifactDir: '',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--timeout-ms') opts.timeoutMs = Number(value);
    else if (key === '--prompt-timeout-ms') opts.promptTimeoutMs = Number(value);
    else if (key === '--soak-ms') opts.soakMs = Number(value);
    else if (key === '--sample-ms') opts.sampleMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: soak.js URL [--browser chromium|firefox] [--soak-ms MS] [--artifact-dir DIR]');
  }
  return opts;
}

function parseOpStats(lines) {
  const ops = new Map();
  for (const line of lines) {
    const m = line.match(/\[wasm64-op-stats\] op=([^ ]+) gen=(\d+) tci_exec=(\d+) wasm_exec=(\d+)/);
    if (!m) continue;
    ops.set(m[1], {
      op: m[1],
      gen: Number(m[2]),
      tciExec: Number(m[3]),
      wasmExec: Number(m[4]),
    });
  }
  const rows = Array.from(ops.values()).sort((a, b) => a.op.localeCompare(b.op));
  return {
    ops: rows,
    topGenerated: [...rows].filter(r => r.gen).sort((a, b) => b.gen - a.gen).slice(0, 20),
    topExecuted: [...rows]
      .filter(r => r.tciExec || r.wasmExec)
      .sort((a, b) => (b.tciExec + b.wasmExec) - (a.tciExec + a.wasmExec))
      .slice(0, 20),
  };
}

function summarizeSeries(samples, name, pick) {
  const rows = samples
    .map(sample => ({
      elapsedMs: sample.elapsedMs,
      value: pick(sample),
    }))
    .filter(row => Number.isFinite(row.value));
  if (!rows.length) {
    return null;
  }
  const values = rows.map(row => row.value);
  const first = rows[0];
  const last = rows[rows.length - 1];
  return {
    name,
    count: rows.length,
    first: first.value,
    firstElapsedMs: first.elapsedMs,
    last: last.value,
    lastElapsedMs: last.elapsedMs,
    min: Math.min(...values),
    max: Math.max(...values),
    delta: last.value - first.value,
    range: Math.max(...values) - Math.min(...values),
  };
}

function summarizeSamples(samples) {
  const metrics = [
    ['nodeRss', sample => sample.nodeMemory?.rss],
    ['nodeHeapUsed', sample => sample.nodeMemory?.heapUsed],
    ['nodeHeapTotal', sample => sample.nodeMemory?.heapTotal],
    ['browserJSHeapUsed', sample => sample.browserMetrics?.JSHeapUsedSize],
    ['browserJSHeapTotal', sample => sample.browserMetrics?.JSHeapTotalSize],
    ['browserNodes', sample => sample.browserMetrics?.Nodes],
    ['browserDocuments', sample => sample.browserMetrics?.Documents],
    ['terminalBytes', sample => sample.terminalBytes],
    ['consoleLines', sample => sample.consoleLines],
  ];
  const out = {};
  for (const [name, pick] of metrics) {
    const summary = summarizeSeries(samples, name, pick);
    if (summary) {
      out[name] = summary;
    }
  }
  return out;
}

function findSignatures(text, logs) {
  const joined = `${text}\n${logs.join('\n')}`;
  const patterns = [
    ['kernel-bug', /\bkernel BUG\b|------------\[ cut here \]------------/i],
    ['kernel-panic', /\bKernel panic\b|not syncing:/i],
    ['page-fault', /\bpage fault\b|BUG: unable to handle page fault|Oops:/i],
    ['wasm-linkerror', /LinkError:/i],
    ['wasm-runtimeerror', /RuntimeError:/i],
    ['emscripten-abort', /Aborted\(/i],
    ['browser-pageerror', /pageerror:/i],
  ];
  return patterns.filter(([, re]) => re.test(joined)).map(([name]) => name);
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage();
  const logs = [];
  const samples = [];
  let support = null;
  let cdp = null;

  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));

  const readTerminal = async () => page.evaluate(() => {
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

  const waitUntil = async (regex, timeoutMs) => {
    const deadline = Date.now() + timeoutMs;
    let text = '';
    while (Date.now() < deadline) {
      text = await readTerminal();
      if (regex.test(text)) return { matched: true, text };
      await page.waitForTimeout(1000);
    }
    return { matched: false, text };
  };

  const collectSample = async (phase, startMs) => {
    const elapsedMs = Date.now() - startMs;
    const terminalText = await readTerminal().catch(() => '');
    let browserMetrics = {};
    if (cdp) {
      try {
        const metrics = await cdp.send('Performance.getMetrics');
        browserMetrics = Object.fromEntries(metrics.metrics.map(m => [m.name, m.value]));
      } catch (_) {
        browserMetrics = {};
      }
    }
    let pageMetrics = {};
    try {
      pageMetrics = await page.evaluate(() => {
        return {
          status: document.querySelector('#status')?.textContent || '',
          terminalChars: window.__qemuWasm64Xterm?.buffer?.active?.length || null,
        };
      });
    } catch (_) {
      pageMetrics = {};
    }
    const nodeMemory = process.memoryUsage();
    samples.push({
      phase,
      elapsedMs,
      isoTime: new Date().toISOString(),
      terminalBytes: Buffer.byteLength(terminalText),
      consoleLines: logs.length,
      nodeMemory,
      browserMetrics,
      pageMetrics,
      signatures: findSignatures(terminalText, logs),
    });
  };

  const writeArtifacts = async (summary) => {
    if (!opts.artifactDir) return;
    fs.mkdirSync(opts.artifactDir, { recursive: true });
    const terminalText = await readTerminal().catch(() => '');
    fs.writeFileSync(path.join(opts.artifactDir, 'terminal.txt'), terminalText);
    fs.writeFileSync(path.join(opts.artifactDir, 'console.txt'), logs.join('\n'));
    fs.writeFileSync(path.join(opts.artifactDir, 'samples.json'), JSON.stringify(samples, null, 2));
    fs.writeFileSync(
      path.join(opts.artifactDir, 'samples.tsv'),
      [
        'elapsed_ms\tphase\tnode_rss\tnode_heap_used\tjs_heap_used\tjs_heap_total\tterminal_bytes\tconsole_lines\tsignatures',
        ...samples.map(s => [
          s.elapsedMs,
          s.phase,
          s.nodeMemory.rss,
          s.nodeMemory.heapUsed,
          s.browserMetrics.JSHeapUsedSize || '',
          s.browserMetrics.JSHeapTotalSize || '',
          s.terminalBytes,
          s.consoleLines,
          s.signatures.join(','),
        ].join('\t')),
      ].join('\n') + '\n',
    );
    const opStats = parseOpStats([...logs, ...terminalText.split(/\r?\n/)]);
    if (opStats.ops.length) {
      fs.writeFileSync(path.join(opts.artifactDir, 'op-stats.json'), JSON.stringify(opStats, null, 2));
      summary.opStatsTopGenerated = opStats.topGenerated.slice(0, 10);
      summary.opStatsTopExecuted = opStats.topExecuted.slice(0, 10);
    }
    summary.accounting = summarizeSamples(samples);
    summary.terminalPath = path.join(opts.artifactDir, 'terminal.txt');
    summary.consolePath = path.join(opts.artifactDir, 'console.txt');
    summary.samplesPath = path.join(opts.artifactDir, 'samples.json');
    summary.samplesTsvPath = path.join(opts.artifactDir, 'samples.tsv');
    summary.opStatsCount = opStats.ops.length;
    summary.summaryPath = path.join(opts.artifactDir, 'summary.json');
    fs.writeFileSync(summary.summaryPath, JSON.stringify(summary, null, 2));
    try {
      await page.screenshot({ path: path.join(opts.artifactDir, 'screenshot.png'), fullPage: true });
    } catch (_) {}
  };

  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    support = await page.evaluate(() => ({
      crossOriginIsolated,
      sharedArrayBuffer: typeof SharedArrayBuffer !== 'undefined',
    }));
    if (opts.browser === 'chromium') {
      cdp = await page.context().newCDPSession(page);
      await cdp.send('Performance.enable').catch(() => {});
    }
    await page.waitForSelector('.xterm-rows', { timeout: 30000 });
    await page.click('#terminal');

    const startMs = Date.now();
    let result = await waitUntil(/Please press Enter to activate this console\.|(?:^|\n)\s*(?:~|\/)\s*#\s*$/m, opts.timeoutMs);
    if (/Please press Enter to activate this console\./i.test(result.text)) {
      await page.keyboard.press('Enter');
    }
    result = await waitUntil(/(?:^|\n)\s*(?:~|\/)\s*#\s*$/m, opts.promptTimeoutMs);
    const rootPromptMs = result.matched ? Date.now() - startMs : null;
    await collectSample('prompt', startMs);

    const soakDeadline = Date.now() + opts.soakMs;
    while (Date.now() < soakDeadline) {
      await page.waitForTimeout(Math.min(opts.sampleMs, Math.max(0, soakDeadline - Date.now())));
      await collectSample('soak', startMs);
    }

    const terminalText = await readTerminal();
    const signatures = findSignatures(terminalText, logs);
    const summary = {
      url: opts.url,
      browser: opts.browser,
      support,
      rootPrompt: result.matched,
      rootPromptMs,
      soakMs: opts.soakMs,
      sampleMs: opts.sampleMs,
      sampleCount: samples.length,
      signatures,
      pass: result.matched && signatures.length === 0,
      terminalTail: terminalText.slice(-3000),
      consoleTail: logs.slice(-80),
    };
    await writeArtifacts(summary);
    console.log(JSON.stringify(summary, null, 2));
    process.exitCode = summary.pass ? 0 : 2;
  } catch (e) {
    const summary = {
      url: opts.url,
      browser: opts.browser,
      support,
      rootPrompt: false,
      error: e && e.stack || String(e),
      consoleTail: logs.slice(-80),
      pass: false,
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
