# qemu-wasm64 archive notes

This directory keeps local Windows and WSL provenance that is useful for
reproducing the r1776 `post873-vector-path` build.

- `windows-side/` contains the Windows-side measurement scripts, notes, and the
  retained r1776 URLs from `E:\win`.
- `r1776-browser-artifacts/htdocs/` contains the copied browser runtime files
  from WSL: `qemu-system-x86_64.js`, `qemu-system-x86_64.wasm`, `index.html`,
  `vm-worker.js`, and firmware files. The large Windows disk and migration
  images referenced by the original local symlinks are intentionally not copied.
- `r1776-build-config/` contains the original WSL build configuration,
  `config.status`, Meson logs, and pkg-config files for comparison.
- `wsl-builddeps/builddeps-pic-work/` contains the local dependency build
  workspace and scripts found on WSL.

The repository root is the changed QEMU/qemu-wasm64 source tree. The GitHub
Actions workflow `.github/workflows/build-wasm64-worker-x86_64.yml` builds the
same x86_64 wasm64 worker target using the included Dockerfile and Emscripten
3.1.74.
