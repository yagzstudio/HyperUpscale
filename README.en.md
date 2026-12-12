<div align="center">

# 🖼️ HyperUpscaler

**A high-quality image upscaler for Windows, written in pure Win32 + C++17 with zero external dependencies.**

![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-0078D6?style=flat-square&logo=windows&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Build](https://img.shields.io/badge/build-MinGW--w64%20%7C%20TDM--GCC-success?style=flat-square)
![License](https://img.shields.io/badge/license-MIT-green?style=flat-square)

🇹🇷 [Türkçe](README.md) · 🇬🇧 **English**

</div>

---

## 🎯 Overview

HyperUpscaler enlarges images up to 16x (32x with the exaggeration lock unlocked) and ships as a single native `.exe`. No Qt, no .NET, no OpenCV — only the `stb` single-header libraries for image I/O.

## ✨ Features

- **9 resampling kernels** — Lanczos, Catmull-Rom, Mitchell-Netravali (custom B/C), Hermite, Bilinear, Nearest, Blackman-Sinc, Spline36 and Box.
- **Correct color pipeline** — Linear-light processing, premultiplied alpha and anti-ringing clamp reduce halos and color shifts.
- **Iterative upscaling** — 2x steps with inter-pass CAS for cleaner edges at large factors.
- **Pre-processing** — 3×3 median (hot pixels), bilateral denoise, chromatic aberration correction.
- **Post-processing** — AMD FidelityFX CAS (overdrive), unsharp mask, contrast, vibrance, film grain.
- **5 preview modes** — Original, Upscaled, Before/After (draggable divider), 1:1 detail (pan/zoom), Difference map.
- **Batch processing** — Multi-file selection or drag-and-drop with automatic saving.
- **Clipboard** — `Ctrl+V` to paste, `Ctrl+C` to copy the result.
- **Profile system** — Save/load every setting as `.ini`.
- **Live histogram** — RGB + luma, 256 levels.
- **Multi-threaded** — Automatic parallelism via `std::thread`.
- **Dependency-free output** — PNG, JPEG, BMP, TGA and TIFF (RGBA).

## 🧠 Algorithms

| Algorithm | Character | Typical use |
|---|---|---|
| **Lanczos** (2–6 lobes) | Sharpest, slight ringing | Photos, landscapes |
| **Catmull-Rom** | Balanced sharpness | General purpose (default) |
| **Mitchell-Netravali** | Adjustable B/C smoothing | Portraits, noisy sources |
| **Hermite** | Ringing-free, soft | Small factors |
| **Bilinear** | Very fast, smooth | Preview, quick jobs |
| **Nearest** | Keeps pixels crisp | Pixel art, UI/icons |
| **Blackman-Sinc** | Clean sharpness, low ringing | Detailed photos |
| **Spline36** | Sharp and clean for video | Anime, cartoons |
| **Box** | Averaging / shrinking | Downscale, textures |

### Pipeline

```text
Source image
  └─ (optional) 3×3 median → bilateral denoise → CA correction
      └─ Iterative 2x resize (selected kernel)
          └─ Inter-pass CAS
              └─ Final CAS → Unsharp Mask → Contrast / Vibrance / Grain
                  └─ PNG / JPEG / BMP / TGA / TIFF
```

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for technical details.

## 🚀 Install

### Prebuilt binary

1. Download `HyperUpscaler.exe` from [Releases](https://github.com/yagzstudio/HyperUpscale/releases).
2. Run it — no installation required.

> Windows 10/11 x64 only.

### Build from source

Requires **MinGW-w64** or **TDM-GCC** (C++17 `g++`).

```bat
git clone https://github.com/yagzstudio/HyperUpscale.git
cd HyperUpscale
g++ -std=c++17 -O3 -march=native main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32
```

Drop `-march=native` for a distributable binary. For a static single-file build add `-static -static-libgcc -static-libstdc++`.

Windows script: [`build.bat`](build.bat) · CMake: `cmake -B build -G "MinGW Makefiles" && cmake --build build --config Release`

## 🎮 Usage

### Single image

1. **Open Image**, paste from clipboard, or drag-and-drop onto the window.
2. Pick a factor (2x–16x) or a custom pixel size.
3. Apply a preset or tune algorithms/filters manually.
4. Press **Start Upscale** (`Space`).
5. Save (`Ctrl+S`) or copy to clipboard (`Ctrl+C`).

### Batch

- Choose **Batch** and select multiple files, or drop several files onto the window.
- Results are written next to the source as `name_up_WxH.<ext>`.
- Press `Esc` to cancel.

### Presets

| Preset | What it does |
|---|---|
| **Photo** | Catmull-Rom + linear-light + iterative upscaling + CAS |
| **Ultra Detail** | Lanczos 4-lobe + USM + strong CAS |
| **Anime** | Spline36 + strong anti-ringing + denoise |
| **Pixel Art** | Nearest, color processing off |
| **Speed Demon** | Bilinear + light CAS |

Sample profiles live in [`profiles/`](profiles/).

### Shortcuts

| Key | Action |
|---|---|
| `Ctrl+O` | Open image |
| `Ctrl+S` | Save |
| `Ctrl+V` | Paste from clipboard |
| `Ctrl+C` | Copy result |
| `Space` | Start upscale |
| `Esc` | Cancel |
| `1` – `5` | Preview modes |

## 📂 Project layout

```text
HyperUpscale/
├─ main.cpp                 # Win32 UI, async worker, preview, clipboard
├─ engine.hpp               # Upscale engine, filters, I/O, INI profiles
├─ stb_image.h              # Image decoding (stb)
├─ stb_image_write.h        # PNG/JPEG/BMP/TGA encoding (stb)
├─ CMakeLists.txt
├─ build.bat
├─ profiles/                # Sample .ini profiles
├─ docs/
│  ├─ banner.svg
│  └─ ARCHITECTURE.md
└─ .github/workflows/build.yml
```

## ⚡ Performance notes

- Peak memory is roughly `width × height × 4 bytes × 2.3` including intermediate buffers.
- Target size and **estimated RAM** are shown live in the UI.
- 32 GB RAM is recommended for very large (8K+) outputs; the limit is 16384 px with the exaggeration lock off.
- Disabling iterative upscaling is faster but lowers quality at large factors.
- A thread count of `0` uses all logical cores.

## ⚠️ Known limitations

- Windows only (Win32 API).
- EXIF orientation is ignored; rotated phone photos may appear sideways.
- 16-bit / HDR images are reduced to 8-bit RGBA.
- Preview is drawn with GDI; very large images are shown through a 1400 px preview.

## 📜 License

MIT — see [LICENSE](LICENSE). Image I/O by [stb](https://github.com/nothings/stb); sharpening inspired by AMD FidelityFX CAS.
