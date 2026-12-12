🇹🇷 [Türkçe](README.md) | 🇬🇧 **English**

# HyperUpscaler

![HyperUpscaler banner](docs/banner.svg)

A high-quality image upscaling application written in **pure Win32 API + C++17** with no external runtime dependencies. Compiles into a single `.exe`; no Qt, .NET, or OpenCV required.

[![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11-0078D6?logo=windows)](https://github.com/yagzstudio/HyperUpscale)
[![Language](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)](https://isocpp.org/)
[![Compiler](https://img.shields.io/badge/build-MinGW--w64%20%7C%20TDM--GCC-success)](https://www.mingw-w64.org/)
[![License](https://img.shields.io/badge/license-MIT-green)](LICENSE)

---

## Highlights

- **9 resampling kernels** — Lanczos, Catmull-Rom, Mitchell-Netravali (custom B/C), Hermite, Bilinear, Nearest, Blackman-Sinc, Spline36, and Box.
- **Accurate color pipeline** — linear-light processing, premultiplied alpha, and anti-ringing clamp to reduce halos and color shifts.
- **Iterative upscaling** — 2x steps with inter-pass CAS at large scale factors for cleaner edges.
- **Pre-processing** — 3×3 median (hot pixel removal), bilateral denoising, and chromatic aberration (CA) correction.
- **Post-processing** — AMD FidelityFX CAS (overdrive above 1.0), unsharp mask, contrast, vibrance, and film grain.
- **5 preview modes** — Original, Upscaled, Before/After (draggable split curtain), 1:1 detail (pan/zoom), and Difference Map.
- **Batch processing** — multi-file selection or drag-and-drop with automatic saving.
- **Clipboard support** — paste with `Ctrl+V`, copy result with `Ctrl+C`.
- **Profile system** — save / load all settings as `.ini` files.
- **Live histogram** — RGB + luma, 256 levels.
- **Multi-threaded** — automatic parallelization with `std::thread` based on core count.
- **Scale factor up to 16x** (32x / 32768 px with overkill lock disabled), target size up to 16384 px.
- **Dependency-free output** — PNG, JPEG, BMP, TGA, and RGBA-supported TIFF (built-in writer).

---

## Interface

- **Left panel (scrollable):** source selection, preset profiles, size/scale factor, algorithm and filter settings, output format.
- **Top bar:** `Upscale Başlat` (Start Upscale), `İptal` (Cancel), `Kaydet` (Save), `Kopyala` (Copy), `Klasörde Göster` (Show in Folder), and 5 view tabs.
- **Center canvas:** preview; drag the curtain in split view, zoom with the mouse wheel in 1:1 mode.
- **Bottom bar:** status messages, duration/speed info, and live histogram.

> Note: The UI language is Turkish; in-code comments are also written in Turkish.

---

## Algorithms

| Algorithm | Character | Typical use |
|---|---|---|
| **Lanczos** (2–6 lobes) | Sharpest, slight ringing tendency | Photos, landscapes |
| **Catmull-Rom** | Balanced sharpness, low artifacts | General purpose (default) |
| **Mitchell-Netravali** | Smoothing with adjustable B/C | Portraits, noisy sources |
| **Hermite** | Ringing-free, soft | Small scale factors |
| **Bilinear** | Very fast, soft | Previews, quick jobs |
| **Nearest** | Preserves pixels | Pixel art, UI/icons |
| **Blackman-Sinc** | Clean sharpness, low ringing | Detailed photography |
| **Spline36** | Sharp and clean for video/anime | Anime, cartoons |
| **Box** | Averaging / downscaling | Downscaling, textures |

### Processing pipeline

```
Source image
  └─ (optional) 3×3 median → bilateral denoise → CA correction
      └─ Iterative 2x resize (selected kernel)
          └─ Inter-pass CAS
              └─ Final CAS → Unsharp Mask → Contrast / Vibrance / Grain
                  └─ PNG / JPEG / BMP / TGA / TIFF
```

See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for detailed technical notes.

---

## Quick Start

### Prebuilt `.exe`

1. Download `HyperUpscaler.exe` from the [Releases](https://github.com/yagzstudio/HyperUpscale/releases) page.
2. Run it — no installation required.

> Targets Windows 10/11 x64 only.

### Building from source

Requirement: **MinGW-w64** or **TDM-GCC** (`g++` with C++17 support).

```bat
git clone https://github.com/yagzstudio/HyperUpscale.git
cd HyperUpscale
```

```bat
g++ -std=c++17 -O3 -march=native main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32
```

- `-march=native` compiles only for your own machine. Remove it for a distributable binary.
- If a single-file, static executable is desired:

```bat
g++ -std=c++17 -O2 main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32 ^
    -static -static-libgcc -static-libstdc++
```

Ready-to-use script on Windows: [`build.bat`](build.bat)

### With CMake

```bat
cmake -B build -G "MinGW Makefiles"
cmake --build build --config Release
```

The CMake configuration is in [`CMakeLists.txt`](CMakeLists.txt); MSVC can also be tried, though MinGW-w64 is officially tested.

---

## Usage

### Single image

1. Click **Görsel Seç** (Select Image), paste from clipboard, or drag-and-drop onto the window.
2. Choose a scale factor (2x–16x) or a custom pixel size.
3. Apply a preset profile or adjust the algorithm/filters manually.
4. **Upscale Başlat** (Start Upscale) (`Space`).
5. Save the result (`Ctrl+S`) or copy to clipboard (`Ctrl+C`).

### Batch processing

- Select multiple files with **Toplu İşlem** (Batch Process) or drop multiple files onto the window.
- Results are saved next to the source file as `name_up_WxH.<ext>`.
- Can be canceled during processing with `Esc`.

### Preset profiles

| Profile | What it does |
|---|---|
| **Fotoğraf** (Photo) | Catmull-Rom + linear-light + iterative upscaling + CAS |
| **Ultra Detay** (Ultra Detail) | Lanczos 4 lobes + USM + strong CAS |
| **Anime** | Spline36 + strong anti-ringing + denoise |
| **Pixel Art** | Nearest, color processing disabled |
| **Hız Canavarı** (Speed Demon) | Bilinear + light CAS |

Sample preset profiles: [`profiles/`](profiles/)

### Keyboard shortcuts

| Shortcut | Function |
|---|---|
| `Ctrl+O` | Open image |
| `Ctrl+S` | Save |
| `Ctrl+V` | Paste from clipboard |
| `Ctrl+C` | Copy result to clipboard |
| `Space` | Start upscale |
| `Esc` | Cancel operation |
| `1` – `5` | View modes |

---

## Project Structure

```
HyperUpscale/
├─ main.cpp                 # Win32 UI, async worker, preview, clipboard
├─ engine.hpp               # Upscale engine, filters, I/O, INI profiles
├─ stb_image.h              # Image reading (stb)
├─ stb_image_write.h        # PNG/JPEG/BMP/TGA writing (stb)
├─ CMakeLists.txt
├─ build.bat
├─ profiles/                # Sample .ini profiles
├─ docs/
│  ├─ banner.svg
│  └─ ARCHITECTURE.md
└─ .github/workflows/build.yml
```

---

## Performance Notes

- Approximate target memory requirement: `width × height × 4 bytes × 2.3` (including intermediate buffers).
- Target dimensions and **estimated RAM** are shown live in the interface.
- For large outputs (e.g. 8K+), 32 GB RAM is recommended; the upper limit is 16384 px when `Abartı Kilidi` (Overkill Lock) is off.
- Disabling iterative upscaling improves speed but reduces quality at very large scale factors.
- Setting threads to `0` uses all logical cores.

## Known Limitations

- Windows only (Win32 API).
- EXIF orientation metadata is not read; rotated phone photos may appear with incorrect orientation.
- 16-bit / HDR images are downconverted to 8-bit RGBA.
- Preview is rendered with GDI; for very large images, the canvas displays a 1400 px preview.

---

## Contributing

Contributions are welcome. Please read [`CONTRIBUTING.md`](CONTRIBUTING.md) and submit your changes via a PR.

## License

This project is licensed under the [MIT License](LICENSE).

## Acknowledgments

- [stb](https://github.com/nothings/stb) — image reading/writing.
- Contrast-adaptive sharpening implementation inspired by AMD FidelityFX **CAS**.
- The Win32 community and all contributors.

---

<details>
<summary><b>English summary</b></summary>

HyperUpscaler is a dependency-free, native Windows image upscaler written in C++17 with the Win32 API. It ships nine resampling kernels, a linear-light pipeline with premultiplied alpha and anti-ringing, iterative 2x upscaling with inter-pass CAS, pre-processing (median/bilateral/CA), post-processing (CAS, USM, contrast, vibrance, grain), batch processing, clipboard support, `.ini` profiles and five preview modes.

Build with MinGW-w64:

```bat
g++ -std=c++17 -O3 main.cpp -o HyperUpscaler.exe -mwindows -lcomdlg32 -lgdi32 -lshell32
```

Licensed under MIT.

</details>
