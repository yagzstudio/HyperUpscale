# Değişiklik Günlüğü

Tüm önemli değişiklikler bu dosyada tutulur. Biçim: [Keep a Changelog](https://keepachangelog.com/tr/1.1.0/), sürümleme: [SemVer](https://semver.org/lang/tr/).

## [1.0.0] - 2026-12-10

### Eklenen
- 9 yeniden örnekleme çekirdeği: Lanczos, Catmull-Rom, Mitchell-Netravali, Hermite, Bilinear, Nearest, Blackman-Sinc, Spline36, Box.
- Linear-light işleme, premultiplied alpha ve anti-ringing clamp.
- Kademeli 2x büyütme ve ara adım CAS.
- Ön işleme: 3×3 medyan, bilateral denoise, kromatik aberasyon düzeltme.
- Son işleme: AMD FidelityFX CAS, unsharp mask, kontrast, vibrance, film grain.
- 5 önizleme modu: Orijinal, Upscaled, Önce/Sonra, 1:1 Detay, Fark Haritası.
- Toplu işleme, pano desteği ve sürükle-bırak.
- `.ini` profil kaydetme/yükleme.
- Canlı RGB + luma histogramı.
- PNG, JPEG, BMP, TGA ve RGBA TIFF çıktısı.
- 16x çarpan (abartı kilidi ile 32x), 16384 px hedef sınırı.
