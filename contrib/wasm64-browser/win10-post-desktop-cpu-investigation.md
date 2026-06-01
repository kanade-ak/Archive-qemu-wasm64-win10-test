# Windows 10 Post-Desktop CPU Investigation

This note records the investigation of high CPU usage after the Windows 10
browser VM reaches the desktop through the external migration checkpoint path.
It covers the root cause, the adopted mitigations, the measurements, and the
experiments that were rejected.

## Scope

The tested path is the installed Windows 10 browser VM using:

- QEMU wasm64 x86_64 browser build.
- `module-win10-installed.js`.
- `browser-http` block backend for the raw disk.
- `browser-http` QIOChannel for the incoming migration stream.
- Published htdocs:
  `/home/kokoa/src/htdocs-qemu-wasm64-win10-installed`.
- Local server:
  `python3 contrib/wasm64-browser/serve-coop.py --directory /home/kokoa/src/htdocs-qemu-wasm64-win10-installed --port 8910`.

The stable test URL uses the desktop checkpoint pair:

```text
http://127.0.0.1:8910/?memory=2048M&disk_backend=browser-http&disk_url=win10-m1-desktop-external-checkpoint.raw&disk_size=34359738368&drive_format=raw&snapshot=on&block_chunk_mb=4&block_async=1&incoming_backend=browser-http&incoming_url=m1-desktop-external-checkpoint.mig&incoming_size=1280953060&incoming_chunk_mb=16&monitor=none&serial=vc&qmp_cont=1&arg=-qmp&arg=stdio&start_menu_prewarm=0
```

Do not mix this test with the `*-running.raw` / `*-running.mig` pair. That pair
failed with a migration section mismatch during this investigation and is not a
valid comparison point for the CPU measurements below.

## Adopted Changes

### Emscripten poll yield

`util/qemu-timer.c` now has an Emscripten-only opt-in mitigation in
`qemu_poll_ns()`.

Emscripten's browser `poll()` path does not block for QEMU's timeout in this
build. Calls from pthread workers proxy to the browser main thread, check
readiness, and return immediately. QEMU expects `qemu_poll_ns()` to block when
there is no work, so the main loop can become a busy poll loop.

The mitigation is intentionally controlled by environment variables:

- `QEMU_WASM64_POLL_YIELD_US=N`
  - If `g_poll()` returns `0` for a non-zero timeout, sleep for up to `N`
    microseconds.
  - Recommended value from the current measurements: `5000`.
- `QEMU_WASM64_POLL_YIELD_ZERO_US=N`
  - Optional timeout-zero sleep when the VM is not running.
  - Not recommended by default. It did not improve the final CPU result in the
    corrected measurements.
- `QEMU_WASM64_POLL_TRACE=1`
  - Print 5-second counters to stderr:
    `calls`, timeout classes, `ret_zero`, `slept`, and `slept_zero`.

The final implementation uses `emscripten_thread_sleep()`. A direct
`emscripten_futex_wait()` variant was measured, but it did not improve CPU and
is less conservative for QEMU's main pthread.

### Repeated env query parameters

`contrib/wasm64-browser/index.html` now uses `URLSearchParams.getAll('env')`.
Before this fix only the first `env=` query parameter was honored. That made
some earlier multi-env experiments invalid because only
`QEMU_WASM64_POLL_YIELD_US` was active.

Both forms are now supported:

```text
&env=QEMU_WASM64_POLL_YIELD_US=5000&env=QEMU_WASM64_POLL_TRACE=1
```

```text
&env=QEMU_WASM64_POLL_YIELD_US=5000;QEMU_WASM64_POLL_TRACE=1
```

### Post-desktop profiler

`contrib/wasm64-browser/win10-post-desktop-profile.js` measures:

- Desktop reachability from the browser canvas.
- Optional QMP `stop` after the desktop has been reached.
- Renderer process CPU.
- Renderer top threads from `/proc/$pid/task`.
- Block and migration stats exported by the browser integration.
- Final screenshot and JSON summary.

This script is intended for repeated A/B runs rather than a generic smoke test.

## Measurements

Renderer CPU is reported as percent of one host core from the Chromium renderer
process. `STOP` means the script sent QMP `{"execute":"stop"}` after desktop
arrival.

| Run | State | Desktop | Renderer CPU | I/O delta | Artifact |
| --- | --- | ---: | ---: | ---: | --- |
| Current no-yield baseline | STOP | 11.064s | 143.7%, 139.3% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-poll-current-yield0-stop-20260518-r1` |
| `QEMU_WASM64_POLL_YIELD_US=1000` | STOP | 11.065s | 105.4%, 105.4%, 107.2%, 107.8% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-poll-yield1000-stop-20260518-r1` |
| `QEMU_WASM64_POLL_YIELD_US=5000` | STOP | 11.060s | 103.4%, 104.2%, 102.6%, 103.7% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-poll-yield5000-stop-20260518-r1` |
| `YIELD_US=5000`, corrected `ZERO_YIELD_US=5000` | STOP | 11.067s | 104.4%, 107.6% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-poll-trace-yield5000-zero5000-stop-20260518-r2` |
| `YIELD_US=5000`, STOP poll skip experiment | STOP | 11.065s | 105.2%, 106.0% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-poll-trace-stopskip50000-every10-stop-20260518-r1` |
| `YIELD_US=5000`, running | Running | 11.067s | 229.6%, 208.4%, 204.1%, 205.1% | 42 reads / 1.1 MiB | `E:\win\artifacts-win10-ab-poll-yield5000-running-20260518-r1` |
| `YIELD_US=5000`, `Atomics.waitAsync` disabled | STOP | 11.073s | 107.6%, 107.0%, 108.6%, 108.1% | 0 reads / 0 bytes | `E:\win\artifacts-win10-ab-disable-waitasync-yield5000-stop-20260518-r1` |

The main useful result is the drop from roughly `140%` to roughly `103%` after
adding `QEMU_WASM64_POLL_YIELD_US=5000`. This removes the avoidable QEMU poll
spin without slowing desktop restore in the measured checkpoint path.

## Detailed Findings

### I/O is not the post-desktop bottleneck

The STOP measurements consistently show no post-desktop disk reads or writes.
The running measurement with `QEMU_WASM64_POLL_YIELD_US=5000` saw only 42 reads
and 1.1 MiB over 20 seconds. The remaining CPU cost is therefore not explained
by the `browser-http` disk path.

### QEMU poll busy loop is real

`QEMU_WASM64_POLL_TRACE=1` showed that after STOP, `qemu_poll_ns()` was still
called repeatedly with positive timeouts and `ret_zero`. With the 5 ms yield
enabled, trace output dropped to roughly 1000 slept waits per 5 seconds.

This confirms that the first avoidable component is QEMU's main loop expecting
blocking `poll()` semantics that Emscripten does not provide in the browser
pthread path.

### Residual CPU is not fixed by reducing poll frequency further

A STOP-only experiment skipped most `g_poll()` calls and slept with a longer
futex wait. Trace confirmed the skip was active, but renderer CPU remained near
`105%`. This means the residual core is not primarily caused by the remaining
`qemu_poll_ns()` call count.

### Residual CPU points to Emscripten pthread/futex wake paths

A 10-second Chrome DevTools CPU profile after STOP with
`QEMU_WASM64_POLL_YIELD_US=5000` showed:

```text
6622 ms  (idle)
2250 ms  wasm-function[26554]
 555 ms  (program)
 167 ms  __emscripten_thread_mailbox_await
  78 ms  __emscripten_receive_on_main_thread_js
  33 ms  ___syscall_poll
```

`wasm-dis` maps the hot wasm function to code containing
`memory.atomic.notify`. Disabling `Atomics.waitAsync` forced the Emscripten
mailbox path back toward the postMessage fallback, but CPU worsened to roughly
`108%`. Therefore the residual stopped CPU appears to be browser/Emscripten
pthread wake/mailbox overhead rather than a QEMU disk path or the remaining
JS `poll()` work.

### Running CPU remains mostly TCG/vCPU work

With the poll yield enabled and the VM still running, the renderer remained
around `205-230%`. The top threads were dominated by `DedicatedWorker` threads
and the browser main renderer thread. This is consistent with TCG/vCPU work
plus the remaining Emscripten pthread coordination cost.

## Reproduction

Build and publish:

```sh
cd /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-io-root
ninja -j4

cd /home/kokoa/src/qemu-upstream-wasm64-step1
contrib/wasm64-browser/publish.sh \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g-io-root \
  --target x86_64 \
  --htdocs /home/kokoa/src/htdocs-qemu-wasm64-win10-installed \
  --module contrib/wasm64-browser/module-win10-installed.js
```

Serve htdocs:

```sh
cd /home/kokoa/src/qemu-upstream-wasm64-step1
python3 contrib/wasm64-browser/serve-coop.py \
  --directory /home/kokoa/src/htdocs-qemu-wasm64-win10-installed \
  --port 8910
```

Run the recommended stopped-idle profile:

```sh
export NODE_PATH=/home/kokoa/src/qemu-wasm64-playwright-deps/node_modules

URL='http://127.0.0.1:8910/?memory=2048M&disk_backend=browser-http&disk_url=win10-m1-desktop-external-checkpoint.raw&disk_size=34359738368&drive_format=raw&snapshot=on&block_chunk_mb=4&block_async=1&incoming_backend=browser-http&incoming_url=m1-desktop-external-checkpoint.mig&incoming_size=1280953060&incoming_chunk_mb=16&monitor=none&serial=vc&qmp_cont=1&arg=-qmp&arg=stdio&start_menu_prewarm=0&env=QEMU_WASM64_POLL_YIELD_US=5000'

node contrib/wasm64-browser/win10-post-desktop-profile.js "$URL" \
  --desktop-timeout-ms 90000 \
  --stop-after-ms 17000 \
  --duration-ms 20000 \
  --interval-ms 5000 \
  --artifact-dir /mnt/e/win/artifacts-win10-post-desktop-yield5000-stop
```

Add trace counters:

```text
&env=QEMU_WASM64_POLL_TRACE=1
```

or:

```text
&env=QEMU_WASM64_POLL_YIELD_US=5000;QEMU_WASM64_POLL_TRACE=1
```

## Rejected Experiments

- `-accel tcg,thread=single`
  - Did not materially improve stopped-idle CPU.
- Reducing the initial Emscripten pthread pool size.
  - Dynamic workers were still created, and running CPU remained high.
- Direct `emscripten_futex_wait()` in `qemu_poll_ns()`.
  - Did not improve CPU compared with `emscripten_thread_sleep()`.
- `QEMU_WASM64_POLL_YIELD_ZERO_US=5000`.
  - Corrected repeated-env measurements showed no useful CPU improvement.
- STOP-only poll skipping with longer futex waits.
  - Confirmed that fewer `g_poll()` calls alone do not reduce the residual
    core.
- Disabling `Atomics.waitAsync`.
  - Worsened stopped-idle CPU.

## Current Recommendation

Use `QEMU_WASM64_POLL_YIELD_US=5000` for the Windows 10 browser VM checkpoint
path while keeping the mitigation opt-in. This is the best measured tradeoff:

- Desktop restore stayed near 11.06 seconds.
- STOP-idle renderer CPU dropped from roughly 140% to roughly 103%.
- Disk I/O remained zero in stopped-idle measurements.
- Running CPU improved but remains dominated by TCG/vCPU work.

Further CPU reduction below roughly one host core likely requires changes in
the Emscripten pthread/futex/mailbox path or a different browser-threading
strategy, not just more QEMU-side poll throttling.
