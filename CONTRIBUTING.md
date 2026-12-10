# Katkı Rehberi

HyperUpscaler'a ilgi gösterdiğiniz için teşekkürler! Bu proje küçük ve bağımlılıksız kalmayı hedefler; katkılarda bu ilkeyi korumaya özen gösterin.

## Geliştirme ortamı

- Windows 10/11
- MinGW-w64 veya TDM-GCC (`g++` 10+)
- İsteğe bağlı: CMake 3.16+

Derleme:

```bat
g++ -std=c++17 -O2 main.cpp -o HyperUpscaler.exe -mwindows -lcomdlg32 -lgdi32 -lshell32
```

## Kod stili

- C++17, Win32 API; harici çalışma zamanı kütüphanesi eklemeyin.
- Mevcut isimlendirme ve dosya düzenini koruyun (`snake_case` fonksiyonlar, `PascalCase` tipler).
- Arayüz metinleri ve kod yorumları Türkçe tutulur.
- Yeni görsel işleme adımları `engine.hpp` içinde saf fonksiyonlar olarak eklenmeli; arayüz tarafı `main.cpp` içinde kalmalı.
- Büyük görsellerde bellek tüketimini göz önünde bulundurun; gereksiz tam kopya üretmeyin.

## Pull request

1. Depoyu fork'layın ve bir dal oluşturun: `git checkout -b ozellik/kisa-aciklama`
2. Değişikliği küçük ve odaklı tutun.
3. Derlemenin hatasız geçtiğini doğrulayın.
4. PR açıklamasında neyi neden değiştirdiğinizi ve nasıl test ettiğinizi belirtin.

## Hata bildirimi

Lütfen şunları ekleyin:

- Windows sürümü ve CPU
- Kaynak görselin boyutu / formatı (mümkünse örnek)
- Kullanılan algoritma, çarpan ve filtre ayarları
- Beklenen ve gerçekleşen davranış
- Varsa ekran görüntüsü

## Lisans

Katkı göndererek değişikliklerinizi projenin [MIT Lisansı](LICENSE) altında yayınlamayı kabul etmiş olursunuz.
