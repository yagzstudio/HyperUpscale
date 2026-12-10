# Mimari ve Teknik Notlar

## Dosyalar

| Dosya | Sorumluluk |
|---|---|
| `main.cpp` | Win32 penceresi, özel flat kontroller, asenkron işçi, pano, önizleme, batch akışı, INI arayüzü |
| `engine.hpp` | Görsel tipi, çekirdekler, filtreler, upscale boru hattı, dosya I/O, INI okuma/yazma |
| `stb_image.h` / `stb_image_write.h` | Tek header'lık görsel codec bileşenleri |

Proje tek bir translation unit olarak derlenir; `engine.hpp` içinde `STB_IMAGE_IMPLEMENTATION` tanımlanır.

## Veri modeli

```cpp
struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> data; // RGBA, satır bazlı, alpha en sonda
};
```

Tüm ara işlemler RGBA8 üzerinden yürür. Linear-light modunda 8-bit sRGB değerleri LUT ile lineer uzaya çevrilir, filtreleme lineer uzayda yapılır ve sonuç tekrar sRGB'ye haritalanır.

## Upscale boru hattı (`engine::run_upscale`)

1. **Ön işleme** (opsiyonel, sırayla)
   - `apply_median_3x3` — hot pixel / tuz-biber gürültüsü
   - `apply_bilateral_denoise` — kenar korumalı 3×3 bilateral
   - `apply_ca_correction` — kırmızı/mavi kanalların merkeze göre radyal kaydırılması
2. **Yeniden örnekleme**
   - `build_contribs` her çıktı pikseli için kaynak indeksleri ve normalize ağırlıkları üretir.
   - `resize_single_pass` ayrılabilir iki geçiş (yatay + dikey) uygular.
   - Nearest için özel hızlı yol vardır.
   - `iterative_passes` açıksa hedefe 2x'lik adımlarla yaklaşılır.
3. **Ara adım keskinleştirme**
   - Her 2x adımından sonra `apply_cas` (inter-pass CAS).
4. **Son işleme**
   - `apply_cas` — AMD FidelityFX CAS uyarlaması; 1.0 üzeri değerler overdrive.
   - `apply_unsharp_mask` — ayrılabilir Gaussian tabanlı USM.
   - `apply_tone_and_grain` — kontrast, vibrance, midtone ağırlıklı film grain.

İşlem iptali `std::atomic<bool> cancel` ile her aşamada kontrol edilir; ilerleme `std::atomic<int>` (0–1000) üzerinden arayüze taşınır.

## İş parçacığı modeli

- `parallel_for`, `std::thread::hardware_concurrency()` kadar işçi üretir ve atomik sayaçla iş dağıtır.
- `UpscaleConfig::threads` ile sınırlandırılabilir (`0` = tümü).
- Arayüz iş parçacığı hiçbir zaman upscale yapmaz; işçi thread sonucu `PostMessage` ile bildirir (`WM_APP_DONE`, `WM_APP_BATCH_UPD`).

## Bellek

Yaklaşık tepe bellek:

```
hedef_w × hedef_h × 4 bayt   (çıktı)
+ ara tamponlar               (~1.3×)
≈ hedef_w × hedef_h × 4 × 2.3
```

Kaynak görsel, önizleme küçültmesi (1400 px) ve fark haritası ek olarak tutulur. Arayüz `update_ram_info()` ile bu tahmini canlı gösterir.

## Çıktı formatları

- **PNG / JPEG / BMP / TGA:** `stb_image_write` üzerinden, bellek içi callback ile Unicode dosya yoluna yazılır.
- **TIFF:** `write_uncompressed_tiff` ile sıfırdan yazılan, sıkıştırmasız, RGBA (ExtraSamples = unassociated alpha) TIFF.

## Önizleme

- Tüm görünümler GDI ile çizilir; tuval çift tamponludur (`CreateCompatibleBitmap`).
- `make_preview_thumb` büyük çıktıları 1400 px'e indirir.
- Split modunda iki görsel `CreateRectRgn` ile kırpılıp üst üste çizilir.
- 1:1 modunda `crop_1to1` ile hedef bölge alınır; zoom 1/2/4 seviyelerinde nearest-neighbor ile büyütülür.
- Fark haritası, küçültülmüş orijinal ile çıktı arasındaki farkın 5× güçlendirilmiş hâlidir.

## Genişletme fikirleri

- EXIF yön okuma ve otomatik döndürme
- 16-bit / float boru hattı
- GPU (D3D11 compute) yolu
- ICC renk profili desteği
- CLI toplu işleme modu
