#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');
const { chromium } = require('playwright');

function parseArgs(argv) {
  const opts = {
    durationMs: 30000,
    intervalMs: 5000,
    desktopTimeoutMs: 90000,
    stopAfterMs: -1,
    artifactDir: '',
  };
  const rest = [...argv];
  opts.url = rest.shift();
  while (rest.length) {
    const key = rest.shift();
    const value = rest.shift();
    if (key === '--duration-ms') opts.durationMs = Number(value);
    else if (key === '--interval-ms') opts.intervalMs = Number(value);
    else if (key === '--desktop-timeout-ms') opts.desktopTimeoutMs = Number(value);
    else if (key === '--stop-after-ms') opts.stopAfterMs = Number(value);
    else if (key === '--artifact-dir') opts.artifactDir = value;
    else throw new Error(`unknown argument: ${key}`);
  }
  if (!opts.url) {
    throw new Error('usage: win10-post-desktop-profile.js URL [--duration-ms MS] [--interval-ms MS] [--desktop-timeout-ms MS] [--stop-after-ms MS] [--artifact-dir DIR]');
  }
  return opts;
}

const clkTck = Number(execFileSync('getconf', ['CLK_TCK'], {
  encoding: 'utf8',
}).trim()) || 100;

function procPids() {
  return fs.readdirSync('/proc')
    .filter(name => /^\d+$/.test(name))
    .map(Number);
}

function readProc(pid) {
  try {
    const stat = fs.readFileSync(`/proc/${pid}/stat`, 'utf8');
    const rparen = stat.lastIndexOf(')');
    const rest = stat.slice(rparen + 2).split(' ');
    const cmdline = fs.readFileSync(`/proc/${pid}/cmdline`, 'utf8')
      .replace(/\0/g, ' ')
      .trim();
    return {
      pid,
      ppid: Number(rest[1]),
      ticks: Number(rest[11]) + Number(rest[12]),
      rssBytes: Number(rest[21]) * 4096,
      cmdline,
    };
  } catch {
    return null;
  }
}

function listChildren(rootPid) {
  const byParent = new Map();
  for (const proc of procPids().map(readProc).filter(Boolean)) {
    if (!byParent.has(proc.ppid)) {
      byParent.set(proc.ppid, []);
    }
    byParent.get(proc.ppid).push(proc.pid);
  }
  const out = [];
  const stack = [rootPid];
  while (stack.length) {
    for (const child of byParent.get(stack.pop()) || []) {
      out.push(child);
      stack.push(child);
    }
  }
  return out;
}

function processKind(proc) {
  if (/--type=renderer/.test(proc.cmdline)) return 'renderer';
  if (/--type=gpu-process/.test(proc.cmdline)) return 'gpu';
  if (/--type=utility/.test(proc.cmdline)) return 'utility';
  if (/--type=zygote/.test(proc.cmdline)) return 'zygote';
  return 'browser';
}

function processSnapshot() {
  const procs = [process.pid, ...listChildren(process.pid)]
    .map(readProc)
    .filter(Boolean)
    .filter(proc => /chrom|chrome|node|playwright/i.test(proc.cmdline));
  const totals = {};
  for (const proc of procs) {
    const kind = proc.pid === process.pid ? 'node' : processKind(proc);
    totals[kind] ??= { ticks: 0, rssBytes: 0, pids: [] };
    totals[kind].ticks += proc.ticks;
    totals[kind].rssBytes += proc.rssBytes;
    totals[kind].pids.push(proc.pid);
  }
  return { at: Date.now(), totals, procs };
}

function cpuDelta(before, after) {
  const out = {};
  for (const [kind, now] of Object.entries(after.totals)) {
    const old = before.totals[kind] || { ticks: 0, rssBytes: 0, pids: [] };
    out[kind] = {
      cpuPctOneCore: ((now.ticks - old.ticks) / clkTck) /
        ((after.at - before.at) / 1000) * 100,
      rssMiB: now.rssBytes / 1048576,
      pids: now.pids,
    };
  }
  return out;
}

function rendererPid(snapshot) {
  return snapshot.procs.find(proc => /--type=renderer/.test(proc.cmdline))?.pid || null;
}

function readThreadSnapshot(pid) {
  const out = {};
  if (!pid) return out;
  let tids;
  try {
    tids = fs.readdirSync(`/proc/${pid}/task`)
      .filter(name => /^\d+$/.test(name))
      .map(Number);
  } catch {
    return out;
  }
  for (const tid of tids) {
    try {
      const stat = fs.readFileSync(`/proc/${pid}/task/${tid}/stat`, 'utf8');
      const lparen = stat.indexOf('(');
      const rparen = stat.lastIndexOf(')');
      const rest = stat.slice(rparen + 2).split(' ');
      out[tid] = {
        tid,
        comm: stat.slice(lparen + 1, rparen),
        wchan: fs.readFileSync(`/proc/${pid}/task/${tid}/wchan`, 'utf8').trim(),
        ticks: Number(rest[11]) + Number(rest[12]),
      };
    } catch {
    }
  }
  return out;
}

function threadDelta(before, after, elapsedMs) {
  return Object.values(after)
    .map(thread => {
      const old = before[thread.tid] || { ticks: thread.ticks };
      return {
        tid: thread.tid,
        comm: thread.comm,
        wchan: thread.wchan,
        cpuPctOneCore: ((thread.ticks - old.ticks) / clkTck) /
          (elapsedMs / 1000) * 100,
      };
    })
    .sort((a, b) => b.cpuPctOneCore - a.cpuPctOneCore)
    .slice(0, 20);
}

async function readState(page) {
  return page.evaluate(() => ({
    status: document.getElementById('status')?.textContent || '',
    canvasUpdates: globalThis.__qemuWasm64CanvasUpdates || 0,
    blockStats: globalThis.__qemuWasm64BlockStats ?
      JSON.parse(JSON.stringify(globalThis.__qemuWasm64BlockStats)) : null,
    migrationStats: globalThis.__qemuWasm64MigrationStats ?
      JSON.parse(JSON.stringify(globalThis.__qemuWasm64MigrationStats)) : null,
    qmpContinue: globalThis.__qemuWasm64QmpContinue || null,
    abortReason: globalThis.__qemuWasm64AbortReason || null,
    exitStatus: Object.prototype.hasOwnProperty.call(globalThis, '__qemuWasm64ExitStatus') ?
      globalThis.__qemuWasm64ExitStatus : null,
    outputTail: (globalThis.__qemuWasm64Output || '').slice(-2048),
  }));
}

async function canvasMetrics(page) {
  return page.evaluate(() => {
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
    for (let i = 0; i < data.length; i += 4) {
      const lum = (data[i] * 299 + data[i + 1] * 587 + data[i + 2] * 114) / 1000;
      lumTotal += lum;
      if (lum < 24) dark++;
    }
    const pixels = data.length / 4;
    return {
      width: canvas.width,
      height: canvas.height,
      avgLum: lumTotal / pixels,
      darkPercent: dark / pixels,
    };
  });
}

function isDesktopLike(metrics) {
  return !!metrics &&
    metrics.width >= 1024 &&
    metrics.height >= 768 &&
    metrics.avgLum >= 40 &&
    metrics.darkPercent <= 0.60;
}

function firstBlockBackend(state) {
  const backends = state?.blockStats?.backends || {};
  return Object.keys(backends).sort().map(name => [name, backends[name]])[0] || [null, null];
}

function blockDelta(beforeState, afterState) {
  const [name, before] = firstBlockBackend(beforeState);
  const [, after] = firstBlockBackend(afterState);
  if (!name || !after) return null;
  const fields = [
    'reads',
    'readBytes',
    'rangeFetches',
    'rangeBytes',
    'writes',
    'writeBytes',
    'errorCount',
    'totalLatencyMs',
  ];
  const delta = { name, final: after };
  for (const field of fields) {
    delta[field] = Number(after[field] || 0) - Number(before?.[field] || 0);
  }
  return delta;
}

async function main() {
  const opts = parseArgs(process.argv.slice(2));
  if (opts.artifactDir) {
    fs.mkdirSync(opts.artifactDir, { recursive: true });
  }

  const browser = await chromium.launch({ headless: true });
  const page = await browser.newPage({ viewport: { width: 1280, height: 900 } });
  const logs = [];
  page.on('console', msg => logs.push(`${msg.type()}: ${msg.text()}`));
  page.on('pageerror', err => logs.push(`pageerror: ${err.message}`));

  let summary;
  try {
    await page.goto(opts.url, { waitUntil: 'domcontentloaded', timeout: 30000 });
    const bootStart = Date.now();
    let desktop = null;
    while (Date.now() - bootStart <= opts.desktopTimeoutMs) {
      await page.waitForTimeout(1000);
      const state = await readState(page);
      const metrics = await canvasMetrics(page);
      if (state.abortReason || state.exitStatus !== null) {
        break;
      }
      if (isDesktopLike(metrics)) {
        desktop = {
          elapsedMs: Date.now() - bootStart,
          state,
          metrics,
        };
        break;
      }
    }
    if (!desktop) {
      throw new Error('desktop not reached');
    }

    if (opts.stopAfterMs >= 0) {
      await page.waitForTimeout(opts.stopAfterMs);
      await page.evaluate(() => {
        const command = '{"execute":"stop"}\n';
        if (globalThis.__qemuWasm64SendPtyTextAll) {
          globalThis.__qemuWasm64SendPtyTextAll(command);
        } else {
          globalThis.__qemuWasm64SendPtyText?.(command);
        }
      });
      await page.waitForTimeout(2000);
    }

    const profileStartState = await readState(page);
    const samples = [];
    let previousProc = processSnapshot();
    let previousThreads = readThreadSnapshot(rendererPid(previousProc));
    while ((samples.at(-1)?.elapsedMs || 0) < opts.durationMs) {
      const waitMs = Math.min(opts.intervalMs, opts.durationMs - (samples.at(-1)?.elapsedMs || 0));
      await page.waitForTimeout(waitMs);
      const elapsedMs = (samples.at(-1)?.elapsedMs || 0) + waitMs;
      const proc = processSnapshot();
      const rpid = rendererPid(proc);
      const threads = readThreadSnapshot(rpid);
      const state = await readState(page);
      samples.push({
        elapsedMs,
        state,
        metrics: await canvasMetrics(page),
        cpu: cpuDelta(previousProc, proc),
        rendererPid: rpid,
        topThreads: threadDelta(previousThreads, threads, waitMs),
      });
      previousProc = proc;
      previousThreads = threads;
    }

    const finalState = samples.at(-1)?.state || await readState(page);
    summary = {
      url: opts.url,
      durationMs: opts.durationMs,
      intervalMs: opts.intervalMs,
      stopAfterMs: opts.stopAfterMs,
      desktopReady: true,
      desktop,
      profileStartState,
      finalState,
      ioDelta: blockDelta(profileStartState, finalState),
      runtimeErrors: logs.filter(line =>
        /\bAborted\b|pageerror:|uncaught|runtime exited|\[qemu-abort\]/i.test(line)),
      consoleTail: logs.slice(-120),
      samples,
      pass: samples.length > 0 && !finalState.abortReason,
    };
    if (opts.artifactDir) {
      await page.screenshot({ path: path.join(opts.artifactDir, 'final.png'), fullPage: true });
    }
  } catch (err) {
    summary = {
      url: opts.url,
      error: err && err.stack || String(err),
      state: await readState(page).catch(() => null),
      consoleTail: logs.slice(-120),
      pass: false,
    };
  }

  if (opts.artifactDir) {
    fs.writeFileSync(
      path.join(opts.artifactDir, 'post-desktop-profile-summary.json'),
      JSON.stringify(summary, null, 2));
  }
  await browser.close();
  console.log(JSON.stringify(summary, null, 2));
  process.exitCode = summary.pass ? 0 : 2;
}

main().catch(err => {
  console.error(err && err.stack || err);
  process.exit(1);
});
