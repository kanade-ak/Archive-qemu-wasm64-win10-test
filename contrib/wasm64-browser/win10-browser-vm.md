# Windows 10 Browser VM Notes

This note covers the current P0 workflow for the Windows 10 x64 browser VM
track. It intentionally keeps Windows media outside the repository and outside
published browser packs unless the user provides their own local image.

## P0 Status

- Work branch: `qemu-upstream-wasm64-step1-win10`
- BIOS smoke module: `contrib/wasm64-browser/module-win10-bios.js`
- BIOS smoke asset directory: `/home/kokoa/src/win10-bios-pack-assets`
- BIOS smoke pack: `/home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-win10-bios-pack`
- Published htdocs: `/home/kokoa/src/htdocs-qemu-wasm64-win10-bios`

The BIOS smoke pack contains only QEMU firmware assets and a 1 MiB empty raw
disk. It does not contain a Windows image.

## P1 Status

- Installer smoke module: `contrib/wasm64-browser/module-win10-installer.js`
- Installed-image module: `contrib/wasm64-browser/module-win10-installed.js`
- Storage overlay design: `contrib/wasm64-browser/win10-storage-overlay.md`
- Input smoke helper: `contrib/wasm64-browser/win10-input-smoke.js`
- COOP/COEP local server helper: `contrib/wasm64-browser/serve-coop.py`
- Native ISO smoke artifacts:
  `/home/kokoa/src/artifacts-win10-p1-iso-smoke-20260515-144102`
- Browser input smoke artifacts:
  `/home/kokoa/src/artifacts-win10-p1-input-smoke-20260515-final`
- WSL Playwright deps:
  `/home/kokoa/src/qemu-wasm64-playwright-deps`

The native ISO smoke used `/mnt/e/win/Windows.iso`, which maps to
`E:\win\Windows.iso`. It reached the Windows Setup language screen at 120
seconds with QEMU 8.2.2 TCG, SeaBIOS, `pc`, 2 GiB RAM, `qemu64`, std VGA, and
IDE CD-ROM. The captured screenshot is `120s.png` in the artifact directory.

The full ISO is 4.56 GiB, so it is not packaged into the browser `.data` file
for P1. Browser installer boot should use `module-win10-installer.js` only with
a local proof pack or after the HTTP Range storage path exists. For M1, the
installed raw path uses `module-win10-installed.js` and exposes the raw disk as
an Emscripten lazy file backed by HTTP Range, with QEMU `snapshot=on` by
default. This is a proof-of-boot path; persistent writes remain part of the
OPFS overlay work.

## BIOS Smoke Pack

The module boots a PC-compatible x86_64 machine through SeaBIOS and renders the
VGA output through `wasm-canvas`.

Default arguments:

```text
-display wasm-canvas
-serial none
-monitor none
-m 2048M
-L pack/
-nic none
-machine pc-i440fx-8.2
-accel tcg,tb-size=500,thread=single
-cpu qemu64,+sse2,+nx,+lahf-lm,+cx16
-smp 1
-device qemu-xhci
-device usb-kbd
-device usb-tablet
-vga std
-boot menu=on,strict=off
-drive file=pack/empty.raw,format=raw,if=ide
```

Runtime query overrides:

- `?memory=1024M` changes guest RAM.
- `?disk=none` starts without a disk.
- `?disk=pack/win10.raw` uses a packaged raw disk, if one exists in `/pack`.

Recreate the small BIOS asset directory:

```sh
mkdir -p /home/kokoa/src/win10-bios-pack-assets
cp pc-bios/bios-256k.bin /home/kokoa/src/win10-bios-pack-assets/
cp pc-bios/bios.bin /home/kokoa/src/win10-bios-pack-assets/
cp pc-bios/vgabios-stdvga.bin /home/kokoa/src/win10-bios-pack-assets/
cp pc-bios/vgabios.bin /home/kokoa/src/win10-bios-pack-assets/
cp pc-bios/kvmvapic.bin /home/kokoa/src/win10-bios-pack-assets/
truncate -s 1M /home/kokoa/src/win10-bios-pack-assets/empty.raw
```

Regenerate the browser pack:

```sh
contrib/wasm64-browser/regenerate-pack.sh \
  --target x86_64 \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-gt4g \
  --asset-dir /home/kokoa/src/win10-bios-pack-assets \
  --pack-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-win10-bios-pack \
  --module contrib/wasm64-browser/module-win10-bios.js
```

Publish it:

```sh
contrib/wasm64-browser/publish.sh \
  --build-dir /home/kokoa/src/build-qemu-upstream-wasm64-step1-browser-x86_64-win10-bios-pack \
  --target x86_64 \
  --htdocs /home/kokoa/src/htdocs-qemu-wasm64-win10-bios \
  --module contrib/wasm64-browser/module-win10-bios.js \
  --memory64-mode 1 \
  --initial-memory 4295032832
```

Serve the published directory with COOP/COEP headers before opening it in
Chromium. The existing `publish.sh --port PORT` path does this through Docker
when a local Docker daemon is available.

## Installed Windows 10 Raw Creation

Use only a Windows ISO and license that the user is allowed to use. Do not
commit, publish, or redistribute `win10.raw` or derived Windows media.

Create an installed image outside the browser first:

```sh
mkdir -p /home/kokoa/src/win10-local
cd /home/kokoa/src/win10-local
qemu-img create -f qcow2 win10-install.qcow2 32G

qemu-system-x86_64 \
  -machine pc,accel=tcg \
  -cpu qemu64,+sse2,+nx,+lahf-lm,+cx16 \
  -smp 1 \
  -m 4096 \
  -nic none \
  -device qemu-xhci \
  -device usb-tablet \
  -vga std \
  -drive file=win10-install.qcow2,format=qcow2,if=ide \
  -cdrom /mnt/e/win/Windows.iso \
  -boot order=d,menu=on
```

After installation and first boot setup, shut the guest down cleanly and convert
the image to raw:

```sh
qemu-img convert -p -O raw win10-install.qcow2 win10.raw
qemu-img info win10.raw
```

Validate the raw image outside the browser before using it with wasm:

```sh
qemu-system-x86_64 \
  -machine pc,accel=tcg \
  -cpu qemu64,+sse2,+nx,+lahf-lm,+cx16 \
  -smp 1 \
  -m 4096 \
  -nic none \
  -device qemu-xhci \
  -device usb-tablet \
  -vga std \
  -drive file=win10.raw,format=raw,if=ide \
  -boot order=c,menu=on \
  -snapshot
```

For early proof-of-boot only, a local browser pack can include `win10.raw` with
`regenerate-pack.sh --extra-file /home/kokoa/src/win10-local/win10.raw:/pack/win10.raw`
and the URL query `?disk=pack/win10.raw`. This is not the production storage
path: a full Windows disk will make the `.data` file tens of GiB. The planned
mainline storage design is HTTP Range base image reads plus OPFS or IndexedDB
overlay writes.

## Installer Smoke Module

`module-win10-installer.js` is a browser entry point for WinPE or Windows
installer media when that media is available inside QEMU's browser-visible file
namespace.

Runtime query overrides:

- `?memory=3072M` changes guest RAM.
- `?iso=pack/Windows.iso` selects the installer ISO path.
- `?disk=pack/win10-install.raw` attaches an IDE target disk.
- `?disk=none` boots only from the ISO.

Default boot arguments use SeaBIOS and IDE CD-ROM:

```text
-display wasm-canvas
-serial stdio
-monitor none
-m 2048M
-L pack/
-nic none
-machine pc-i440fx-8.2
-accel tcg,tb-size=500
-cpu qemu64,+sse2,+nx,+lahf-lm,+cx16
-smp 1
-device qemu-xhci
-device usb-kbd
-device usb-tablet
-vga std
-boot order=d,menu=on
-drive file=pack/Windows.iso,format=raw,media=cdrom,if=ide,readonly=on
```

## Installed Raw Browser Module

`module-win10-installed.js` is the M1 entry point for a user-provided installed
Windows raw disk. It does not put the disk into the Emscripten `.data` package.
Instead, the module registers `/pack/win10.raw` as a lazy HTTP file and lets
QEMU read it through normal raw IDE storage:

```text
-display wasm-canvas
-serial none
-monitor none
-m 2048M
-L pack/
-nic none
-machine pc-i440fx-8.2
-accel tcg,tb-size=500
-cpu qemu64,+sse2,+nx,+lahf-lm,+cx16
-smp 1
-device qemu-xhci
-device usb-kbd
-device usb-tablet
-vga std
-rtc base=localtime
-boot order=c,menu=on,strict=off
-drive file=pack/win10.raw,format=raw,if=ide,snapshot=on,cache=unsafe
```

Runtime query overrides:

- `?memory=2816M` changes guest RAM. Values near `3000M` currently exceed the
  Chromium shared Memory64 heap limit for this build.
- `?disk=pack/local.raw` changes the QEMU-visible file path.
- `?disk_url=images/local.raw` changes the HTTP URL backing the lazy file.
- `?disk_backend=browser-http&disk_size=34359738368` bypasses the
  Emscripten JS filesystem and attaches the disk through the read-only
  `browser-http` block protocol. This P0 path is intended for raw base images;
  use `?block_chunk_mb=4` to change its Range request split size.
- `?disk_backend=browser-overlay&overlay_manifest=win10-overlay.json`
  attaches the raw base through the writable browser overlay protocol. The
  loader defaults `snapshot=off` for this backend so guest writes reach the
  overlay driver.
- `?block_async=1` enables the Asyncify-backed `fetch()` bridge for
  browser block base reads. Use `?block_async=0` to force the older
  synchronous worker XHR fallback for comparison.
- `?incoming_backend=browser-http&incoming_url=...&incoming_size=...`
  builds a `-incoming file:browser-http:url=...;size=...;chunk=...;async=on`
  migration channel. This keeps the external migration stream out of
  Emscripten FS and is the standard P4 route when paired with
  `win10-m1-desktop-external-checkpoint.raw`.
- `?incoming=file:/m1-desktop-external-checkpoint.mig&incoming_url=...`
  is the older LazyFile migration-stream fallback. It still works, but it
  keeps the sync LazyFile warning for the migration stream.
- `?qmp_cont=1&arg=-qmp&arg=stdio` sends QMP `qmp_capabilities` and then
  `cont` after the first restored canvas frame. This resumes stopped-state
  external checkpoints without using HMP terminal input.
- `?snapshot=off` disables QEMU snapshot mode for local experiments.
- `?serial=stdio&terminal=show` enables a visible stdio terminal for debug.
- `?lazy_chunk_mb=16` changes the lazy HTTP file chunk size. The Win10 module
  now defaults to 16 MiB because the desktop `loadvm` path showed lower
  wall-clock delay than 32/64 MiB chunks.
- `?lazy_read_ahead_chunks=1` opt-in lets sequential misses synchronously pull
  one extra chunk. The default is `0` until more Win10 traces prove this helps.
- `?lazy_prefetch_chunks=2&lazy_prefetch_max_inflight=2` opt-in starts
  asynchronous Range prefetches after a miss, so sequential guest I/O can hit
  warmed chunks instead of blocking the browser main thread on every read.
  The default is off because the current `loadvm` trace regressed when
  background reads competed with synchronous XHR.
- `?storage=ahci` switches the installed-disk path from legacy IDE to
  `ich9-ahci` plus `ide-hd`.

The generated loader publishes `globalThis.__qemuWasm64LazyFetchStats`
(`Module.lazyFileStats`) with sync request counts, prefetched bytes,
prefetch hits, cache hits, in-flight prefetches, and recent Range windows.
`win10-boot-watch.js`, `win10-input-smoke.js`, and the local CDP I/O probe
capture these stats in their JSON summaries. `serve-coop.py` uses a threaded
server so opt-in background Range reads do not head-of-line block normal file
requests during experiments.

The browser block backends publish `globalThis.__qemuWasm64BlockStats` with
read/write counts, Range fetch counts, dirty chunk counts, overlay hits, and
latency totals including p50/p90. `browser-http` accepts both the design form
`browser-http:url=win10.raw,size=...,chunk=...` and the command-line-safe
semicolon form used by the loader:
`browser-http:url=win10.raw;size=34359738368;chunk=4194304;async=on`.
`browser-overlay` uses the same semicolon form:
`browser-overlay:manifest=win10-overlay.json;url=win10.raw;size=34359738368;chunk=4194304`.
Incoming migration over browser HTTP publishes
`globalThis.__qemuWasm64MigrationStats` with stream bytes, Range count,
chunk size, async flag, and EOF state.

Validation artifacts for the browser block path:

- `E:\win\artifacts-win10-browser-http-async-p3-raw-20260518-r4`
- `E:\win\artifacts-win10-browser-overlay-p2-raw-20260518-r2`
- `E:\win\artifacts-win10-browser-overlay-reload-p2-20260518-r1`
- `E:\win\artifacts-win10-browser-http-async-p4-noloadvm-raw-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-desktop-ready-raw-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-start-prewarm-desktop-ready-raw-20260518-r2`
- `E:\win\artifacts-win10-browser-http-p4-start-smoke-desktop-ready-raw-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-start-smoke-clean-shutdown-raw-20260518-r1`
- `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-clean-shutdown-raw-20260518-r1`
- `E:\win\artifacts-win10-native-hibernate-full-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-start-smoke-full-hibernate-raw-20260518-r2`
- `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-full-hibernate-raw-20260518-r1`
- `E:\win\artifacts-win10-native-external-checkpoint-clean-shutdown-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-20260518-r1`
- `E:\win\artifacts-win10-native-external-checkpoint-running-clean-shutdown-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-running-20260518-r1`
- `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qmp-cont-20260518-r2`
- `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qio-channel-20260518-r4`
- `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-20260518-r2`
- `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-idle120-20260518-r1`
- `E:\win\artifacts-win10-browser-overlay-p4-ui-smoke-qcow2-loadvm-edge-doubleclick-20260518-r1`
- `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-center-click-20260518-r1`

Use `serial=none` for M1 boot validation. Browser runs with `-serial stdio`
were observed to stall at the Windows logo or later reach a BSOD, while the
same raw image with `serial=none` advanced into Windows automatic repair.

Current M1 status: the browser block path removes disk I/O from Emscripten JS
FS and the accepted P4 route avoids qcow2 internal `loadvm`. The passing route
uses `win10-m1-desktop-external-checkpoint.raw` with the stopped-state external
migration stream `m1-desktop-external-checkpoint.mig`, restores it with
`-incoming file:browser-http:...`, and resumes via QMP stdio `cont`.
`artifacts-win10-browser-http-p4-external-checkpoint-qio-channel-20260518-r4`
reached a desktop-like canvas in 11.1s with `lazyFetchStats=null`. The
migration stream used the async browser HTTP QIOChannel, 77 Range fetches /
1280953060 bytes, while the raw disk backend was `browser-http` async and read
only 512 bytes. The older `qmp-cont-20260518-r2` artifact used LazyFile for the
migration stream and is now a fallback reference.

The cold boot route remains a negative result:
`artifacts-win10-browser-http-p4-start-prewarm-desktop-ready-raw-20260518-r2`
kept a baseline-dark canvas and ended with `opened=false`,
`no-start-transition`. Longer raw/no-loadvm Start smokes using both
`win10-m1-desktop-start-ready.raw` and native clean-shutdown
`win10-m1-desktop-clean-shutdown.raw` stayed on spinner/black screens for
900 seconds. Running `browser-overlay` over the clean-shutdown raw for 20
minutes also stayed on the Windows logo/spinner even though guest writes were
persisted to 150 dirty chunks. A native full-hibernate raw was created by
switching the Windows hiberfile to full mode with `powercfg /h /type full`;
native QEMU powered down from `shutdown /h`, but browser-http over that raw
still stayed on the Windows logo/spinner for 20 minutes. Browser-overlay over
the same full-hibernate raw also stayed on the Windows logo/spinner for 20
minutes while writing 91 dirty chunks. A running-state external migration file
was rejected by browser incoming load with `Unknown combination of migration
flags: 0xf35`, so the accepted route is stopped-state checkpoint plus QMP
`cont`. As a diagnostic fallback,
`browser-overlay` over the qcow2 image
can restore `m1-desktop-start-ready` to a desktop-like canvas in about 161
seconds, but Start did not open after normal click, 120-second idle click,
Win-key, or HMP `sendkey meta_l` attempts at the original `(22,746)` guest
coordinate. Clicking the lower center of the Start button at `(25,760)` did
open the black Start panel after about 155 seconds on the qcow2+loadvm
`browser-overlay` path. That remains development-only because it still depends
on `loadvm`.

The browser can boot the installed raw through Windows logo rendering and
sustained spinner updates, but it has not yet reached OOBE or the desktop. The
strongest IDE candidate
(`/home/kokoa/src/artifacts-win10-m1-browser-bootcat-ide-lazy64-long75-20260515-r1`)
ran for 75 minutes with no runtime errors and 33,366 canvas updates, but ended
on a black/spinner screen. AHCI
(`/home/kokoa/src/artifacts-win10-m1-browser-bootcat-ahci-lazy64-20260515-r1`)
reached "自動修復を準備しています" in 20 minutes; native AHCI boot of a
copied raw reached the Windows automatic repair screen, so the current image is
not an AHCI M1 candidate. `snapshot=off`, `-no-hpet`, and
`-icount shift=auto,sleep=off` all regressed before Windows boot.

Serve the htdocs directory with `serve-coop.py`. The helper returns
`Accept-Ranges: bytes` and `206 Partial Content` for range requests, which is
required to avoid downloading the whole raw image during initial page load.

## Native ISO Smoke Result

Command used:

```sh
qemu-system-x86_64 \
  -machine pc,accel=tcg \
  -cpu qemu64,+sse2,+nx,+lahf-lm,+cx16 \
  -smp 1 \
  -m 2048 \
  -nic none \
  -device qemu-xhci \
  -device usb-tablet \
  -vga std \
  -drive file=/mnt/e/win/Windows.iso,format=raw,media=cdrom,if=ide,readonly=on \
  -boot order=d,menu=on \
  -display vnc=127.0.0.1:94
```

Captured checkpoints:

- `00-bios.png`: SeaBIOS starts booting from DVD/CD.
- `15s.png`: black screen during Windows boot.
- `60s.png`: black screen with cursor.
- `120s.png`: Windows Setup language screen in Japanese.
- `hmp-info.txt`: VM still running, CPU in 64-bit kernel mode.
- `qemu.log`: only PipeWire config warnings and expected SIGTERM shutdown.

## Windows Input Smoke

The input helper drives the browser canvas and records QEMU-side event counters
exported by `wasm-canvas`:

```sh
NODE_PATH=./node_modules \
  node contrib/wasm64-browser/win10-input-smoke.js http://127.0.0.1:8894/ \
    --browser chromium \
    --artifact-dir /tmp/qemu-win10-input-smoke
```

It performs:

- click at canvas center
- drag across the canvas
- `Enter`
- `Escape`
- `Tab`
- `Alt+Tab`

Pass criteria are event-path oriented: mouse and key counters must increase and
there must be no browser runtime errors. The final summary records
`__qemuWasm64LastMouse`, `__qemuWasm64MouseMode`, and
`__qemuWasm64LastKeyCode`. Guest-visible UI assertions should be added once the
browser installer/desktop boot path is no longer blocked by large-image
storage.

Observed result on 2026-05-15:

- URL: `http://127.0.0.1:8900/?memory=512M`
- Canvas: `720x400`, `crossOriginIsolated=true`,
  `SharedArrayBuffer=true`
- Mouse events: `+14`
- Key events: `+10`
- Mouse mode: absolute input selected successfully
- Last key: `AltLeft`
- Result: pass
- Artifacts: `/home/kokoa/src/artifacts-win10-p1-input-smoke-20260515-final`

The Win10 modules include `-device usb-kbd` in addition to `usb-tablet`.
Without the USB keyboard, keyboard events fell through to the PS/2 keyboard
path and the wasm runtime aborted on the first key event:

```text
Aborted(native code called abort())
pageerror: Aborted(native code called abort())
user callback triggered after runtime exited or application aborted
```

With `usb-kbd`, the same click, drag, `Enter`, `Escape`, `Tab`, and `Alt+Tab`
sequence completes with no browser runtime errors.
