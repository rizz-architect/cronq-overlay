# Cronq Overlay — Open-Source Direct Edition

Lightweight C++17 + WebView2 desktop overlay built for **restricted, shared, and college PCs**:

- **No Administrator privileges** (`asInvoker`, zero UAC prompts, no `Program Files` writes, no Windows Service).
- **No Launcher or Password/License key** — extract anywhere and double-click `cronqw.exe` to open directly.
- **Zero blocked gates** — no external license servers, telemetry, or installer certificates required.
- **Fully Portable (`portable.flag`)** — keeps `config.ini`, `snaps\`, and WebView2 data inside `.\data\` next to `cronqw.exe` (works from `Downloads`, `Desktop`, or a USB drive).

## Quick Start (Prebuilt Release ZIP)

1. Download **`cronq-direct-win64.zip`** from [**Releases**](https://github.com/rizz-architect/cronq-overlay/releases/latest).
2. Extract all files into any writable folder.
3. Double-click **`cronqw.exe`**.

### Hotkeys (`Alt + Key` defaults, editable in `.\data\config.ini`)

| Shortcut | Action |
| --- | --- |
| `Alt + X` / `Shift + C` / Mouse Side-Button (`XBUTTON2`) | Show / Hide overlay |
| `Alt + C` / `Alt + Shift + C` | Toggle transparent camouflage |
| `Alt + T` | Toggle Dark / Light tone |
| `Alt + G` | Toggle click-through ghost mode |
| `Alt + A` / `Alt + S` | Decrease / Increase opacity |
| `Alt + F` / `Alt + D` | Fullscreen / Default size |
| `Alt + M` | Mirror / Exclusive typing mode |
| `Alt + W` / `XBUTTON1` | Start Ghost Typer |
| `Alt + P` | Take screenshot snap (saved in `.\data\snaps\`) |
| `Ctrl + Alt + C` / `Ctrl + Alt + V` | Read selected text / Send retained text |
| `Alt + K` -> `Alt + K + X` | Temporary Lock / Unlock |

Stop cleanly anytime via **`cronq.exe kill`** or `Alt + Shift + K`.

## Build From Source (Windows x64)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File windows/installer/make-direct-dist.ps1
```

To configure and run the unit test suite (`24/24`):

```powershell
cmake -S windows -B windows/build -A x64 -DCRONQ_WEBVIEW2=ON
cmake --build windows/build --config Release
ctest --test-dir windows/build -C Release --output-on-failure
```
