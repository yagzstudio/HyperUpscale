<div align="center">

# 🖼️ HyperUpscaler

**Saf Win32 + C++17 ile yazılmış, harici bağımlılığı olmayan yüksek kaliteli görsel büyütme aracı.**

![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11%20x64-0078D6?style=flat-square&logo=windows&logoColor=white)
![C++](https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Derleyici](https://img.shields.io/badge/build-MinGW--w64%20%7C%20TDM--GCC-success?style=flat-square)
![Lisans](https://img.shields.io/badge/lisans-MIT-green?style=flat-square)

🇹🇷 **Türkçe** · 🇬🇧 [English](README.en.md)

</div>

---

## 🎯 Nedir?

HyperUpscaler, görselleri 16x'e kadar (abartı kilidiyle 32x) büyüten, tek bir `.exe` olarak derlenen native bir Windows uygulamasıdır. Qt, .NET veya OpenCV gerekmez; görsel okuma/yazma için yalnızca `stb` başlık dosyaları kullanılır.

## ✨ Özellikler

- **9 yeniden örnekleme çekirdeği** — Lanczos, Catmull-Rom, Mitchell-Netravali (özel B/C), Hermite, Bilinear, Nearest, Blackman-Sinc, Spline36 ve Box.
- **Doğru renk boru hattı** — Linear-light işleme, premultiplied alpha ve anti-ringing clamp ile haleler ve renk kaymaları azalır.
- **Kademeli büyütme** — Büyük çarpanlarda 2x'lik adımlar + ara adım CAS ile daha temiz kenarlar.
- **Ön işleme** — 3×3 medyan (hot pixel), bilateral gürültü temizleme, kromatik aberasyon (CA) düzeltme.
- **Son işleme** — AMD FidelityFX CAS (overdrive), unsharp mask, kontrast, vibrance, film grain.
- **5 önizleme modu** — Orijinal, Upscaled, Önce/Sonra (sürüklenebilir perde), 1:1 detay (pan/zoom), Fark haritası.
- **Toplu işleme** — Çoklu dosya seçimi veya sürükle-bırak ile otomatik kayıt.
- **Pano desteği** — `Ctrl+V` ile yapıştır, `Ctrl+C` ile sonucu kopyala.
- **Profil sistemi** — Tüm ayarları `.ini` olarak kaydet / yükle.
- **Canlı histogram** — RGB + luma, 256 seviye.
- **Çok iş parçacıklı** — `std::thread` ile çekirdek sayısına göre otomatik paralelleştirme.
- **Bağımlılıksız çıktı** — PNG, JPEG, BMP, TGA ve RGBA destekli TIFF.

## 🧠 Algoritmalar

| Algoritma | Karakter | Tipik kullanım |
|---|---|---|
| **Lanczos** (2–6 lob) | En keskin, hafif ringing eğilimli | Fotoğraf, manzara |
| **Catmull-Rom** | Dengeli keskinlik, az artefakt | Genel amaçlı (varsayılan) |
| **Mitchell-Netravali** | Ayarlanabilir B/C ile yumuşatma | Portre, gürültülü kaynak |
| **Hermite** | Ringing'siz, yumuşak | Küçük çarpanlar |
| **Bilinear** | Çok hızlı, yumuşak | Önizleme, hızlı iş |
| **Nearest** | Pikselleri korur | Pixel art, UI/ikon |
| **Blackman-Sinc** | Temiz keskinlik, düşük ringing | Detaylı fotoğraf |
| **Spline36** | Video/anime için keskin ve temiz | Anime, çizgi film |
| **Box** | Ortalama / küçültme | Downscale, doku |

### İşlem boru hattı

```text
Kaynak görsel
  └─ (opsiyonel) 3×3 medyan → bilateral denoise → CA düzeltme
      └─ Kademeli 2x resize (seçilen çekirdek)
          └─ Ara adım CAS
              └─ Son CAS → Unsharp Mask → Kontrast / Vibrance / Grain
                  └─ PNG / JPEG / BMP / TGA / TIFF
```

Teknik ayrıntılar için [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## 🚀 Kurulum

### Hazır `.exe`

1. [Releases](https://github.com/yagzstudio/HyperUpscale/releases) sayfasından `HyperUpscaler.exe` indirin.
2. Çalıştırın — kurulum gerekmez.

> Yalnızca Windows 10/11 x64 hedeflenir.

### Kaynaktan derleme

Gereksinim: **MinGW-w64** veya **TDM-GCC** (C++17 destekli `g++`).

```bat
git clone https://github.com/yagzstudio/HyperUpscale.git
cd HyperUpscale
```

```bat
g++ -std=c++17 -O3 -march=native main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32
```

`-march=native` yalnızca kendi makineniz için derler; dağıtılabilir çıktı için kaldırın.

Statik, tek dosya çıktı:

```bat
g++ -std=c++17 -O2 main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32 ^
    -static -static-libgcc -static-libstdc++
```

Windows'ta hazır script: [`build.bat`](build.bat) · CMake ile: `cmake -B build -G "MinGW Makefiles" && cmake --build build --config Release`

## 🎮 Kullanım

### Tek görsel

1. **Görsel Seç**, panodan yapıştır veya pencereye sürükle-bırak.
2. Çarpan (2x–16x) veya özel piksel boyutu seçin.
3. Hazır bir profil uygulayın ya da algoritma/filtreleri elle ayarlayın.
4. **Upscale Başlat** (`Space`).
5. Sonucu kaydedin (`Ctrl+S`) veya panoya kopyalayın (`Ctrl+C`).

### Toplu işleme

- **Toplu İşlem** ile birden fazla dosya seçin veya dosyaları pencereye bırakın.
- Sonuçlar kaynak dosyanın yanına `ad_up_WxH.<uzantı>` olarak kaydedilir.
- İşlem sırasında `Esc` ile iptal edilebilir.

### Hazır profiller

| Profil | Ne yapar |
|---|---|
| **Fotoğraf** | Catmull-Rom + linear-light + kademeli büyütme + CAS |
| **Ultra Detay** | Lanczos 4 lob + USM + güçlü CAS |
| **Anime** | Spline36 + güçlü anti-ringing + denoise |
| **Pixel Art** | Nearest, renk işlemesi kapalı |
| **Hız Canavarı** | Bilinear + hafif CAS |

Örnek profiller: [`profiles/`](profiles/)

### Klavye kısayolları

| Kısayol | İşlev |
|---|---|
| `Ctrl+O` | Görsel aç |
| `Ctrl+S` | Kaydet |
| `Ctrl+V` | Panodan yapıştır |
| `Ctrl+C` | Sonucu panoya kopyala |
| `Space` | Upscale başlat |
| `Esc` | İşlemi iptal et |
| `1` – `5` | Görünüm modları |

## 📂 Proje yapısı

```text
HyperUpscale/
├─ main.cpp                 # Win32 arayüzü, asenkron işçi, önizleme, pano
├─ engine.hpp               # Upscale motoru, filtreler, I/O, INI profilleri
├─ stb_image.h              # Görsel okuma (stb)
├─ stb_image_write.h        # PNG/JPEG/BMP/TGA yazma (stb)
├─ CMakeLists.txt
├─ build.bat
├─ profiles/                # Örnek .ini profilleri
├─ docs/
│  ├─ banner.svg
│  └─ ARCHITECTURE.md
└─ .github/workflows/build.yml
```

## ⚡ Performans notları

- Hedef bellek ihtiyacı yaklaşık `genişlik × yükseklik × 4 bayt × 2.3` (ara tamponlar dahil).
- Arayüzde hedef boyut ve **tahmini RAM** canlı gösterilir.
- Büyük çıktılarda (8K+) 32 GB RAM önerilir; abartı kilidi kapalıyken üst sınır 16384 px'dir.
- Kademeli büyütmeyi kapatmak hız kazandırır ama çok büyük çarpanlarda kaliteyi düşürür.
- `0` thread değeri tüm mantıksal çekirdekleri kullanır.

## ⚠️ Bilinen sınırlamalar

- Yalnızca Windows (Win32 API).
- EXIF yön bilgisi okunmaz; döndürülmüş telefon fotoğrafları yanlış gelebilir.
- 16-bit / HDR görseller 8-bit RGBA'ya indirgenir.
- Önizleme GDI ile çizilir; çok büyük görseller 1400 px'lik önizleme üzerinden gösterilir.

## 📜 Lisans

MIT — bkz. [LICENSE](LICENSE). Görsel I/O için [stb](https://github.com/nothings/stb), keskinleştirme için AMD FidelityFX CAS'ten esinlenilmiştir.
