# Windows 10 Browser Storage Overlay Design

This is the P1 design for making a large Windows raw disk usable in the
browser without packaging the full image into an Emscripten `.data` file.

## Goals

- Read a fixed base raw image through HTTP Range requests.
- Persist guest writes in OPFS, with IndexedDB as a fallback.
- Keep the base image immutable and user-provided.
- Reconstruct the guest-visible disk after reload by overlaying dirty chunks.
- Avoid downloading tens of GiB during initial page load.

## Non-Goals

- Distributing Windows images.
- Supporting multi-writer access to one overlay.
- Implementing qcow2 semantics in the browser.
- Making the first implementation sparse at sector granularity.

## Layout

Use fixed-size chunks. The initial chunk size is 4 MiB because it keeps dirty
metadata small while avoiding excessive HTTP request counts during boot.

```json
{
  "version": 1,
  "diskId": "win10-local-example",
  "format": "raw",
  "virtualSize": 34359738368,
  "chunkSize": 4194304,
  "base": {
    "url": "win10.raw",
    "sha256": "optional-full-image-hash",
    "etag": "optional-http-etag"
  },
  "overlay": {
    "namespace": "qemu-wasm64/win10-local-example",
    "generation": 1,
    "dirtyChunks": [0, 7, 1024]
  }
}
```

OPFS paths:

```text
/qemu-wasm64/win10-local-example/manifest.json
/qemu-wasm64/win10-local-example/chunks/00000000.bin
/qemu-wasm64/win10-local-example/chunks/00000007.bin
/qemu-wasm64/win10-local-example/journal/current.json
```

Each dirty chunk file is exactly `chunkSize` bytes except the final chunk,
which may be shorter if the virtual disk size is not chunk-aligned.

## Read Path

1. QEMU asks for byte range `[offset, offset + length)`.
2. Split the request across chunk boundaries.
3. For each chunk:
   - If an OPFS dirty chunk exists, read bytes from OPFS.
   - Otherwise fetch the required byte range from the immutable base URL.
4. Coalesce adjacent base ranges where possible.
5. Return a contiguous buffer to QEMU.

Short reads are errors unless the request reaches `virtualSize`.

## Lazy Range Acceleration

The current browser prototype still enters through Emscripten
`FS_createLazyFile`, so a missing chunk must be satisfied by a synchronous
read. To keep that compatibility while avoiding one main-thread stall per
guest I/O miss, the published loader patches the lazy file implementation with
an adaptive range layer:

- `Module.lazyFileChunkSize` controls base chunk size. The Win10 module
  defaults to 16 MiB.
- `Module.lazyFileReadAheadChunks` opt-in grows the synchronous Range window
  only after consecutive chunk misses. The Win10 module leaves this at `0` by
  default until more traces prove it helps the desktop path.
- `Module.lazyFilePrefetchChunks` opt-in starts asynchronous Range fetches for
  the next chunks after a miss. Browser networking can make progress while
  QEMU runs, and later reads can hit memory instead of issuing another sync
  XHR. The default is off because the current `loadvm` trace regressed when
  background reads competed with synchronous XHR.
- `Module.lazyFilePrefetchMaxInflight` bounds background reads.
- `globalThis.__qemuWasm64LazyFetchStats` exposes sync reads, prefetched bytes,
  prefetch hits, cache hits, in-flight prefetches, and recent Range windows.

`serve-coop.py` uses a threaded server so opt-in background Range reads do not
head-of-line block foreground requests during local experiments.

This LazyFile acceleration remains only for compatibility probes and older
`incoming=file:/...` runs. The standard disk path uses `browser-http` /
`browser-overlay`, and the standard external checkpoint path uses the
`file:browser-http:...` incoming QIOChannel, so neither standard path depends
on LazyFile.

This does not replace the final OPFS/block-driver design. It is the bridge
that makes the existing Win10 qcow2/raw path measurable and responsive enough
to keep iterating.

## Write Path

1. QEMU writes byte range `[offset, offset + length)`.
2. Split the write across chunk boundaries.
3. For each touched chunk:
   - Load the existing dirty chunk from OPFS if present.
   - Otherwise fetch the full base chunk once.
   - Patch the modified bytes into the chunk buffer.
   - Mark the chunk dirty in memory.
4. Queue the dirty chunk for flush.

The first implementation may write full dirty chunks. A later optimization can
store sub-chunk extents once correctness is proven.

## Flush and Commit

Flush must be crash-tolerant enough for browser reloads:

1. Write modified chunk data to temporary files:
   - `chunks/00000007.bin.tmp`
2. `flush()` each file handle.
3. Rename temporary files to final chunk names.
4. Write `journal/current.json` with the pending manifest generation.
5. Write `manifest.json.tmp`.
6. Rename `manifest.json.tmp` to `manifest.json`.
7. Delete `journal/current.json`.

On load:

- If `journal/current.json` is absent, trust `manifest.json`.
- If the journal exists and all referenced chunk files exist, finish the
  manifest update.
- If the journal exists but a chunk is missing, keep the previous manifest and
  report recovery failure in the browser console.

## QEMU Integration Point

The clean integration point is a browser-only block driver or file protocol
that presents a normal raw block backend to QEMU:

```text
-drive file=browser-overlay:manifest=win10-overlay.json,format=raw,if=ide
```

P0 adds a read-only `browser-http` protocol for this first integration point:

```text
-drive file=browser-http:url=win10.raw;size=34359738368;chunk=4194304,format=raw,if=ide
```

The semicolon form avoids QEMU `-drive` comma splitting. The parser also
accepts the comma-separated design form for blockdev-style callers. Runtime
stats are mirrored to `globalThis.__qemuWasm64BlockStats`.

P2 adds the writable `browser-overlay` protocol:

```text
-drive file=browser-overlay:manifest=win10-overlay.json;url=win10.raw;size=34359738368;chunk=4194304,format=raw,if=ide,snapshot=off,cache=unsafe
```

The browser page preloads the manifest and dirty chunks from IndexedDB before
QEMU starts. The block driver keeps the guest-visible dirty chunks in memory,
prefers them on reads, fetches immutable base ranges through the browser block
backend, and queues dirty full-chunk writes back to IndexedDB. Each chunk
commit writes a journal row before the chunk and manifest update, then deletes
the journal after the manifest is durable. On the next page load, any remaining
journal row is counted as recovered and the previous manifest is used.

The current writable implementation uses the IndexedDB fallback path. OPFS
SyncAccessHandle support remains a later storage-provider swap behind the same
manifest and block protocol.

P3 changes the HTTP base read bridge to Asyncify-backed `fetch()` when
`async=on` is passed to `browser-http`; the Win10 loader exposes this as
`?block_async=1`. The gt4g Memory64 link flags include
`-sASYNCIFY_STACK_SIZE=4194304` for this path.

Runtime stats now include:

- `reads`, `readBytes`, `writes`, `writeBytes`
- `rangeFetches`, `rangeBytes`
- `overlayHits`, `dirtyChunks`, `loadedChunks`, `storedChunks`
- `p50Ms`, `p90Ms`, `maxLatencyMs`, `errorCount`

For the first prototype, a narrower Emscripten file backend is acceptable if it
implements `pread`, `pwrite`, `fsync`, and `getattr` for a single mounted
virtual file. The backend must not preload the full base image.

## Raw Base Records

The browser htdocs directory currently exposes these local user-owned images:

```text
/home/kokoa/src/htdocs-qemu-wasm64-win10-installed/win10.raw -> /home/kokoa/src/win10-m1-native-install-20260515/win10.raw
/home/kokoa/src/htdocs-qemu-wasm64-win10-installed/win10-bootcat.raw -> /home/kokoa/src/win10-m1-browser-repair-20260515/win10-bootcat.raw
```

Recorded on 2026-05-18:

| Image | Virtual size | Disk size | SHA-256 |
| --- | ---: | ---: | --- |
| `win10.raw` | 34359738368 bytes | 9.86 GiB | `588ac5d8b3b954d465085f620eb4f7146f4b388e98acefa42bb1808ac1c36952` |
| `win10-bootcat.raw` | 34359738368 bytes | 9.87 GiB | `1013ec02f718439585c77f039179e3684a76f02af851b5c3e4b9b943016de378` |
| `win10-m1-desktop-external-checkpoint.raw` | 34359738368 bytes | 10.3 GiB | `fe49d37c43dd5010abd211386b42dc6b0e46d5076b83e6f555acfe08926bde5d` |

The qcow2 desktop snapshot source remains available for development only:

```text
/home/kokoa/src/win10-m1-browser-repair-20260515/win10-m1-desktop-snapshot.qcow2
virtual size: 34359738368 bytes
file length: 38491848704 bytes
internal VM state snapshots: about 1.95-1.97 GiB each for desktop-era tags
```

To create a new immutable raw base from a qcow2 source:

```sh
qemu-img convert -p -O raw \
  /path/to/source.qcow2 \
  /path/to/win10.raw
qemu-img info /path/to/win10.raw
sha256sum /path/to/win10.raw
ln -sfn /path/to/win10.raw \
  /home/kokoa/src/htdocs-qemu-wasm64-win10-installed/win10.raw
```

Do not use `loadvm` with the raw browser path. For P4 desktop/Start UX, pair
`win10-m1-desktop-external-checkpoint.raw` with
`m1-desktop-external-checkpoint.mig` and restore it with
`incoming_backend=browser-http&incoming_url=...&incoming_size=...`, which passes
`-incoming file:browser-http:...` plus QMP `cont`. The raw base remains the
immutable disk image and browser-overlay holds all browser-side guest writes.
The older `-incoming file:/...` route is retained only as a LazyFile fallback.

## Browser Requirements

- Chromium first. OPFS sync access handles are preferred from a Worker.
- `crossOriginIsolated=true` and `SharedArrayBuffer` remain required for the
  QEMU wasm build.
- Base image responses must support `Range` and stable validators:
  `Accept-Ranges: bytes`, `ETag` or `Last-Modified`, and CORS/COEP-compatible
  headers.

## Validation Gates

- Read-only boot uses only HTTP Range and does not create dirty chunks.
- A small guest write creates exactly the expected dirty chunk set.
- Browser reload preserves the dirty chunk manifest.
- Reboot after reload observes the guest-visible change.
- Interrupted flush either recovers or reports a deterministic recovery error.

Current validation artifacts:

| Gate | Artifact | Result |
| --- | --- | --- |
| P0/P3 async read | `E:\win\artifacts-win10-browser-http-async-p3-raw-20260518-r4` | pass; no LazyFile stats, `browser-http`, async fetch, p50/p90 latency present |
| P2 write path | `E:\win\artifacts-win10-browser-overlay-p2-raw-20260518-r2` | pass; 24 writes, 2 dirty chunks, 4 stored chunks, 43 overlay hits |
| P2 reload | `E:\win\artifacts-win10-browser-overlay-reload-p2-20260518-r1` | pass; reload loaded 2 chunks and then recorded 902 overlay hits |
| P4 no-loadvm raw | `E:\win\artifacts-win10-browser-http-async-p4-noloadvm-raw-20260518-r1` | pass; 300s raw browser block path without `loadvm`, about 52.15 MiB Range reads |
| P4 desktop-ready raw | `E:\win\artifacts-win10-browser-http-p4-desktop-ready-raw-20260518-r1` | pass as a runtime/I/O smoke; 180s without runtime errors, about 31.1 MiB Range reads |
| P4 Start prewarm | `E:\win\artifacts-win10-browser-http-p4-start-prewarm-desktop-ready-raw-20260518-r2` | not accepted as UX pass; baseline remained dark and `__qemuWasm64StartPrewarm` ended with `opened=false`, `no-start-transition` |
| Native clean-shutdown raw | `E:\win\artifacts-win10-native-clean-shutdown-desktop-ready-raw-20260518-r1` | native QEMU reached desktop-like state and ACPI shutdown completed; produced `win10-m1-desktop-clean-shutdown.raw` |
| P4 raw Start smoke | `E:\win\artifacts-win10-browser-http-p4-start-smoke-desktop-ready-raw-20260518-r1` | fail; 900s browser raw/no-loadvm did not reach desktop-like canvas |
| P4 clean-shutdown raw Start smoke | `E:\win\artifacts-win10-browser-http-p4-start-smoke-clean-shutdown-raw-20260518-r1` | fail; clean-shutdown raw also stayed spinner/black for 900s |
| P4 clean-shutdown raw writable overlay | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-clean-shutdown-raw-20260518-r1` | fail; browser-overlay over clean-shutdown raw still stayed on Windows logo/spinner for 20 minutes; final stats showed about 607.9 MiB reads, 163.8 MiB writes, 1206.5 MiB Range reads, and 150 dirty chunks |
| P4 native full hibernate raw | `E:\win\artifacts-win10-native-hibernate-full-20260518-r1` | native pass; `powercfg /h /type full` made hibernate available and `shutdown /h` powered the VM down without host quit; produced `win10-m1-desktop-full-hibernate.raw` |
| P4 browser full hibernate raw | `E:\win\artifacts-win10-browser-http-p4-start-smoke-full-hibernate-raw-20260518-r2` | fail; browser-http over the full-hibernate raw still stayed on Windows logo/spinner for 20 minutes; Range reads were about 636.7 MiB with p50/p90 about 2.05/2.44 ms |
| P4 browser-overlay full hibernate raw | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-full-hibernate-raw-20260518-r1` | fail; browser-overlay over the full-hibernate raw still stayed on Windows logo/spinner for 20 minutes; final stats showed about 605.7 MiB reads, 165.6 MiB writes, 967.3 MiB Range reads, 91 dirty chunks, and p50/p90 about 2.47/14.82 ms |
| P4 native external checkpoint | `E:\win\artifacts-win10-native-external-checkpoint-clean-shutdown-20260518-r1` | pass; native QEMU reached a desktop-like canvas from the clean-shutdown raw in 241.1s, then produced a stopped-state external migration stream of about 1.28 GiB plus `win10-m1-desktop-external-checkpoint.raw` |
| P4 external checkpoint stopped + HMP cont | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-20260518-r1` | partial; `-incoming file` restored desktop-like canvas in 26.6s, but HMP terminal `cont` did not resume guest execution enough for Start to open |
| P4 external checkpoint running | `E:\win\artifacts-win10-native-external-checkpoint-running-clean-shutdown-20260518-r1`, `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-running-20260518-r1` | fail; running-state migration file was rejected by browser incoming load with `Unknown combination of migration flags: 0xf35` |
| P4 external checkpoint + QMP cont | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qmp-cont-20260518-r2` | pass; no `loadvm`, desktop-like canvas in 26.4s, Start opened in 33.2s, migration stream read 77 sync ranges / about 1221.6 MiB, and disk `browser-http` read only 512 bytes |
| P4 external checkpoint + browser-http migration channel | `E:\win\artifacts-win10-browser-http-p4-external-checkpoint-qio-channel-20260518-r4` | migration I/O pass; no `loadvm`, `lazyFetchStats=null`, desktop-like canvas in 11.1s, migration stream used async `browser-http` QIOChannel with 77 ranges / 1280953060 bytes, and disk `browser-http` read only 512 bytes. Start UX was blocked by the Sysprep dialog and is not counted as a UX pass |
| P4 browser-overlay qcow2+loadvm | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-20260518-r2` | partial; desktop-like canvas at about 161s, but Start click did not open the menu |
| P4 browser-overlay qcow2+loadvm idle120 | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-idle120-20260518-r1` | partial; after 120s idle, mouse events reached QEMU but Start still did not open |
| P4 browser-overlay UI smoke | `E:\win\artifacts-win10-browser-overlay-p4-ui-smoke-qcow2-loadvm-edge-doubleclick-20260518-r1` | partial; Edge icon double-click caused a large canvas transition, confirming post-desktop UI input works |
| P4 browser-overlay Start center click | `E:\win\artifacts-win10-browser-overlay-p4-start-smoke-qcow2-loadvm-center-click-20260518-r1` | partial; Start opened when clicking guest `(25,760)`, but only on the qcow2+loadvm path and after about 155s |

The Start prewarm detector now rejects baseline-dark canvases so a black boot
screen is not counted as a successful Start menu open.
