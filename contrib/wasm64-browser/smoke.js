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
    maxRootPromptMs: 0,
    artifactDir: '',
    expectLogRegex: [],
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--browser') opts.browser = value;
    else if (key === '--timeout-ms') opts.timeoutMs = Number(value);
    else if (key === '--prompt-timeout-ms') opts.promptTimeoutMs = Number(value);
    else if (key === '--max-root-prompt-ms') opts.maxRootPromptMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else if (key === '--expect-log-regex') opts.expectLogRegex.push(value);
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: smoke.js URL [--browser chromium|firefox] [--timeout-ms MS] [--artifact-dir DIR]');
  }
  return opts;
}

function parseOpStats(logs) {
  const ops = new Map();

  for (const line of logs) {
    const m = line.match(
      /\[wasm64-op-stats\] op=([^ ]+) gen=(\d+) tci_exec=(\d+) wasm_exec=(\d+)/,
    );
    if (!m) {
      continue;
    }
    ops.set(m[1], {
      op: m[1],
      gen: Number(m[2]),
      tciExec: Number(m[3]),
      wasmExec: Number(m[4]),
    });
  }

  const rows = Array.from(ops.values());
  const byGenerated = [...rows]
    .filter(row => row.gen)
    .sort((a, b) => b.gen - a.gen || a.op.localeCompare(b.op))
    .slice(0, 40);
  const byExecuted = [...rows]
    .filter(row => row.tciExec || row.wasmExec)
    .sort((a, b) => {
      const ae = a.tciExec + a.wasmExec;
      const be = b.tciExec + b.wasmExec;
      return be - ae || a.op.localeCompare(b.op);
    })
    .slice(0, 40);

  return {
    ops: rows.sort((a, b) => a.op.localeCompare(b.op)),
    topGenerated: byGenerated,
    topExecuted: byExecuted,
  };
}

function formatOpStats(stats) {
  const lines = [];

  lines.push('top generated ops');
  for (const row of stats.topGenerated) {
    lines.push(`${row.op} gen=${row.gen} tci_exec=${row.tciExec} wasm_exec=${row.wasmExec}`);
  }
  lines.push('');
  lines.push('top executed ops');
  for (const row of stats.topExecuted) {
    lines.push(`${row.op} gen=${row.gen} tci_exec=${row.tciExec} wasm_exec=${row.wasmExec}`);
  }
  return `${lines.join('\n')}\n`;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  const browserType = opts.browser === 'firefox' ? firefox : chromium;
  const browser = await browserType.launch({ headless: true });
  const page = await browser.newPage();
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));
  let readTerminal = async () => '';
  let support = null;
  let terminalTextForStats = '';
  const terminalSnapshots = [];

  const writeArtifacts = async (summary) => {
    if (!opts.artifactDir) return summary;

    fs.mkdirSync(opts.artifactDir, { recursive: true });
    const screenshotPath = path.join(opts.artifactDir, 'screenshot.png');
    const terminalPath = path.join(opts.artifactDir, 'terminal.txt');
    const terminalHistoryPath = path.join(opts.artifactDir, 'terminal-history.txt');
    const consolePath = path.join(opts.artifactDir, 'console.txt');
    const opStatsJsonPath = path.join(opts.artifactDir, 'op-stats.json');
    const opStatsTextPath = path.join(opts.artifactDir, 'op-stats.txt');
    const summaryPath = path.join(opts.artifactDir, 'summary.json');

    try {
      await page.screenshot({ path: screenshotPath, fullPage: true });
      summary.screenshotPath = screenshotPath;
    } catch (e) {
      summary.screenshotError = e.message;
    }
    try {
      const terminalText = await readTerminal();
      terminalTextForStats = terminalText;
      fs.writeFileSync(terminalPath, terminalText);
      fs.writeFileSync(terminalHistoryPath, terminalSnapshots.join('\n\f\n'));
      summary.terminalPath = terminalPath;
      summary.terminalHistoryPath = terminalHistoryPath;
      summary.terminalTail = terminalText.slice(-3000);
    } catch (e) {
      summary.terminalArtifactError = e.message;
    }
    fs.writeFileSync(consolePath, logs.join('\n'));
    summary.consolePath = consolePath;
    const opStats = parseOpStats([
      ...logs,
      ...terminalTextForStats.split(/\r?\n/),
    ]);
    if (opStats.ops.length) {
      fs.writeFileSync(opStatsJsonPath, JSON.stringify(opStats, null, 2));
      fs.writeFileSync(opStatsTextPath, formatOpStats(opStats));
      summary.opStatsPath = opStatsJsonPath;
      summary.opStatsTextPath = opStatsTextPath;
      summary.opStatsCount = opStats.ops.length;
      summary.opStatsTopGenerated = opStats.topGenerated.slice(0, 10);
      summary.opStatsTopExecuted = opStats.topExecuted.slice(0, 10);
    }
    fs.writeFileSync(summaryPath, JSON.stringify(summary, null, 2));
    summary.summaryPath = summaryPath;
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
      if (typeof window.__qemuWasm64Output === 'string' &&
          window.__qemuWasm64Output.length) {
        return window.__qemuWasm64Output;
      }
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
        if (!terminalSnapshots.length ||
            terminalSnapshots[terminalSnapshots.length - 1] !== text) {
          terminalSnapshots.push(text);
        }
        if (regex.test(text)) return { matched: true, text };
        await page.waitForTimeout(1000);
      }
      return { matched: false, text };
    };

    const startMs = Date.now();
    let result = await waitUntil(/Please press Enter to activate this console\.|(?:^|\n)\s*(?:~|\/)\s*#\s*$/m, opts.timeoutMs);
    if (/Please press Enter to activate this console\./i.test(result.text)) {
      await page.keyboard.press('Enter');
    }
    result = await waitUntil(/(?:^|\n)\s*(?:~|\/)\s*#\s*$/m, opts.promptTimeoutMs);
    const rootPromptMs = result.matched ? Date.now() - startMs : null;
    const withinRootPromptLimit = !opts.maxRootPromptMs ||
      (rootPromptMs !== null && rootPromptMs <= opts.maxRootPromptMs);
    const combinedLogText = `${logs.join('\n')}\n${terminalSnapshots.join('\n')}\n${result.text}`;
    const expectedLogs = opts.expectLogRegex.map(pattern => ({
      pattern,
      matched: new RegExp(pattern, 'm').test(combinedLogText),
    }));
    const expectedLogsMatched = expectedLogs.every(item => item.matched);

    const summary = {
      url: opts.url,
      browser: opts.browser,
      support,
      rootPrompt: result.matched,
      rootPromptMs,
      maxRootPromptMs: opts.maxRootPromptMs || null,
      expectedLogs,
      terminalTail: result.text.slice(-3000),
      consoleTail: logs.slice(-80),
    };
    await writeArtifacts(summary);
    console.log(JSON.stringify(summary, null, 2));
    process.exitCode = result.matched && withinRootPromptLimit && expectedLogsMatched ? 0 : 2;
  } catch (e) {
    const summary = {
      url: opts.url,
      browser: opts.browser,
      support,
      rootPrompt: false,
      rootPromptMs: null,
      maxRootPromptMs: opts.maxRootPromptMs || null,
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
