#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <thread>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace engine {

constexpr float PI_F = 3.14159265358979323846f;

enum class Algorithm : int {
    Lanczos = 0,
    CatmullRom,
    MitchellNetravali,
    Hermite,
    Bilinear,
    Nearest,
    BlackmanSinc,
    Spline36,
    Box
};

inline int& active_thread_count() {
    static int n = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
    return n;
}

template <typename Fn>
inline void parallel_for(int start, int end, Fn&& fn) {
    int total = end - start;
    if (total <= 0) return;
    int num_threads = std::min(active_thread_count(), total);
    if (num_threads <= 1) {
        for (int i = start; i < end; ++i) fn(i);
        return;
    }

    std::atomic<int> next_idx{ start };
    std::vector<std::thread> workers;
    workers.reserve(num_threads - 1);

    for (int t = 0; t < num_threads - 1; ++t) {
        workers.emplace_back([&]() {
            while (true) {
                int i = next_idx.fetch_add(1, std::memory_order_relaxed);
                if (i >= end) break;
                fn(i);
            }
        });
    }

    while (true) {
        int i = next_idx.fetch_add(1, std::memory_order_relaxed);
        if (i >= end) break;
        fn(i);
    }

    for (auto& w : workers) w.join();
}

constexpr int ALGORITHM_COUNT = 9;

inline const wchar_t* algorithm_name(Algorithm a) {
    switch (a) {
        case Algorithm::Lanczos:           return L"Lanczos (Ultra Keskin)";
        case Algorithm::CatmullRom:        return L"Catmull-Rom (Dengeli)";
        case Algorithm::MitchellNetravali: return L"Mitchell-Netravali (Ozel B/C)";
        case Algorithm::Hermite:           return L"Hermite (Sifir Ringing)";
        case Algorithm::Bilinear:          return L"Bilinear (Cok Hizli)";
        case Algorithm::Nearest:           return L"Nearest (Pixel Art)";
        case Algorithm::BlackmanSinc:      return L"Blackman-Sinc (Temiz Keskin)";
        case Algorithm::Spline36:          return L"Spline36 (Video / Anime)";
        case Algorithm::Box:               return L"Box (Ortalama / Downscale)";
    }
    return L"Catmull-Rom";
}

enum class OutputFormat : int {
    Png = 0,
    Jpeg = 1,
    Bmp = 2,
    Tga = 3,
    Tiff = 4
};

constexpr int FORMAT_COUNT = 5;

inline const wchar_t* format_label(OutputFormat f) {
    switch (f) {
        case OutputFormat::Png:  return L"PNG (Kayipsiz)";
        case OutputFormat::Jpeg: return L"JPEG (Ayarlanabilir)";
        case OutputFormat::Bmp:  return L"BMP (Ham)";
        case OutputFormat::Tga:  return L"TGA (Oyun / Texture)";
        case OutputFormat::Tiff: return L"TIFF (Baski / RGBA)";
    }
    return L"PNG";
}

inline const wchar_t* format_ext(OutputFormat f) {
    switch (f) {
        case OutputFormat::Png:  return L"png";
        case OutputFormat::Jpeg: return L"jpg";
        case OutputFormat::Bmp:  return L"bmp";
        case OutputFormat::Tga:  return L"tga";
        case OutputFormat::Tiff: return L"tiff";
    }
    return L"png";
}

struct UpscaleConfig {
    int target_w = 0;
    int target_h = 0;
    Algorithm algorithm = Algorithm::CatmullRom;
    int lanczos_lobes = 3;         // 2..6 (Lanczos & BlackmanSinc)
    float mitchell_b = 1.0f / 3.0f;
    float mitchell_c = 1.0f / 3.0f;
    float anti_ringing = 0.25f;    // 0.0..1.0
    bool linear_light = true;
    bool premultiply_alpha = true;
    bool iterative_passes = true;
    float inter_pass_cas = 0.25f;  // 0.0..1.0
    bool median_denoise = false;
    float pre_denoise = 0.0f;      // 0.0..1.0 (Bilateral)
    float ca_shift = 0.0f;         // -3.0..3.0 px
    bool cas_enabled = true;
    float cas_strength = 0.65f;    // 0.0..1.5 (Overdrive)
    bool usm_enabled = false;
    float usm_amount = 0.8f;       // 0.0..3.0
    int usm_radius = 2;            // 1..8
    int usm_threshold = 4;         // 0..50
    float contrast = 0.0f;         // -0.5..0.5
    float vibrance = 0.0f;         // -1.0..1.0
    float film_grain = 0.0f;       // 0.0..0.25
    int threads = 0;               // 0 = tum cekirdekler
};

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint8_t> data; // RGBA

    bool empty() const { return w <= 0 || h <= 0 || data.empty(); }
};

struct Histogram {
    uint32_t r[256] = {};
    uint32_t g[256] = {};
    uint32_t b[256] = {};
    uint32_t luma[256] = {};
    uint32_t max_val = 1;
};

struct LinearLut {
    float to_lin[256];
    uint8_t to_srgb[4096];

    LinearLut() {
        for (int i = 0; i < 256; ++i) {
            float c = i / 255.0f;
            to_lin[i] = (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
        }
        for (int i = 0; i < 4096; ++i) {
            float c = i / 4095.0f;
            float s = (c <= 0.0031308f) ? (c * 12.92f) : (1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
            to_srgb[i] = static_cast<uint8_t>(std::clamp(s, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    }

    inline uint8_t lin_to_u8(float v) const {
        int idx = static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 4095.0f + 0.5f);
        return to_srgb[idx];
    }
};

// --- UNICODE I/O + YERLESIK TIFF YAZICI ---
inline bool load_image_unicode(const std::wstring& path, Image& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    int w = 0, h = 0, ch = 0;
    uint8_t* raw = stbi_load_from_file(f, &w, &h, &ch, 4);
    fclose(f);
    if (!raw || w <= 0 || h <= 0) {
        if (raw) stbi_image_free(raw);
        return false;
    }
    out.w = w;
    out.h = h;
    out.data.assign(raw, raw + static_cast<size_t>(w) * h * 4);
    stbi_image_free(raw);
    return true;
}

inline void stb_file_write_cb(void* ctx, void* data, int size) {
    fwrite(data, 1, static_cast<size_t>(size), static_cast<FILE*>(ctx));
}

inline bool write_uncompressed_tiff(FILE* f, const Image& img) {
    auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto entry = [&](uint16_t tag, uint16_t type, uint32_t count, uint32_t val) {
        w16(tag); w16(type); w32(count); w32(val);
    };

    const uint32_t pixel_bytes = static_cast<uint32_t>(static_cast<size_t>(img.w) * img.h * 4);
    const uint32_t bps_offset = 146;
    const uint32_t data_offset = 154;

    // Header (8 bytes)
    fwrite("II", 1, 2, f);
    w16(42);
    w32(8);

    // IFD: 11 entries (2 + 132 + 4 = 138 bytes -> ends at 146)
    w16(11);
    entry(256, 4, 1, static_cast<uint32_t>(img.w)); // ImageWidth
    entry(257, 4, 1, static_cast<uint32_t>(img.h)); // ImageLength
    entry(258, 3, 4, bps_offset);                   // BitsPerSample (4x SHORT)
    entry(259, 3, 1, 1);                            // Compression = None
    entry(262, 3, 1, 2);                            // Photometric = RGB
    entry(273, 4, 1, data_offset);                  // StripOffsets
    entry(277, 3, 1, 4);                            // SamplesPerPixel = 4
    entry(278, 4, 1, static_cast<uint32_t>(img.h)); // RowsPerStrip
    entry(279, 4, 1, pixel_bytes);                  // StripByteCounts
    entry(284, 3, 1, 1);                            // PlanarConfiguration = Chunky
    entry(338, 3, 1, 2);                            // ExtraSamples = Unassociated Alpha
    w32(0);                                         // Next IFD = 0

    // BitsPerSample values (8 bytes)
    w16(8); w16(8); w16(8); w16(8);

    // Pixel data
    return fwrite(img.data.data(), 1, img.data.size(), f) == img.data.size();
}

inline bool save_image_unicode(const std::wstring& path, const Image& img, OutputFormat fmt, int jpeg_quality, int png_comp) {
    if (img.empty()) return false;
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;

    bool ok = false;
    switch (fmt) {
        case OutputFormat::Png:
            stbi_write_png_compression_level = std::clamp(png_comp, 0, 10);
            ok = stbi_write_png_to_func(stb_file_write_cb, f, img.w, img.h, 4, img.data.data(), img.w * 4) != 0;
            break;
        case OutputFormat::Jpeg: {
            std::vector<uint8_t> rgb(static_cast<size_t>(img.w) * img.h * 3);
            const size_t n = static_cast<size_t>(img.w) * img.h;
            for (size_t i = 0; i < n; ++i) {
                rgb[i * 3]     = img.data[i * 4];
                rgb[i * 3 + 1] = img.data[i * 4 + 1];
                rgb[i * 3 + 2] = img.data[i * 4 + 2];
            }
            ok = stbi_write_jpg_to_func(stb_file_write_cb, f, img.w, img.h, 3, rgb.data(), std::clamp(jpeg_quality, 50, 100)) != 0;
            break;
        }
        case OutputFormat::Bmp:
            ok = stbi_write_bmp_to_func(stb_file_write_cb, f, img.w, img.h, 4, img.data.data()) != 0;
            break;
        case OutputFormat::Tga:
            ok = stbi_write_tga_to_func(stb_file_write_cb, f, img.w, img.h, 4, img.data.data()) != 0;
            break;
        case OutputFormat::Tiff:
            ok = write_uncompressed_tiff(f, img);
            break;
    }
    fclose(f);
    return ok;
}

// --- GEOMETRI ARACLARI (DONDUR / AYNALA) ---
inline Image rotate_90_cw(const Image& src) {
    Image dst{ src.h, src.w, std::vector<uint8_t>(src.data.size()) };
    parallel_for(0, src.h, [&](int y) {
        for (int x = 0; x < src.w; ++x) {
            int nx = src.h - 1 - y;
            int ny = x;
            size_t si = (static_cast<size_t>(y) * src.w + x) * 4;
            size_t di = (static_cast<size_t>(ny) * dst.w + nx) * 4;
            std::memcpy(&dst.data[di], &src.data[si], 4);
        }
    });
    return dst;
}

inline Image flip_horizontal(const Image& src) {
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    parallel_for(0, src.h, [&](int y) {
        for (int x = 0; x < src.w; ++x) {
            size_t si = (static_cast<size_t>(y) * src.w + x) * 4;
            size_t di = (static_cast<size_t>(y) * src.w + (src.w - 1 - x)) * 4;
            std::memcpy(&dst.data[di], &src.data[si], 4);
        }
    });
    return dst;
}

inline Image flip_vertical(const Image& src) {
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    const size_t row_bytes = static_cast<size_t>(src.w) * 4;
    parallel_for(0, src.h, [&](int y) {
        std::memcpy(&dst.data[static_cast<size_t>(src.h - 1 - y) * row_bytes],
                    &src.data[static_cast<size_t>(y) * row_bytes], row_bytes);
    });
    return dst;
}

// --- CEKIRDEK FILTRELER ---
inline float sinc(float x) {
    if (std::fabs(x) < 1e-6f) return 1.0f;
    float px = PI_F * x;
    return std::sin(px) / px;
}

inline float mitchell(float x, float b, float c) {
    x = std::fabs(x);
    if (x < 1.0f)
        return ((12.0f - 9.0f * b - 6.0f * c) * x * x * x +
                (-18.0f + 12.0f * b + 6.0f * c) * x * x + (6.0f - 2.0f * b)) / 6.0f;
    if (x < 2.0f)
        return ((-b - 6.0f * c) * x * x * x + (6.0f * b + 30.0f * c) * x * x +
                (-12.0f * b - 48.0f * c) * x + (8.0f * b + 24.0f * c)) / 6.0f;
    return 0.0f;
}

inline float spline36(float x) {
    x = std::fabs(x);
    if (x < 1.0f) {
        return ((13.0f / 11.0f * x - 453.0f / 209.0f) * x - 3.0f / 209.0f) * x + 1.0f;
    } else if (x < 2.0f) {
        float t = x - 1.0f;
        return ((-6.0f / 11.0f * t + 270.0f / 209.0f) * t - 156.0f / 209.0f) * t;
    } else if (x < 3.0f) {
        float t = x - 2.0f;
        return ((1.0f / 11.0f * t - 45.0f / 209.0f) * t + 26.0f / 209.0f) * t;
    }
    return 0.0f;
}

inline float kernel_weight(float x, const UpscaleConfig& cfg) {
    float ax = std::fabs(x);
    switch (cfg.algorithm) {
        case Algorithm::Lanczos: {
            float a = static_cast<float>(std::clamp(cfg.lanczos_lobes, 2, 6));
            return (ax < a) ? (sinc(ax) * sinc(ax / a)) : 0.0f;
        }
        case Algorithm::BlackmanSinc: {
            float a = static_cast<float>(std::clamp(cfg.lanczos_lobes, 2, 6));
            if (ax >= a) return 0.0f;
            float w = 0.42f + 0.5f * std::cos(PI_F * ax / a) + 0.08f * std::cos(2.0f * PI_F * ax / a);
            return sinc(ax) * w;
        }
        case Algorithm::Spline36:          return spline36(ax);
        case Algorithm::CatmullRom:        return mitchell(ax, 0.0f, 0.5f);
        case Algorithm::MitchellNetravali: return mitchell(ax, cfg.mitchell_b, cfg.mitchell_c);
        case Algorithm::Hermite:           return (ax < 1.0f) ? ((2.0f * ax - 3.0f) * ax * ax + 1.0f) : 0.0f;
        case Algorithm::Bilinear:          return std::max(0.0f, 1.0f - ax);
        case Algorithm::Box:               return (ax <= 0.5f) ? 1.0f : 0.0f;
        case Algorithm::Nearest:           return (ax < 0.5f) ? 1.0f : 0.0f;
    }
    return 0.0f;
}

inline float kernel_radius(const UpscaleConfig& cfg) {
    switch (cfg.algorithm) {
        case Algorithm::Lanczos:
        case Algorithm::BlackmanSinc:      return static_cast<float>(std::clamp(cfg.lanczos_lobes, 2, 6));
        case Algorithm::Spline36:          return 3.0f;
        case Algorithm::CatmullRom:
        case Algorithm::MitchellNetravali: return 2.0f;
        case Algorithm::Hermite:
        case Algorithm::Bilinear:          return 1.0f;
        case Algorithm::Box:
        case Algorithm::Nearest:           return 0.5f;
    }
    return 1.0f;
}

struct Contrib {
    std::vector<int> indices;
    std::vector<float> weights;
};

inline std::vector<Contrib> build_contribs(int src_len, int dst_len, const UpscaleConfig& cfg) {
    float ratio = static_cast<float>(src_len) / static_cast<float>(dst_len);
    float scale = std::max(ratio, 1.0f);
    float support = kernel_radius(cfg) * scale;
    std::vector<Contrib> out(dst_len);

    parallel_for(0, dst_len, [&](int d) {
        float center = (d + 0.5f) * ratio - 0.5f;
        int left = static_cast<int>(std::floor(center - support));
        int right = static_cast<int>(std::ceil(center + support));
        float sum = 0.0f;

        for (int i = left; i <= right; ++i) {
            float w = kernel_weight((i - center) / scale, cfg);
            if (std::fabs(w) > 1e-6f) {
                out[d].indices.push_back(std::clamp(i, 0, src_len - 1));
                out[d].weights.push_back(w);
                sum += w;
            }
        }
        if (std::fabs(sum) > 1e-6f) {
            float inv = 1.0f / sum;
            for (float& w : out[d].weights) w *= inv;
        } else {
            out[d].indices = { std::clamp(static_cast<int>(std::round(center)), 0, src_len - 1) };
            out[d].weights = { 1.0f };
        }
    });
    return out;
}

// --- AYRILABILIR 2-PASS RESIZE (LINEAR-LIGHT + PREMULTIPLIED ALPHA + ANTI-RINGING) ---
inline Image resize_single_pass(
    const Image& src, int dw, int dh, const UpscaleConfig& cfg,
    const LinearLut& lut, std::atomic<int>& progress, int p_start, int p_end,
    const std::atomic<bool>& cancel
) {
    Image dst{ dw, dh, std::vector<uint8_t>(static_cast<size_t>(dw) * dh * 4) };

    if (cfg.algorithm == Algorithm::Nearest) {
        std::vector<int> xmap(dw);
        for (int x = 0; x < dw; ++x)
            xmap[x] = std::min(src.w - 1, static_cast<int>((x + 0.5) * src.w / dw));

        parallel_for(0, dh, [&](int y) {
            if (cancel.load(std::memory_order_relaxed)) return;
            int sy = std::min(src.h - 1, static_cast<int>((y + 0.5) * src.h / dh));
            const uint8_t* srow = &src.data[static_cast<size_t>(sy) * src.w * 4];
            uint8_t* drow = &dst.data[static_cast<size_t>(y) * dw * 4];
            for (int x = 0; x < dw; ++x) {
                std::memcpy(&drow[x * 4], &srow[xmap[x] * 4], 4);
            }
        });
        progress.store(p_end, std::memory_order_relaxed);
        return dst;
    }

    auto hc = build_contribs(src.w, dw, cfg);
    auto vc = build_contribs(src.h, dh, cfg);
    std::vector<float> temp(static_cast<size_t>(dw) * src.h * 4);
    const int p_mid = p_start + (p_end - p_start) / 2;
    const bool use_lin = cfg.linear_light;
    const bool use_pm = cfg.premultiply_alpha;
    const float ar = std::clamp(cfg.anti_ringing, 0.0f, 1.0f);

    // 1. Yatay Gecis
    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        const uint8_t* srow = &src.data[static_cast<size_t>(y) * src.w * 4];
        float* trow = &temp[static_cast<size_t>(y) * dw * 4];

        for (int x = 0; x < dw; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            float min_r = 1e9f, min_g = 1e9f, min_b = 1e9f;
            float max_r = -1e9f, max_g = -1e9f, max_b = -1e9f;
            const auto& c = hc[x];
            for (size_t k = 0; k < c.indices.size(); ++k) {
                int i = c.indices[k] * 4;
                float w = c.weights[k];
                float af = srow[i + 3] / 255.0f;
                float sr = use_lin ? lut.to_lin[srow[i]] : static_cast<float>(srow[i]);
                float sg = use_lin ? lut.to_lin[srow[i + 1]] : static_cast<float>(srow[i + 1]);
                float sb = use_lin ? lut.to_lin[srow[i + 2]] : static_cast<float>(srow[i + 2]);
                if (use_pm) { sr *= af; sg *= af; sb *= af; }

                if (ar > 0.001f) {
                    min_r = std::min(min_r, sr); max_r = std::max(max_r, sr);
                    min_g = std::min(min_g, sg); max_g = std::max(max_g, sg);
                    min_b = std::min(min_b, sb); max_b = std::max(max_b, sb);
                }
                r += sr * w; g += sg * w; b += sb * w; a += srow[i + 3] * w;
            }
            if (ar > 0.001f) {
                r += (std::clamp(r, min_r, max_r) - r) * ar;
                g += (std::clamp(g, min_g, max_g) - g) * ar;
                b += (std::clamp(b, min_b, max_b) - b) * ar;
            }
            int o = x * 4;
            trow[o] = r; trow[o + 1] = g; trow[o + 2] = b; trow[o + 3] = a;
        }
    });

    if (cancel.load(std::memory_order_relaxed)) return dst;
    progress.store(p_mid, std::memory_order_relaxed);

    // 2. Dikey Gecis
    std::atomic<int> rows_done{ 0 };
    const int step_span = std::max(1, p_end - p_mid);

    parallel_for(0, dh, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        uint8_t* drow = &dst.data[static_cast<size_t>(y) * dw * 4];
        const auto& c = vc[y];

        for (int x = 0; x < dw; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            float min_r = 1e9f, min_g = 1e9f, min_b = 1e9f;
            float max_r = -1e9f, max_g = -1e9f, max_b = -1e9f;
            int x4 = x * 4;
            for (size_t k = 0; k < c.indices.size(); ++k) {
                size_t i = static_cast<size_t>(c.indices[k]) * dw * 4 + x4;
                float w = c.weights[k];
                float tr = temp[i], tg = temp[i + 1], tb = temp[i + 2];
                if (ar > 0.001f) {
                    min_r = std::min(min_r, tr); max_r = std::max(max_r, tr);
                    min_g = std::min(min_g, tg); max_g = std::max(max_g, tg);
                    min_b = std::min(min_b, tb); max_b = std::max(max_b, tb);
                }
                r += tr * w; g += tg * w; b += tb * w; a += temp[i + 3] * w;
            }
            if (ar > 0.001f) {
                r += (std::clamp(r, min_r, max_r) - r) * ar;
                g += (std::clamp(g, min_g, max_g) - g) * ar;
                b += (std::clamp(b, min_b, max_b) - b) * ar;
            }
            float a_clamped = std::clamp(a, 0.0f, 255.0f);
            if (use_pm) {
                float af = a_clamped / 255.0f;
                if (af > 1e-4f) {
                    float inv_a = 1.0f / af;
                    r *= inv_a; g *= inv_a; b *= inv_a;
                } else {
                    r = g = b = 0.0f;
                }
            }
            if (use_lin) {
                drow[x4]     = lut.lin_to_u8(r);
                drow[x4 + 1] = lut.lin_to_u8(g);
                drow[x4 + 2] = lut.lin_to_u8(b);
            } else {
                drow[x4]     = static_cast<uint8_t>(std::clamp(r, 0.0f, 255.0f) + 0.5f);
                drow[x4 + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 255.0f) + 0.5f);
                drow[x4 + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 255.0f) + 0.5f);
            }
            drow[x4 + 3] = static_cast<uint8_t>(a_clamped + 0.5f);
        }

        int done = rows_done.fetch_add(1, std::memory_order_relaxed) + 1;
        if ((done & 63) == 0) {
            int p = p_mid + (done * step_span) / std::max(1, dh);
            progress.store(std::min(p, p_end), std::memory_order_relaxed);
        }
    });

    progress.store(p_end, std::memory_order_relaxed);
    return dst;
}

// --- 3x3 MEDYAN PARAZIT TEMIZLEME ---
inline Image apply_median_3x3(const Image& src, const std::atomic<bool>& cancel) {
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        for (int x = 0; x < src.w; ++x) {
            uint8_t wr[9], wg[9], wb[9];
            int idx = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                int ny = std::clamp(y + dy, 0, src.h - 1);
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = std::clamp(x + dx, 0, src.w - 1);
                    size_t ni = (static_cast<size_t>(ny) * src.w + nx) * 4;
                    wr[idx] = src.data[ni];
                    wg[idx] = src.data[ni + 1];
                    wb[idx] = src.data[ni + 2];
                    ++idx;
                }
            }
            std::nth_element(wr, wr + 4, wr + 9);
            std::nth_element(wg, wg + 4, wg + 9);
            std::nth_element(wb, wb + 4, wb + 9);
            size_t oi = (static_cast<size_t>(y) * src.w + x) * 4;
            dst.data[oi]     = wr[4];
            dst.data[oi + 1] = wg[4];
            dst.data[oi + 2] = wb[4];
            dst.data[oi + 3] = src.data[oi + 3];
        }
    });
    return dst;
}

// --- 3x3 BILATERAL GURULTU TEMIZLEME ---
inline Image apply_bilateral_denoise(const Image& src, float strength, const std::atomic<bool>& cancel) {
    if (strength <= 0.001f) return src;
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    float sigma_color = std::max(5.0f, strength * 45.0f);
    float inv_2sigma2 = -0.5f / (sigma_color * sigma_color);

    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        for (int x = 0; x < src.w; ++x) {
            size_t ci = (static_cast<size_t>(y) * src.w + x) * 4;
            float cr = src.data[ci], cg = src.data[ci + 1], cb = src.data[ci + 2];
            float sr = 0, sg = 0, sb = 0, wsum = 0;

            for (int dy = -1; dy <= 1; ++dy) {
                int ny = std::clamp(y + dy, 0, src.h - 1);
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = std::clamp(x + dx, 0, src.w - 1);
                    size_t ni = (static_cast<size_t>(ny) * src.w + nx) * 4;
                    float nr = src.data[ni], ng = src.data[ni + 1], nb = src.data[ni + 2];
                    float dr = nr - cr, dg = ng - cg, db = nb - cb;
                    float d2 = dr * dr + dg * dg + db * db;
                    float sp = (dx == 0 && dy == 0) ? 1.0f : ((dx == 0 || dy == 0) ? 0.75f : 0.5f);
                    float w = sp * std::exp(d2 * inv_2sigma2);
                    sr += nr * w; sg += ng * w; sb += nb * w; wsum += w;
                }
            }
            float inv = 1.0f / std::max(wsum, 1e-6f);
            dst.data[ci]     = static_cast<uint8_t>(std::clamp(sr * inv, 0.0f, 255.0f));
            dst.data[ci + 1] = static_cast<uint8_t>(std::clamp(sg * inv, 0.0f, 255.0f));
            dst.data[ci + 2] = static_cast<uint8_t>(std::clamp(sb * inv, 0.0f, 255.0f));
            dst.data[ci + 3] = src.data[ci + 3];
        }
    });
    return dst;
}

// --- KROMATIK ABERASYON (CA) DUZELTME ---
inline Image apply_ca_correction(const Image& src, float shift, const std::atomic<bool>& cancel) {
    if (std::fabs(shift) < 0.01f) return src;
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    const float cx = src.w * 0.5f;
    const float cy = src.h * 0.5f;

    auto sample_ch = [&](float fx, float fy, int ch) -> uint8_t {
        fx = std::clamp(fx, 0.0f, static_cast<float>(src.w - 1));
        fy = std::clamp(fy, 0.0f, static_cast<float>(src.h - 1));
        int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        int x1 = std::min(src.w - 1, x0 + 1), y1 = std::min(src.h - 1, y0 + 1);
        float tx = fx - x0, ty = fy - y0;
        float c00 = src.data[(static_cast<size_t>(y0) * src.w + x0) * 4 + ch];
        float c10 = src.data[(static_cast<size_t>(y0) * src.w + x1) * 4 + ch];
        float c01 = src.data[(static_cast<size_t>(y1) * src.w + x0) * 4 + ch];
        float c11 = src.data[(static_cast<size_t>(y1) * src.w + x1) * 4 + ch];
        float v = (c00 * (1 - tx) + c10 * tx) * (1 - ty) + (c01 * (1 - tx) + c11 * tx) * ty;
        return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f);
    };

    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        float ny = (y - cy) / std::max(1.0f, cy);
        for (int x = 0; x < src.w; ++x) {
            float nx = (x - cx) / std::max(1.0f, cx);
            size_t oi = (static_cast<size_t>(y) * src.w + x) * 4;
            dst.data[oi]     = sample_ch(x + nx * shift, y + ny * shift, 0);
            dst.data[oi + 1] = src.data[oi + 1];
            dst.data[oi + 2] = sample_ch(x - nx * shift, y - ny * shift, 2);
            dst.data[oi + 3] = src.data[oi + 3];
        }
    });
    return dst;
}

// --- AMD FIDELITYFX CAS ---
inline Image apply_cas(const Image& src, float strength, const std::atomic<bool>& cancel) {
    if (strength <= 0.001f || src.w < 3 || src.h < 3) return src;
    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    float peak = (strength <= 1.0f) ? (-1.0f / (8.0f - 3.0f * strength))
                                    : std::max(-0.225f, -0.20f - (strength - 1.0f) * 0.05f);

    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        int ym1 = std::max(0, y - 1), yp1 = std::min(src.h - 1, y + 1);
        for (int x = 0; x < src.w; ++x) {
            int xm1 = std::max(0, x - 1), xp1 = std::min(src.w - 1, x + 1);
            size_t ie = (static_cast<size_t>(y) * src.w + x) * 4;
            size_t ib = (static_cast<size_t>(ym1) * src.w + x) * 4;
            size_t ih = (static_cast<size_t>(yp1) * src.w + x) * 4;
            size_t id = (static_cast<size_t>(y) * src.w + xm1) * 4;
            size_t if_ = (static_cast<size_t>(y) * src.w + xp1) * 4;

            for (int c = 0; c < 3; ++c) {
                float e = src.data[ie + c] / 255.0f;
                float b = src.data[ib + c] / 255.0f;
                float d = src.data[id + c] / 255.0f;
                float f = src.data[if_ + c] / 255.0f;
                float h = src.data[ih + c] / 255.0f;
                float mn = std::min({ e, b, d, f, h });
                float mx = std::max({ e, b, d, f, h });
                float amp = std::sqrt(std::clamp(std::min(mn, 1.0f - mx) / std::max(mx, 1e-5f), 0.0f, 1.0f));
                float w = amp * peak;
                float out = ((b + d + f + h) * w + e) / (1.0f + 4.0f * w);
                dst.data[ie + c] = static_cast<uint8_t>(std::clamp(out, 0.0f, 1.0f) * 255.0f + 0.5f);
            }
            dst.data[ie + 3] = src.data[ie + 3];
        }
    });
    return dst;
}

// --- AYRILABILIR GAUSSIAN UNSHARP MASK (USM) ---
inline Image apply_unsharp_mask(const Image& src, float amount, int radius, int threshold, const std::atomic<bool>& cancel) {
    if (amount <= 0.001f || radius <= 0) return src;
    int r = std::clamp(radius, 1, 8);
    float sigma = std::max(0.6f, r / 2.0f);
    std::vector<float> kernel(2 * r + 1);
    float ksum = 0.0f;
    for (int i = -r; i <= r; ++i) {
        float v = std::exp(-(i * i) / (2.0f * sigma * sigma));
        kernel[i + r] = v;
        ksum += v;
    }
    for (float& v : kernel) v /= ksum;

    std::vector<uint8_t> blur_h(src.data.size());
    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        const uint8_t* srow = &src.data[static_cast<size_t>(y) * src.w * 4];
        uint8_t* brow = &blur_h[static_cast<size_t>(y) * src.w * 4];
        for (int x = 0; x < src.w; ++x) {
            float cr = 0, cg = 0, cb = 0;
            for (int k = -r; k <= r; ++k) {
                int sx = std::clamp(x + k, 0, src.w - 1) * 4;
                float kw = kernel[k + r];
                cr += srow[sx] * kw; cg += srow[sx + 1] * kw; cb += srow[sx + 2] * kw;
            }
            int o = x * 4;
            brow[o] = static_cast<uint8_t>(cr);
            brow[o + 1] = static_cast<uint8_t>(cg);
            brow[o + 2] = static_cast<uint8_t>(cb);
            brow[o + 3] = srow[o + 3];
        }
    });

    Image dst{ src.w, src.h, std::vector<uint8_t>(src.data.size()) };
    float thresh = static_cast<float>(threshold);

    parallel_for(0, src.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        for (int x = 0; x < src.w; ++x) {
            float br = 0, bg = 0, bb = 0;
            int x4 = x * 4;
            for (int k = -r; k <= r; ++k) {
                int sy = std::clamp(y + k, 0, src.h - 1);
                size_t i = static_cast<size_t>(sy) * src.w * 4 + x4;
                float kw = kernel[k + r];
                br += blur_h[i] * kw; bg += blur_h[i + 1] * kw; bb += blur_h[i + 2] * kw;
            }
            size_t si = static_cast<size_t>(y) * src.w * 4 + x4;
            float orig[3] = { static_cast<float>(src.data[si]), static_cast<float>(src.data[si + 1]), static_cast<float>(src.data[si + 2]) };
            float blur[3] = { br, bg, bb };
            for (int c = 0; c < 3; ++c) {
                float diff = orig[c] - blur[c];
                float val = (std::fabs(diff) >= thresh) ? std::clamp(orig[c] + diff * amount, 0.0f, 255.0f) : orig[c];
                dst.data[si + c] = static_cast<uint8_t>(val + 0.5f);
            }
            dst.data[si + 3] = src.data[si + 3];
        }
    });
    return dst;
}

// --- KONTRAST, VIBRANCE & FILM GRAIN ---
inline void apply_tone_and_grain(Image& img, float contrast, float vibrance, float grain, const std::atomic<bool>& cancel) {
    bool do_c = std::fabs(contrast) > 0.005f;
    bool do_v = std::fabs(vibrance) > 0.005f;
    bool do_g = grain > 0.002f;
    if (!do_c && !do_v && !do_g) return;

    float c_fac = 1.0f + contrast;
    float g_amp = grain * 60.0f;

    parallel_for(0, img.h, [&](int y) {
        if (cancel.load(std::memory_order_relaxed)) return;
        uint32_t rng = static_cast<uint32_t>(y * 747796405u + 2891336453u);
        for (int x = 0; x < img.w; ++x) {
            size_t i = (static_cast<size_t>(y) * img.w + x) * 4;
            float r = img.data[i] / 255.0f;
            float g = img.data[i + 1] / 255.0f;
            float b = img.data[i + 2] / 255.0f;

            if (do_c) {
                r = (r - 0.5f) * c_fac + 0.5f;
                g = (g - 0.5f) * c_fac + 0.5f;
                b = (b - 0.5f) * c_fac + 0.5f;
            }
            if (do_v) {
                float mx = std::max({ r, g, b });
                float mn = std::min({ r, g, b });
                float sat = mx - mn;
                float avg = (r + g + b) * (1.0f / 3.0f);
                float amt = vibrance * (1.0f - sat);
                r += (r - avg) * amt;
                g += (g - avg) * amt;
                b += (b - avg) * amt;
            }
            if (do_g) {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                float n = (static_cast<float>(rng & 0xFFFF) / 32767.5f - 1.0f) * (g_amp / 255.0f);
                float lum = 0.299f * r + 0.587f * g + 0.114f * b;
                float w = 1.0f - std::fabs(lum - 0.5f) * 1.4f; // Midtone agirlikli dogal gren
                float gn = n * std::max(0.15f, w);
                r += gn; g += gn; b += gn;
            }

            img.data[i]     = static_cast<uint8_t>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
            img.data[i + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
            img.data[i + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
        }
    });
}

// --- ANA UPSCALE BORU HATTI ---
inline Image run_upscale(
    const Image& src, const UpscaleConfig& cfg,
    std::atomic<int>& progress, std::atomic<bool>& cancel,
    std::mutex& status_mtx, std::wstring& status_out
) {
    auto set_status = [&](const std::wstring& s) {
        std::lock_guard<std::mutex> lk(status_mtx);
        status_out = s;
    };

    active_thread_count() = (cfg.threads > 0)
        ? cfg.threads
        : std::max(1, static_cast<int>(std::thread::hardware_concurrency()));

    LinearLut lut;
    progress.store(20, std::memory_order_relaxed);
    Image cur = src;

    if (cfg.median_denoise && !cancel.load()) {
        set_status(L"3x3 Medyan parazit temizleme...");
        cur = apply_median_3x3(cur, cancel);
    }
    if (cfg.pre_denoise > 0.001f && !cancel.load()) {
        set_status(L"Bilateral on gurultu temizleme...");
        cur = apply_bilateral_denoise(cur, cfg.pre_denoise, cancel);
    }
    if (std::fabs(cfg.ca_shift) >= 0.01f && !cancel.load()) {
        set_status(L"Kromatik aberasyon duzeltiliyor...");
        cur = apply_ca_correction(cur, cfg.ca_shift, cancel);
    }
    if (cancel.load()) { set_status(L"Iptal edildi."); return {}; }
    progress.store(90, std::memory_order_relaxed);

    const int tw = std::max(1, cfg.target_w);
    const int th = std::max(1, cfg.target_h);

    std::vector<std::pair<int, int>> steps;
    if (cfg.iterative_passes && cfg.algorithm != Algorithm::Nearest && cfg.algorithm != Algorithm::Box) {
        int cw = cur.w, ch = cur.h;
        while (cw * 2 < tw || ch * 2 < th) {
            cw = std::min(cw * 2, tw);
            ch = std::min(ch * 2, th);
            steps.push_back({ cw, ch });
        }
    }
    steps.push_back({ tw, th });

    const int total_steps = static_cast<int>(steps.size());
    const int resize_span = 710; // 90 -> 800

    for (int idx = 0; idx < total_steps; ++idx) {
        if (cancel.load()) { set_status(L"Iptal edildi."); return {}; }
        int p0 = 90 + (idx * resize_span) / total_steps;
        int p1 = 90 + ((idx + 1) * resize_span) / total_steps;
        int sw = steps[idx].first, sh = steps[idx].second;

        set_status(L"Adim " + std::to_wstring(idx + 1) + L"/" + std::to_wstring(total_steps) +
                   L": " + std::to_wstring(sw) + L"x" + std::to_wstring(sh) + L" (" + algorithm_name(cfg.algorithm) + L")");

        cur = resize_single_pass(cur, sw, sh, cfg, lut, progress, p0, p1, cancel);

        if (idx + 1 < total_steps && cfg.inter_pass_cas > 0.001f && !cancel.load()) {
            set_status(L"Ara adim CAS keskinlestirme...");
            cur = apply_cas(cur, cfg.inter_pass_cas, cancel);
        }
    }

    if (cfg.cas_enabled && cfg.cas_strength > 0.001f && !cancel.load()) {
        set_status(L"AMD FidelityFX CAS uygulaniyor...");
        cur = apply_cas(cur, cfg.cas_strength, cancel);
    }
    progress.store(890, std::memory_order_relaxed);

    if (cfg.usm_enabled && cfg.usm_amount > 0.001f && !cancel.load()) {
        set_status(L"Unsharp Mask (USM) uygulaniyor...");
        cur = apply_unsharp_mask(cur, cfg.usm_amount, cfg.usm_radius, cfg.usm_threshold, cancel);
    }
    progress.store(950, std::memory_order_relaxed);

    if (!cancel.load()) {
        set_status(L"Tonlama ve mikro doku uygulaniyor...");
        apply_tone_and_grain(cur, cfg.contrast, cfg.vibrance, cfg.film_grain, cancel);
    }

    if (cancel.load()) { set_status(L"Iptal edildi."); return {}; }
    progress.store(1000, std::memory_order_relaxed);
    set_status(L"Tamamlandi.");
    return cur;
}

// --- YARDIMCI ARACLAR: THUMB, DIFF MAP, 1:1 CROP, HISTOGRAM, BGRA ---
inline Image make_preview_thumb(const Image& src, int max_edge) {
    if (src.empty()) return {};
    if (src.w <= max_edge && src.h <= max_edge) return src;
    float sc = std::min(static_cast<float>(max_edge) / src.w, static_cast<float>(max_edge) / src.h);
    int nw = std::max(1, static_cast<int>(std::round(src.w * sc)));
    int nh = std::max(1, static_cast<int>(std::round(src.h * sc)));
    UpscaleConfig fast;
    fast.algorithm = Algorithm::Bilinear;
    fast.linear_light = false;
    fast.premultiply_alpha = false;
    fast.anti_ringing = 0.0f;
    LinearLut lut;
    std::atomic<int> dummy_p{ 0 };
    std::atomic<bool> dummy_c{ false };
    return resize_single_pass(src, nw, nh, fast, lut, dummy_p, 0, 100, dummy_c);
}

inline Image make_diff_map(const Image& orig_thumb, const Image& out_thumb) {
    if (orig_thumb.empty() || out_thumb.empty()) return {};
    Image base = orig_thumb;
    if (base.w != out_thumb.w || base.h != out_thumb.h) {
        UpscaleConfig fast;
        fast.algorithm = Algorithm::Bilinear;
        fast.linear_light = false;
        fast.premultiply_alpha = false;
        fast.anti_ringing = 0.0f;
        LinearLut lut;
        std::atomic<int> dp{ 0 };
        std::atomic<bool> dc{ false };
        base = resize_single_pass(orig_thumb, out_thumb.w, out_thumb.h, fast, lut, dp, 0, 100, dc);
    }
    Image diff{ out_thumb.w, out_thumb.h, std::vector<uint8_t>(out_thumb.data.size()) };
    const size_t n = static_cast<size_t>(out_thumb.w) * out_thumb.h;
    for (size_t i = 0; i < n; ++i) {
        for (int c = 0; c < 3; ++c) {
            int d = std::abs(static_cast<int>(out_thumb.data[i * 4 + c]) - static_cast<int>(base.data[i * 4 + c]));
            diff.data[i * 4 + c] = static_cast<uint8_t>(std::min(255, d * 5)); // 5x guclendirilmis fark
        }
        diff.data[i * 4 + 3] = 255;
    }
    return diff;
}

inline Image crop_1to1(const Image& src, float norm_x, float norm_y, int cw, int ch) {
    if (src.empty()) return {};
    cw = std::clamp(cw, 1, src.w);
    ch = std::clamp(ch, 1, src.h);
    int max_x = std::max(0, src.w - cw);
    int max_y = std::max(0, src.h - ch);
    int sx = static_cast<int>(std::round(std::clamp(norm_x, 0.0f, 1.0f) * max_x));
    int sy = static_cast<int>(std::round(std::clamp(norm_y, 0.0f, 1.0f) * max_y));

    Image out{ cw, ch, std::vector<uint8_t>(static_cast<size_t>(cw) * ch * 4) };
    for (int y = 0; y < ch; ++y) {
        std::memcpy(&out.data[static_cast<size_t>(y) * cw * 4],
                    &src.data[(static_cast<size_t>(sy + y) * src.w + sx) * 4],
                    static_cast<size_t>(cw) * 4);
    }
    return out;
}

inline std::vector<uint8_t> to_bgra(const Image& img) {
    std::vector<uint8_t> bgra(img.data.size());
    const size_t n = static_cast<size_t>(img.w) * img.h;
    for (size_t i = 0; i < n; ++i) {
        bgra[i * 4]     = img.data[i * 4 + 2];
        bgra[i * 4 + 1] = img.data[i * 4 + 1];
        bgra[i * 4 + 2] = img.data[i * 4];
        bgra[i * 4 + 3] = img.data[i * 4 + 3];
    }
    return bgra;
}

inline Histogram compute_histogram(const Image& img) {
    Histogram h;
    if (img.empty()) return h;
    const size_t n = static_cast<size_t>(img.w) * img.h;
    const size_t step = std::max<size_t>(1, n / 150000); // Buyuk gorsellerde anlik ornekleme
    for (size_t i = 0; i < n; i += step) {
        uint8_t r = img.data[i * 4];
        uint8_t g = img.data[i * 4 + 1];
        uint8_t b = img.data[i * 4 + 2];
        uint8_t l = static_cast<uint8_t>(0.299f * r + 0.587f * g + 0.114f * b);
        h.r[r]++; h.g[g]++; h.b[b]++; h.luma[l]++;
    }
    uint32_t m = 1;
    for (int i = 1; i < 255; ++i) {
        m = std::max({ m, h.r[i], h.g[i], h.b[i], h.luma[i] });
    }
    h.max_val = m;
    return h;
}

// --- INI AYAR PROFILI KAYDET / YUKLE ---
inline bool save_config_ini(const std::wstring& path, const UpscaleConfig& c, int jpeg_q, int png_c, int fmt_idx, float mult) {
    FILE* f = _wfopen(path.c_str(), L"w");
    if (!f) return false;
    fprintf(f, "algorithm=%d\nlanczos_lobes=%d\nmitchell_b=%.4f\nmitchell_c=%.4f\nanti_ringing=%.4f\n",
            static_cast<int>(c.algorithm), c.lanczos_lobes, c.mitchell_b, c.mitchell_c, c.anti_ringing);
    fprintf(f, "linear_light=%d\npremultiply_alpha=%d\niterative_passes=%d\ninter_pass_cas=%.4f\n",
            c.linear_light ? 1 : 0, c.premultiply_alpha ? 1 : 0, c.iterative_passes ? 1 : 0, c.inter_pass_cas);
    fprintf(f, "median_denoise=%d\npre_denoise=%.4f\nca_shift=%.4f\ncas_enabled=%d\ncas_strength=%.4f\n",
            c.median_denoise ? 1 : 0, c.pre_denoise, c.ca_shift, c.cas_enabled ? 1 : 0, c.cas_strength);
    fprintf(f, "usm_enabled=%d\nusm_amount=%.4f\nusm_radius=%d\nusm_threshold=%d\n",
            c.usm_enabled ? 1 : 0, c.usm_amount, c.usm_radius, c.usm_threshold);
    fprintf(f, "contrast=%.4f\nvibrance=%.4f\nfilm_grain=%.4f\nthreads=%d\n",
            c.contrast, c.vibrance, c.film_grain, c.threads);
    fprintf(f, "jpeg_quality=%d\npng_comp=%d\nformat=%d\nmultiplier=%.2f\n",
            jpeg_q, png_c, fmt_idx, mult);
    fclose(f);
    return true;
}

inline bool load_config_ini(const std::wstring& path, UpscaleConfig& c, int& jpeg_q, int& png_c, int& fmt_idx, float& mult) {
    FILE* f = _wfopen(path.c_str(), L"r");
    if (!f) return false;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char key[64]; float val = 0;
        if (sscanf(line, "%63[^=]=%f", key, &val) == 2) {
            std::string k(key);
            if (k == "algorithm") c.algorithm = static_cast<Algorithm>(std::clamp<int>(static_cast<int>(val), 0, ALGORITHM_COUNT - 1));
            else if (k == "lanczos_lobes") c.lanczos_lobes = std::clamp<int>(static_cast<int>(val), 2, 6);
            else if (k == "mitchell_b") c.mitchell_b = std::clamp(val, 0.0f, 1.0f);
            else if (k == "mitchell_c") c.mitchell_c = std::clamp(val, 0.0f, 1.0f);
            else if (k == "anti_ringing") c.anti_ringing = std::clamp(val, 0.0f, 1.0f);
            else if (k == "linear_light") c.linear_light = val > 0.5f;
            else if (k == "premultiply_alpha") c.premultiply_alpha = val > 0.5f;
            else if (k == "iterative_passes") c.iterative_passes = val > 0.5f;
            else if (k == "inter_pass_cas") c.inter_pass_cas = std::clamp(val, 0.0f, 1.0f);
            else if (k == "median_denoise") c.median_denoise = val > 0.5f;
            else if (k == "pre_denoise") c.pre_denoise = std::clamp(val, 0.0f, 1.0f);
            else if (k == "ca_shift") c.ca_shift = std::clamp(val, -3.0f, 3.0f);
            else if (k == "cas_enabled") c.cas_enabled = val > 0.5f;
            else if (k == "cas_strength") c.cas_strength = std::clamp(val, 0.0f, 1.5f);
            else if (k == "usm_enabled") c.usm_enabled = val > 0.5f;
            else if (k == "usm_amount") c.usm_amount = std::clamp(val, 0.0f, 3.0f);
            else if (k == "usm_radius") c.usm_radius = std::clamp<int>(static_cast<int>(val), 1, 8);
            else if (k == "usm_threshold") c.usm_threshold = std::clamp<int>(static_cast<int>(val), 0, 50);
            else if (k == "contrast") c.contrast = std::clamp(val, -0.5f, 0.5f);
            else if (k == "vibrance") c.vibrance = std::clamp(val, -1.0f, 1.0f);
            else if (k == "film_grain") c.film_grain = std::clamp(val, 0.0f, 0.25f);
            else if (k == "threads") c.threads = std::max(0, static_cast<int>(val));
            else if (k == "jpeg_quality") jpeg_q = std::clamp<int>(static_cast<int>(val), 50, 100);
            else if (k == "png_comp") png_c = std::clamp<int>(static_cast<int>(val), 0, 10);
            else if (k == "format") fmt_idx = std::clamp<int>(static_cast<int>(val), 0, FORMAT_COUNT - 1);
            else if (k == "multiplier") mult = std::clamp(val, 1.0f, 32.0f);
        }
    }
    fclose(f);
    return true;
}

} // namespace engine