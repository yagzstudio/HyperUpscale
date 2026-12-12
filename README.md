🇹🇷 **Türkçe** | 🇬🇧 [English](README.en.md)
# HyperUpscaler

![HyperUpscaler banner](docs/banner.svg)

**Saf Win32 API + C++17** ile yazılmış, harici çalışma zamanı bağımlılığı olmayan yüksek kaliteli görsel büyütme (upscale) uygulaması. Tek bir `.exe` olarak derlenir; Qt, .NET veya OpenCV gerekmez.

[![Platform](https://img.shields.io/badge/platform-Windows%2010%2F11-0078D6?logo=windows)](https://github.com/yagzstudio/HyperUpscale)
[![Dil](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus)](https://isocpp.org/)
[![Derleyici](https://img.shields.io/badge/build-MinGW--w64%20%7C%20TDM--GCC-success)](https://www.mingw-w64.org/)
[![Lisans](https://img.shields.io/badge/license-MIT-green)](LICENSE)

---

## Öne Çıkanlar

- **9 yeniden örnekleme çekirdeği** — Lanczos, Catmull-Rom, Mitchell-Netravali (özel B/C), Hermite, Bilinear, Nearest, Blackman-Sinc, Spline36 ve Box.
- **Doğru renk boru hattı** — linear-light işleme, premultiplied alpha ve anti-ringing clamp ile haleler ve renk kaymaları azaltılır.
- **Kademeli (iterative) büyütme** — büyük çarpanlarda 2x'lik adımlar + ara adım CAS ile daha temiz kenarlar.
- **Ön işleme** — 3×3 medyan (hot pixel), bilateral gürültü temizleme ve kromatik aberasyon (CA) düzeltme.
- **Son işleme** — AMD FidelityFX CAS (1.0 üzeri overdrive), unsharp mask, kontrast, vibrance ve film grain.
- **5 önizleme modu** — Orijinal, Upscaled, Önce/Sonra (sürüklenebilir perde), 1:1 detay (pan/zoom) ve Fark Haritası.
- **Toplu işleme** — çoklu dosya seçimi veya sürükle-bırak ile otomatik kayıt.
- **Pano desteği** — `Ctrl+V` ile yapıştır, `Ctrl+C` ile sonucu kopyala.
- **Profil sistemi** — tüm ayarları `.ini` olarak kaydet / yükle.
- **Canlı histogram** — RGB + luma, 256 seviye.
- **Çok iş parçacıklı** — `std::thread` ile çekirdek sayısına göre otomatik paralelleştirme.
- **16x'e kadar çarpan** (abartı kilidi ile 32x / 32768 px), 16384 px'e kadar hedef boyut.
- **Bağımlılıksız çıktı** — PNG, JPEG, BMP, TGA ve RGBA destekli TIFF (yerleşik yazıcı).

---

## Arayüz

- **Sol panel (kaydırılabilir):** kaynak seçimi, hazır profiller, boyut/çarpan, algoritma ve filtre ayarları, çıktı formatı.
- **Üst çubuk:** `Upscale Başlat`, `İptal`, `Kaydet`, `Kopyala`, `Klasörde Göster` ve 5 görünüm sekmesi.
- **Orta tuval:** önizleme; bölünmüş görünümde perdeyi sürükleyin, 1:1 modunda fare tekerleğiyle zoom yapın.
- **Alt çubuk:** durum mesajları, süre/hız bilgisi ve canlı histogram.

> Not: Arayüz dili Türkçe'dir; kod içi yorumlar da Türkçe tutulmuştur.

---

## Algoritmalar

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

```
Kaynak görsel
  └─ (opsiyonel) 3×3 medyan → bilateral denoise → CA düzeltme
      └─ Kademeli 2x resize (seçilen çekirdek)
          └─ Ara adım CAS
              └─ Son CAS → Unsharp Mask → Kontrast / Vibrance / Grain
                  └─ PNG / JPEG / BMP / TGA / TIFF
```

Ayrıntılı teknik notlar için [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) dosyasına bakın.

---

## Hızlı Başlangıç

### Hazır `.exe`

1. [Releases](https://github.com/yagzstudio/HyperUpscale/releases) sayfasından `HyperUpscaler.exe` dosyasını indirin.
2. Çalıştırın — kurulum gerekmez.

> Salt Windows 10/11 x64 hedeflenir.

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

- `-march=native` yalnızca kendi makineniz için derler. Dağıtılabilir bir çıktı için kaldırın.
- Tek dosya, statik çalıştırılabilir isteniyorsa:

```bat
g++ -std=c++17 -O2 main.cpp -o HyperUpscaler.exe ^
    -mwindows -lcomdlg32 -lgdi32 -lshell32 ^
    -static -static-libgcc -static-libstdc++
```

Windows'ta hazır script: [`build.bat`](build.bat)

### CMake ile

```bat
cmake -B build -G "MinGW Makefiles"
cmake --build build --config Release
```

CMake yapılandırması [`CMakeLists.txt`](CMakeLists.txt) içinde; MSVC ile de denenebilir ancak resmî olarak MinGW-w64 test edilmiştir.

---

## Kullanım

### Tek görsel

1. **Görsel Seç**, panodan yapıştır veya pencereye sürükle-bırak.
2. Çarpan (2x–16x) veya özel piksel boyutu seçin.
3. Bir hazır profil uygulayın ya da algoritma/filtreleri elle ayarlayın.
4. **Upscale Başlat** (`Space`).
5. Sonucu kaydedin (`Ctrl+S`) veya panoya kopyalayın (`Ctrl+C`).

### Toplu işleme

- **Toplu İşlem** ile birden fazla dosya seçin veya birden çok dosyayı pencereye bırakın.
- Sonuçlar, kaynak dosyanın yanına `ad_up_WxH.<uzantı>` olarak kaydedilir.
- İşlem sırasında `Esc` ile iptal edilebilir.

### Hazır profiller

| Profil | Ne yapar |
|---|---|
| **Fotoğraf** | Catmull-Rom + linear-light + kademeli büyütme + CAS |
| **Ultra Detay** | Lanczos 4 lob + USM + güçlü CAS |
| **Anime** | Spline36 + güçlü anti-ringing + denoise |
| **Pixel Art** | Nearest, renk işlemesi kapalı |
| **Hız Canavarı** | Bilinear + hafif CAS |

Hazır örnek profiller: [`profiles/`](profiles/)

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

---

## Proje Yapısı

```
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

---

## Performans Notları

- Hedef bellek ihtiyacı yaklaşık: `genişlik × yükseklik × 4 bayt × 2.3` (ara tamponlar dahil).
- Arayüzde hedef boyut ve **tahmini RAM** canlı olarak gösterilir.
- Büyük çıktılarda (ör. 8K+) 32 GB RAM önerilir; `Abartı Kilidi` kapalıyken üst sınır 16384 px'dir.
- Kademeli büyütmeyi kapatmak hız kazandırır ancak çok büyük çarpanlarda kaliteyi düşürür.
- `0` thread değeri tüm mantıksal çekirdekleri kullanır.

## Bilinen Sınırlamalar

- Yalnızca Windows (Win32 API).
- EXIF yön bilgisi okunmaz; döndürülmüş telefon fotoğrafları yanlış gelebilir.
- 16-bit / HDR görseller 8-bit RGBA'ya indirgenir.
- Önizleme GDI ile çizilir; çok büyük görsellerde tuval 1400 px'lik önizleme üzerinden gösterilir.

---

## Katkı

Katkılar memnuniyetle karşılanır. Lütfen [`CONTRIBUTING.md`](CONTRIBUTING.md) dosyasını okuyun ve değişikliklerinizi bir PR ile gönderin.

## Lisans

Bu proje [MIT Lisansı](LICENSE) ile lisanslanmıştır.

## Teşekkürler

- [stb](https://github.com/nothings/stb) — görsel okuma/yazma.
- AMD FidelityFX **CAS** algoritmasından esinlenen kontrast-adaptif keskinleştirme uygulaması.
- Win32 topluluğu ve tüm katkıda bulunanlar.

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
