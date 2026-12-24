[🇧🇷 Português](README.md) · 🇺🇸 English

# Brisa VNC

Two small touch apps for **[Brisa OS](https://github.com/Brisa-OS/brisa-os)**, a lightweight, touch-first Linux
system for old tablets:

- **Brisa VNC** (`cliente/`): a VNC client made for fingers (libvncclient + cairo): *Fit* or *1:1* view, tap =
  click, hold = right click, drag, ▲ ▼ for the mouse wheel and the on-screen keyboard for the remote computer. The
  password is never saved.
- **Brisa VNC Server** (`compartilhar/`): shares the tablet screen with x11vnc and a **new 6-digit password every
  time**, shown on the screen; optional view-only mode; it keeps running until you press *Stop*.

Both are Brisa store apps (recipes in `loja/`).

## Contents

| Folder | What |
|---|---|
| `cliente/` | `vnc.c` + `Makefile` (client) |
| `compartilhar/` | `vnc-servidor.c` + `Makefile` (server) |
| `loja/` | Brisa store recipes and icons |

## Build

Inside `brisa-os` the packages are built by Buildroot (`scripts/03-build-linux.sh`). Outside it, on Linux with X11,
libvncclient and cairo, using the `estacao.h` header from [brisa-base](https://github.com/Brisa-OS/brisa-base):

```bash
make -C cliente ESTACAO=<path to brisa-base>
make -C compartilhar ESTACAO=<path to brisa-base>
```

The server needs `x11vnc` installed.

## Hardware

Brisa OS was built and tested on **one specific device**. Other hardware needs adapting (the DTS, U-Boot, drivers
and touch calibration are this tablet's), but the interface, the store and the apps do not depend on it: see
[which tablets are most likely to work](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/compatibility.md) and
[how to port it](https://github.com/Brisa-OS/brisa-os/blob/main/docs/en/porting.md).

| Item | Part |
|---|---|
| Tablet | **Ainol Novo 7 Rainbow** (7"), generic **SC3076N_V02** mainboard (revision V02, 2012; used by several brands) |
| SoC | **Allwinner A13** (sun5i): single **ARM Cortex-A8** core at 1 GHz, **Mali-400 MP1** GPU (Mesa/lima) |
| PMIC | X-Powers **AXP209** |
| RAM | **512 MB** DDR3 (2× SK Hynix H5TQ2G83EFR, 16-bit bus) |
| Storage | 4 GB **Hynix H27UBG8T2BTR** NAND (MLC, used in SLC mode = ~2 GB) + microSD |
| Display | 7" RGB LCD, **800×480**, LED backlight |
| Touch | capacitive, LT70020A1 sensor with a **Silead GSL1680** controller (I2C) |
| Wi-Fi | **Realtek RTL8188EUS** (USB, 802.11n; swapped in by the author, `rtl8xxxu` driver). Original: MediaTek MT7601U |
| Battery | 3.7 V, 2300 mAh |
| Buttons | Power, Volume −/+, Home (LRADC) |
| Ports | micro-USB OTG (also used in FEL mode for flashing), microSD, DC charger, headphones |

Details, board photos and the reverse-engineering diary (in Portuguese): [`docs/01-hardware.md`](https://github.com/Brisa-OS/brisa-os/blob/main/docs/01-hardware.md).

## Authors

Created together by **Alan Grossi** and **Claude** (Anthropic) in 2026: Alan defines the product, builds and tests
the hardware and approves every release; Claude, through Claude Code, writes the code, the build scripts and the
documentation. Commits carry both names.

## License

GPL-3.0 or later.
