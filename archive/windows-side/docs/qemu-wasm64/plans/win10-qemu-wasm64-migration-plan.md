# Win10 x64 Browser VM 移行計画書

*QEMU-Wasm64bit 資産を Windows 10 起動基盤へ集中させるための実装計画*

作成日: 2026-05-15 / 対象: /home/kokoa/src/qemu-upstream-wasm64-step1 および関連 browser pack

> **決定事項**
> Linuxゲスト向けの機能拡張は新規目的から外し、既存のLinux smoke/soakは回帰確認用のハーネスとして凍結する。
> 今後の主目標は Windows 10 x64 のブラウザ内ブート、デスクトップ表示、入力、ディスク永続化、再ロード復帰に置く。
> 現時点の64bit CPU/Memory64/Canvas資産は活かすが、Win10向けにはストレージ配信と起動構成を作り直す。

### 本文構成

1. 現状資産の棚卸し / 2. Win10向けターゲット構成 / 3. 移行フェーズ / 4. 検証ゲート / 5. リスクと未決事項 / 6. 直近チケット

## 1. 現状資産の棚卸し

WSL側には、Win10 x64へ転用できるQEMU-Wasm64bit基盤が既にあります。特に重要なのは upstream QEMU ベースの wasm64 TCG、Memory64、browser loader、wasm-canvas の4点です。

| 区分 | 確認済み資産 | Win10移行での扱い |
| --- | --- | --- |
| 主リポジトリ | /home/kokoa/src/qemu-upstream-wasm64-step1<br>ブランチ: review/wasm64-split-series-b16bfea<br>未コミット: wasm-canvas/input/syscall stub など | Win10向けの開発本線にする。まず未コミット差分を整理し、Win10ブート用の最小構成ブランチを切る。 |
| 基底実装 | /home/kokoa/src/qemu-wasm-wasm64-tcg<br>origin: https://github.com/ktock/qemu-wasm.git<br>wasm64 TCG backendあり | 参照元として保持。実装は step1 側に集約する。 |
| x86_64 wasm build | qemu-system-x86_64.wasm 約43-45MiB<br>qemu-system-x86_64.js 約385-634KiB<br>TARGET_X86_64 / TARGET_LONG_BITS=64 | Win10向けのベース。Linux kernel直起動ではなく、Firmware + disk boot へ切り替える。 |
| Memory64検証 | gt4g pack: initial_memory=4295032832<br>Chromiumで root prompt 19-24秒、10分 soak pass | Win10最低2GiB以上のメモリ確保に転用。Chrome系を初期対象に限定する。 |
| GUI/入力 | wasm-canvas backend、usb-tablet、-vga std、TinyCore GUI smokeあり | Win10デスクトップ表示の基礎として転用。Windowsでのマウス絶対座標、キー配列、解像度変更を再検証する。 |

### Linux向け資産の扱い

Linuxゲストは今後の成果物対象から外します。ただし、QEMU本体やwasm64 TCGの低レベル回帰を短時間で検出できるため、既存のBusyBox/TinyCore smokeは削除せず、Win10開発の前段CIとして固定します。新規のLinux機能追加やLinux UI改善は停止します。

## 2. Win10向けターゲット構成

Win10 x64では、Linux kernel直起動ではなく、PC互換機としてFirmwareからディスクを起動します。最初はネットワークなし、音声なし、単一CPU、基本VGA、互換性重視のIDE/AHCIで進めます。

| 領域 | 初期方針 | 理由 |
| --- | --- | --- |
| Machine | q35 もしくは pc-i440fx を比較。まず pc-i440fx + SeaBIOS、次に q35 + OVMF を試す。 | Win10 x64はUEFI推奨だが、初期切り分けではSeaBIOS/MBRのほうが単純。 |
| CPU | QEMU x86_64 TCG。CPUIDは qemu64 を基準に、SSE2/NX/CMPXCHG16B/LAHF_LM を確認。 | Win10 x64は64bit命令だけでなくCPU feature露出に敏感。 |
| Memory | 最小2GiB、検証用に3-4GiB、gt4g Memory64 packを優先。 | Win10の実用起動にはJSLinux Win2k級の192MiBでは足りない。 |
| Display | -display wasm-canvas / -vga std / 1024x768 から開始。 | WDDM/3Dは不要。まずMicrosoft Basic Display Adapter相当で動かす。 |
| Input | qemu-xhci + usb-kbd + usb-tablet、キー/マウスはwasm-canvas callback。 | USB HIDに寄せるとWindows UI操作を安定させやすく、PS/2 keyboard経路のwasm abortも回避できる。 |
| Storage | 初期POCはraw diskをローカルpack。実装本線はHTTP range base + OPFS/IndexedDB overlay。 | Win10ディスクは数十GiB級。Emscripten .data一括配信は本番不可。 |
| Network | 初期は -nic none。後段でe1000/rtl8139 + WebSocket relayを検討。 | 起動・UI・永続化の切り分けを優先する。 |

### 起動モジュール案

```javascript
Module.arguments = [
  '-display', 'wasm-canvas', '-serial', 'stdio', '-m', '2048M',
  '-L', 'pack/', '-nic', 'none',
  '-machine', 'pc,accel=tcg',
  '-cpu', 'qemu64,+sse2,+nx,+lahf_lm,+cmpxchg16b',
  '-device', 'qemu-xhci', '-device', 'usb-kbd', '-device', 'usb-tablet',
  '-vga', 'std',
  '-drive', 'file=pack/win10.raw,format=raw,if=ide',
];
```

上記は最初の切り分け用です。Win10インストール済みイメージをブラウザ外QEMUで作成し、ブラウザ側では既存ディスクを起動する方式を優先します。インストーラをブラウザ内で完走させるのは後段の目標にします。

## 3. 移行フェーズ

| Phase | 目的 | 主な作業 | 完了ゲート |
| --- | --- | --- | --- |
| 0 資産固定 | Linux目的の作業を止め、Win10本線を作る。 | step1リポジトリの未コミット差分を棚卸し。wasm-canvas/input/syscall stubをWin10 branchへ整理。既存Linux smokeを回帰用に固定。 | Win10 branchで x86_64 wasm build が再現し、既存x86_64 Linux smokeが壊れていない。 |
| 1 FW boot | SeaBIOS/OVMF画面をCanvas表示する。 | module-win10-smoke.jsを追加。-display wasm-canvas、-L pack、BIOS/OVMF assetをpackへ同梱。キーボード入力でboot menu操作を確認。 | ブラウザ上でFirmware画面またはNo bootable device表示を確認。 |
| 2 WinPE | WinPEまたはWin10初期化を確認する。 | 小さめのWinPE/インストールメディアを使い、ISO/CDまたはraw diskで起動。CPUID/ACPI/APIC/タイマの不足をログ化。 | WindowsロゴまたはWinPE画面まで到達。停止時はBugCheck/例外/最後のI/Oを記録。 |
| 3 Desktop | Win10 rawを起動してOOBE/デスクトップへ到達。 | ブラウザ外QEMUで作った最小構成ディスクを使用。まずIDE/AHCI、次にvirtioを比較。ネットワークは無効。 | Canvas上でOOBEまたはデスクトップが表示され、キーボード/マウスで操作できる。 |
| 4 Storage | 巨大ディスクをブラウザ対応にする。 | base imageを固定チャンク化。HTTP Rangeで読み、書き込みはOPFS/IndexedDB overlayへ保存。dirty map、flush、再ロード復帰を実装。 | 再ロード後もWindowsの変更が残る。初回ロードが一括数十GiBダウンロードにならない。 |
| 5 安定化 | 実用操作に耐えるかを測る。 | 30分idle、5分UI操作、再起動、シャットダウン、ディスク整合性、Canvas入力、メモリ増加を自動検証。 | クラッシュなし、入力喪失なし、overlay破損なし。既知制限を文書化。 |

## 4. 検証ゲート

| Gate | 合格条件 | 収集物 |
| --- | --- | --- |
| G0 Build | qemu-system-x86_64.{js,wasm,data} と load.js が再現生成できる。 | build log、pack-manifest、sha256 |
| G1 Runtime | crossOriginIsolated=true、SharedArrayBuffer=true、Memory64必要条件を満たす。 | browser console、support summary |
| G2 Firmware | SeaBIOS/OVMF画面をwasm-canvasに描画でき、キー入力が届く。 | screenshot、canvas stats、console log |
| G3 Windows Boot | WinPEまたはWin10 installed imageがカーネル初期化を越える。 | serial/stdout、BugCheck画面、QEMU log |
| G4 Desktop | 1024x768以上でOOBEまたはデスクトップを表示し、クリックとキー入力が効く。 | screenshot、input event counters |
| G5 Persistence | 再ロード後にディスク変更が残り、overlay破損がない。 | overlay manifest、dirty block count、Windows chkdsk相当ログ |
| G6 Soak | 30分idle、5分操作、再起動1回をクラッシュなしで通す。 | summary.json、samples.tsv、memory profile |

合格判定はスクリーンショットとログの両方で行います。Windowsでは黒画面やロゴ停止が長時間続くため、Canvas更新数、最後の入力イベント、QEMU stderr、ディスクI/O統計を同時に保存します。

## 5. リスクと未決事項

| リスク | 影響 | 対策 |
| --- | --- | --- |
| Win10ライセンス/配布 | Windowsイメージを同梱配布できない。 | 計画対象はエミュレータとユーザー所有イメージの起動手順に限定する。 |
| ディスクサイズ | 32GiB以上の一括.dataは実用不可。 | base imageはHTTP Range、書き込みはOPFS/IndexedDB overlayへ分離する。 |
| Memory64ブラウザ互換 | Firefox/Safariで動かない可能性が高い。 | 初期対象をChromium系に限定し、非対応時は明示エラーを出す。 |
| CPU feature不足 | Win10がBugCheckまたは早期停止する。 | CPUID差分を通常QEMUと比較し、必要featureを段階的に露出する。 |
| ACPI/APIC/Timer | インストール/起動途中で停止する。 | pc-i440fxとq35、SeaBIOSとOVMFを組み合わせて最小失敗ケースを作る。 |
| VirtIO driver | Windows初回起動でディスクやNICが見えない。 | 初期はIDE/AHCI/e1000など標準ドライバ優先。VirtIOは後段で導入。 |
| 速度 | 起動が数十分級になりUXが成立しない。 | まず起動可否を証明し、その後hot TB閾値、op-stats、描画差分更新、ディスクキャッシュを最適化する。 |
| 入力/Canvas | Windows UI操作でマウスずれ、キー欠落が出る。 | usb-tabletを標準化し、座標変換とIME/特殊キーは別チケット化する。 |

## 6. 直近チケット

| 優先 | チケット | 成果物 |
| --- | --- | --- |
| P0 | Win10 branch作成と未コミット差分整理 | qemu-upstream-wasm64-step1-win10 ブランチ、差分一覧 |
| P0 | module-win10-bios.js 作成 | SeaBIOS + 空diskでFirmware画面を表示するbrowser pack |
| P0 | Win10 installed rawの外部作成手順 | ライセンス前提を明記したローカル変換手順、推奨QEMU引数 |
| P1 | WinPE x64 boot smoke | screenshot、console log、失敗時の停止位置 |
| P1 | OPFS overlay設計 | chunk manifest、read path、write path、flush/commit仕様 |
| P1 | Windows input smoke | クリック、ドラッグ、Enter/Esc/Tab/Alt+Tabの結果 |
| P2 | 長時間soakと性能計測 | boot time、CPU使用率、canvas stats、I/O cache hit率 |

### P1 完了記録

2026-05-15時点でP1は完了。`E:\win\Windows.iso` をWSLの
`/mnt/e/win/Windows.iso` として使ったnative QEMU smokeは120秒で
Windows Setup言語画面へ到達した。ブラウザ入力smokeはWin10 modulesへ
`usb-kbd` を追加したうえで、クリック、ドラッグ、`Enter`、`Escape`、
`Tab`、`Alt+Tab` をruntime errorなしで通過した。OPFS overlay設計は
`contrib/wasm64-browser/win10-storage-overlay.md` に整理済み。

### 2026-05-17 I/O調査記録

ユーザー確認でWinメニューがクリックで開かず、`システム準備Tool`、ゴミ箱、
タスクバー、デスクトップ空白部へのクリックでも長時間の読み込みまたは一時応答なし
になるため、HDD上のWin10同様にI/Oがボトルネックになっている可能性を調査した。

対象URLは、OOBE側の `m1-sysprep-complete` ではなく、デスクトップ到達済みの
`m1-desktop-start-ready` を使う。

```text
http://127.0.0.1:8910/?memory=2048M&disk=pack%2Fwin10-m1-desktop-snapshot.qcow2&disk_url=win10-m1-desktop-snapshot.qcow2&drive_format=qcow2&snapshot=off&lazy_chunk_mb=16&monitor=none&serial=vc&loadvm=m1-desktop-start-ready
```

結論:

| 観点 | 結果 |
| --- | --- |
| クリック到達 | 到達している。Start座標クリックで `__qemuWasm64MouseEvents` が増え、`lastMouse` は `targetX=22,targetY=746` 付近を記録した。 |
| 体感フリーズの主因 | qcow2 lazy fileの同期HTTP Range読み込み。ブラウザmain thread上で `warning: using synchronous lazy file XHR on main browser thread` が出ている。 |
| HTTP配信単体 | 16MiB Rangeを `curl` で読むと約0.027-0.030秒、約570-627MB/s。WSLファイル読み込みや `serve-coop.py` 単体は主ボトルネックではない。 |
| `loadvm` の影響 | `m1-desktop-start-ready` 復帰時点で数GiBのqcow2 Range読み込みが必要。主に28-30GiB台の連続チャンクを大量に読むため、savevm RAM状態の読み戻しが重い。 |
| Startメニュー | 16MiB chunkでdesktop表示後120秒idleさせると、2回目クリック後にStartパネル、3回目クリック後に内容表示まで進んだ。クリック未到達ではなく、クリック後のWindows側I/O待ちが主因。 |

`lazy_chunk_mb` 比較:

| `lazy_chunk_mb` | desktop表示まで | desktop時点I/O | 最終I/O | Range p50/p90 | 判定 |
| --- | ---: | ---: | ---: | ---: | --- |
| 8 | 未完了 | - | - | - | 細かすぎて同期I/Oが詰まり、CDPの `Runtime.evaluate` がtimeout。 |
| 16 | 約40.5秒 | 149 requests / 約2341MiB | 159 requests / 約2501MiB | 約117ms / 約133ms | 現状最良。 |
| 16 + 120秒idle | 約40.6秒 | 149 requests / 約2341MiB | 194 requests / 約3061MiB | 約117ms / 約133ms | Startメニュー表示まで確認。 |
| 32 | 約42.9秒 | 85 requests / 約2645MiB | 93 requests / 約2901MiB | 約223ms / 約251ms | request数は減るが過剰取得が増え、16MiBより悪い。 |
| 64 | 約51.4秒 | 53 requests / 約3253MiB | 60 requests / 約3701MiB | 約430ms / 約486ms | 過剰取得が大きく、悪化。 |

収集物:

| ディレクトリ | 内容 |
| --- | --- |
| `E:\win\artifacts-win10-browser-io16-start-ready-20260517-r1` | 16MiB chunkの短時間クリック検証。 |
| `E:\win\artifacts-win10-browser-io16-idle120-click60-20260517-r1` | 16MiB chunkでdesktop後120秒idleし、Startメニューが開くことを確認。 |
| `E:\win\artifacts-win10-browser-io32-start-ready-20260517-r1` | 32MiB chunk検証。 |
| `E:\win\artifacts-win10-browser-io64-start-ready-20260517-r1` | 64MiB chunk検証。 |
| `E:\win\artifacts-win10-browser-io8-start-ready-20260517-r1` | 8MiB chunk timeout検証。 |

短期方針:

1. デスクトップ確認URLは `lazy_chunk_mb=16` と `loadvm=m1-desktop-start-ready` を標準にする。
2. 同じURLを再利用し、不要な `disk_url` cache-busterを付けない。ブラウザ/OS cacheの効果を妨げない。
3. desktop表示直後はWindows側の追加I/Oが続くため、操作可能判定にはCanvas更新だけでなく、I/O静穏化または一定idle時間を含める。

中期対策候補:

1. lazy file読み込みのread-ahead/prefetchを追加し、同期XHRの待ちをクリック操作前に先払いする。
2. `loadvm` によるRAM状態読み戻し量を減らす。内部snapshot依存を減らし、より小さい復帰点または通常boot後の軽量状態へ寄せる。
3. qcow2/read pathのI/O統計をruntime側に常設し、`__qemuWasm64LazyFetchStats` のような形でCDPなしでも確認できるようにする。

### 2026-05-17 I/O設計更新

上記の中期対策1と3をWSL側へ実装した。`publish.sh` が生成済み
Emscripten loaderの `FS_createLazyFile` を追加パッチし、同期XHRだけに
依存していたread pathへ「適応read-ahead + 非同期prefetch + runtime統計」
を入れる。

| 項目 | 実装 |
| --- | --- |
| 標準chunk | `module-win10-installed.js` の既定を `lazy_chunk_mb=16` に変更。 |
| 同期read-ahead | `lazy_read_ahead_chunks=1` で明示opt-in。連続chunk miss時だけ同期Range窓を広げる。標準は `0`。 |
| 非同期prefetch | `lazy_prefetch_chunks=2`、`lazy_prefetch_max_inflight=2` で明示opt-in。miss後に次chunkをRange fetchで先読みする。標準は `0`。 |
| 統計 | `globalThis.__qemuWasm64LazyFetchStats` / `Module.lazyFileStats` を常設。sync/prefetch request数、bytes、prefetch hit、cache hit、inflight、recent rangesを出す。 |
| 検証取得 | `win10-boot-watch.js`、`win10-input-smoke.js`、`E:\win\probe-browser-io.mjs` がlazy fetch statsをsummaryに保存する。 |
| 配信 | `serve-coop.py` をthreaded server化し、prefetch実験時にbackground Rangeがforeground requestをhead-of-line blockしないようにした。 |

実測では、prefetch/read-ahead無効の安定経路はdesktop復帰まで通った一方、
prefetch/read-ahead有効時は現行 `loadvm` traceで悪化したため、既定値は
「16MiB chunk + 統計常設」の安定寄りに戻した。この設計は最終形のOPFS
block driverを置き換えるものではなく、現在のqcow2/raw lazy file経路を
止めずに、main thread同期I/Oの観測不能性をなくし、先読み実験を安全に
切り替えるための橋渡しである。通常確認URLでは `disk_url` cache-busterを
省き、ブラウザ/OS cache効果を殺さない。

検証:

| Artifact | 設定 | 結果 |
| --- | --- | --- |
| `E:\win\artifacts-win10-browser-io-stable-default-20260517-r1` | `lazy_chunk_mb=16`, read-ahead/prefetch既定off | desktop復帰 `ready=true`、Range 149本、約2369MiB、p50約114.6ms、mouse events 9、`__qemuWasm64LazyFetchStats` 取得成功。 |
| `E:\win\artifacts-win10-browser-io-prefetch-threaded-20260517-r1` | read-ahead 1 / prefetch 2 / threaded server | 180秒でcanvas更新なし。prefetch request 5、prefetch hit 0。既定化は却下し、opt-in実験扱い。 |

### 初回マイルストーン

> M1: Win10 installed image がブラウザ内でOOBEまたはデスクトップを表示する
> 範囲: ネットワークなし、音声なし、GPU 3Dなし、単一ユーザー操作。
> 成功条件: Chrome系ブラウザでCanvas表示、キーボード入力、マウスクリック、再起動前までの安定操作を確認。
> 除外: Windowsイメージ配布、プロダクトキー管理、Windows Update、実用速度保証。
