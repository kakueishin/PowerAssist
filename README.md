# Power Assist

A lightweight **Windows desktop power-management utility**: scheduled shutdown, cancel, instant shutdown, sleep, and lock — all in a single glassmorphism interface. One standalone exe, zero dependencies, double-click to run.

![Screenshot](assets/screenshot.png)

## Features

- **Scheduled shutdown** — pick a time (24-hour clock); a time that has already passed rolls over to tomorrow
- **Cancel** — abort a scheduled shutdown at any time
- **Instant shutdown** — 5-second countdown with a confirmation dialog; can be aborted
- **Sleep** — via `SetSuspendState`, with the required privilege acquired automatically
- **Lock** — via `LockWorkStation`, locks the workstation immediately
- **Interface** — fully custom-drawn with GDI+: frosted-glass capsules, highlight on hover, color change on selection, soft shadows. No native controls, no third-party UI framework

## Usage

1. Run `Power Assist.exe` (no install, no admin rights). The current system time is shown by default and keeps ticking until you set a time.
2. Click the **upper / lower half** of a time capsule to adjust hours / minutes (mouse wheel works too). **Double-click a number** to enter edit mode and type digits directly (Tab switches hour/minute, Enter confirms, Esc cancels).
3. Click **▶ Confirm** — the status bar shows the countdown ("shuts down in Xh Ym").
4. Click **Cancel** to abort; **Shut Down Now** asks for confirmation.
5. Drag the top area to move the window; click ✕ to close.

> Note: scheduling relies on the system `shutdown.exe`; a reboot clears any pending schedule, so set it again afterwards.
>
> The scheduled target is persisted to `schedule.dat` next to the exe — the time digits turn **red** with a live countdown, and reopening the app restores the pending schedule.

## Build from Source

**Requirements**: Windows + MinGW-w64 `g++` and `windres` (e.g. w64devkit)

```bash
windres src/res.rc -O coff -o src/res.o
g++ -O2 -Wall -mwindows -x c++ src/PowerAssist.c -x none src/res.o -lgdiplus -lpowrprof -o "Power Assist.exe"
```

The resulting `Power Assist.exe` runs standalone — no runtime libraries required.

## Technical Notes

| Item | Detail |
|------|--------|
| Language | C / C++ (GDI+ C++ headers, compiled with g++) |
| UI | Win32 + GDI+, fully custom-drawn (rounded gradients, translucency, frost grain, anti-aliasing) |
| OS | Windows 10 1903+ / Windows 11 (UTF-8 code page declared in the manifest) |
| Shutdown / Sleep / Lock | `shutdown.exe` (CREATE_NO_WINDOW), `SetSuspendState`, `LockWorkStation` |
| Dependencies | None — only system `gdiplus` and `powrprof` |

## Project Structure

```
PowerAssist/
├─ src/
│  ├─ PowerAssist.c     # Main program (UI rendering + logic)
│  ├─ manifest.xml      # UTF-8 code page + comctl32 v6
│  └─ res.rc            # Resources: manifest + icon
├─ assets/
│  ├─ power_red.ico     # App icon (multiple sizes)
│  ├─ power_red.png
│  └─ screenshot.png    # UI preview
└─ README.md
```

## License

[MIT License](LICENSE)
