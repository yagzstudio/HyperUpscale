// Derleme (MinGW / TDM-GCC-64):
// g++ -std=c++17 -O3 -march=native main.cpp -o HyperUpscaler.exe -mwindows -lcomdlg32 -lgdi32 -lshell32

#define _WIN32_WINNT 0x0601
#define WINVER 0x0601
#define UNICODE
#define _UNICODE
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef GET_X_LPARAM
#define GET_X_LPARAM(lp) ((int)(short)LOWORD(lp))
#endif
#ifndef GET_Y_LPARAM
#define GET_Y_LPARAM(lp) ((int)(short)HIWORD(lp))
#endif

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine.hpp"

using namespace engine;

// --- DUZ DARK TEMA PALETI (Sifir Gradyan, Sifir Susleme) ---
namespace Theme {
    constexpr COLORREF BG_ROOT    = RGB(11, 11, 13);
    constexpr COLORREF BG_PANEL   = RGB(17, 17, 20);
    constexpr COLORREF BG_CTRL    = RGB(26, 26, 31);
    constexpr COLORREF BG_HOVER   = RGB(38, 38, 45);
    constexpr COLORREF BG_ACTIVE  = RGB(52, 52, 62);
    constexpr COLORREF BORDER     = RGB(42, 42, 50);
    constexpr COLORREF TEXT_MAIN  = RGB(236, 236, 240);
    constexpr COLORREF TEXT_MUTED = RGB(138, 138, 150);
    constexpr COLORREF ACCENT_WHT = RGB(238, 238, 242);
    constexpr COLORREF ACCENT_OK  = RGB(105, 220, 145);
    constexpr COLORREF ACCENT_WRN = RGB(235, 185, 70);
    constexpr COLORREF ACCENT_ERR = RGB(220, 75, 75);
}

constexpr UINT WM_APP_DONE      = WM_APP + 1;
constexpr UINT WM_APP_BATCH_UPD = WM_APP + 2;
constexpr UINT WM_APP_SLIDER    = WM_APP + 10;
constexpr UINT WM_APP_TOGGLE    = WM_APP + 11;
constexpr UINT WM_APP_BTN       = WM_APP + 12;

// --- KONTROL ID'LERI ---
enum CtrlId {
    ID_BTN_OPEN = 100, ID_BTN_BATCH, ID_BTN_PASTE, ID_BTN_INI_LOAD, ID_BTN_INI_SAVE,
    ID_BTN_ROT90, ID_BTN_FLIPH, ID_BTN_FLIPV,
    ID_PRE_PHOTO, ID_PRE_ULTRA, ID_PRE_ANIME, ID_PRE_PIXEL, ID_PRE_SPEED,
    ID_BTN_MODE_MUL, ID_BTN_MODE_PX, ID_TGL_EXTREME, ID_TGL_ASPECT,
    ID_SLD_MUL, ID_MUL_2X, ID_MUL_4X, ID_MUL_8X, ID_MUL_16X,
    ID_EDIT_W, ID_EDIT_H,
    ID_CMB_ALG, ID_SLD_LOBES, ID_SLD_MB, ID_SLD_MC, ID_SLD_AR,
    ID_TGL_LIN, ID_TGL_PREMUL, ID_TGL_ITER, ID_SLD_INTER_CAS, ID_SLD_THREADS,
    ID_TGL_MEDIAN, ID_SLD_DENOISE, ID_SLD_CA,
    ID_TGL_CAS, ID_SLD_CAS, ID_TGL_USM, ID_SLD_USM_AMT, ID_SLD_USM_RAD, ID_SLD_USM_THR,
    ID_SLD_CONTRAST, ID_SLD_VIBRANCE, ID_SLD_GRAIN,
    ID_CMB_FMT, ID_SLD_JPGQ, ID_SLD_PNGC, ID_TGL_AUTOSAVE,
    ID_ACT_START, ID_ACT_CANCEL, ID_ACT_SAVE, ID_ACT_COPY, ID_ACT_EXPLORER,
    ID_VIEW_ORIG, ID_VIEW_OUT, ID_VIEW_SPLIT, ID_VIEW_CROP, ID_VIEW_DIFF
};

enum class ViewMode { Original, Upscaled, Split, Crop1To1, DiffMap };

// --- GLOBAL GDI KAYNAKLARI ---
HFONT g_fontUI = nullptr;
HFONT g_fontBold = nullptr;
HFONT g_fontSmall = nullptr;
HFONT g_fontMono = nullptr;
HBRUSH g_brRoot = nullptr;
HBRUSH g_brPanel = nullptr;
HBRUSH g_brCtrl = nullptr;

// --- DWM DARK TITLEBAR (DINAMIK YUKLEME) ---
void enable_dark_titlebar(HWND hwnd) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = reinterpret_cast<Fn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
    if (fn) {
        BOOL val = TRUE;
        if (FAILED(fn(hwnd, 20, &val, sizeof(val)))) {
            fn(hwnd, 19, &val, sizeof(val));
        }
    }
    FreeLibrary(dwm);
}

// --- OZEL FLAT KONTROLLER ---
struct FlatBtnData {
    int id;
    std::wstring text;
    bool primary = false;
    bool danger = false;
    bool active = false;
    bool enabled = true;
    bool hovered = false;
};

LRESULT CALLBACK FlatBtnProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* d = reinterpret_cast<FlatBtnData*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_MOUSEMOVE:
            if (d && !d->hovered) {
                d->hovered = true;
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSELEAVE:
            if (d) { d->hovered = false; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_LBUTTONUP:
            if (d && d->enabled) {
                SendMessageW(GetAncestor(hwnd, GA_ROOT), WM_APP_BTN, d->id, 0);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            COLORREF bg = Theme::BG_CTRL;
            COLORREF fg = Theme::TEXT_MAIN;
            COLORREF br = Theme::BORDER;

            if (d) {
                if (!d->enabled) {
                    bg = RGB(20, 20, 24); fg = RGB(85, 85, 95);
                } else if (d->primary) {
                    bg = d->hovered ? RGB(255, 255, 255) : Theme::ACCENT_WHT;
                    fg = RGB(10, 10, 12);
                    br = bg;
                } else if (d->danger) {
                    bg = d->hovered ? RGB(235, 90, 90) : Theme::ACCENT_ERR;
                    fg = RGB(255, 255, 255);
                    br = bg;
                } else if (d->active) {
                    bg = Theme::ACCENT_WHT;
                    fg = RGB(10, 10, 12);
                    br = bg;
                } else if (d->hovered) {
                    bg = Theme::BG_HOVER;
                    br = RGB(75, 75, 88);
                }
            }

            HBRUSH hbr = CreateSolidBrush(bg);
            FillRect(hdc, &rc, hbr);
            DeleteObject(hbr);

            HPEN pen = CreatePen(PS_SOLID, 1, br);
            HGDIOBJ oldP = SelectObject(hdc, pen);
            HGDIOBJ oldB = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
            SelectObject(hdc, oldP); SelectObject(hdc, oldB);
            DeleteObject(pen);

            if (d) {
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, fg);
                HGDIOBJ oldF = SelectObject(hdc, d->primary ? g_fontBold : g_fontUI);
                DrawTextW(hdc, d->text.c_str(), -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, oldF);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            delete d;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

struct FlatToggleData {
    int id;
    std::wstring text;
    bool checked = false;
    bool hovered = false;
};

LRESULT CALLBACK FlatToggleProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* d = reinterpret_cast<FlatToggleData*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_MOUSEMOVE:
            if (d && !d->hovered) {
                d->hovered = true;
                TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        case WM_MOUSELEAVE:
            if (d) { d->hovered = false; InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        case WM_LBUTTONUP:
            if (d) {
                d->checked = !d->checked;
                InvalidateRect(hwnd, nullptr, FALSE);
                SendMessageW(GetAncestor(hwnd, GA_ROOT), WM_APP_TOGGLE, d->id, d->checked ? 1 : 0);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_brPanel);
            if (d) {
                int box = 14;
                int by = (rc.bottom - box) / 2;
                RECT brc{ 2, by, 2 + box, by + box };
                HBRUSH fb = CreateSolidBrush(d->checked ? Theme::ACCENT_WHT : Theme::BG_CTRL);
                FillRect(hdc, &brc, fb);
                DeleteObject(fb);

                HPEN pen = CreatePen(PS_SOLID, 1, d->hovered ? Theme::ACCENT_WHT : Theme::BORDER);
                HGDIOBJ op = SelectObject(hdc, pen);
                HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, brc.left, brc.top, brc.right, brc.bottom);
                SelectObject(hdc, op); SelectObject(hdc, ob);
                DeleteObject(pen);

                if (d->checked) {
                    RECT inner{ brc.left + 3, brc.top + 3, brc.right - 3, brc.bottom - 3 };
                    HBRUSH ib = CreateSolidBrush(RGB(12, 12, 14));
                    FillRect(hdc, &inner, ib);
                    DeleteObject(ib);
                }

                RECT trc{ 24, 0, rc.right, rc.bottom };
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, d->checked ? Theme::TEXT_MAIN : Theme::TEXT_MUTED);
                HGDIOBJ of = SelectObject(hdc, g_fontUI);
                DrawTextW(hdc, d->text.c_str(), -1, &trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, of);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            delete d;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

struct FlatSliderData {
    int id;
    std::wstring label;
    std::wstring suffix;
    float min_v = 0.0f;
    float max_v = 1.0f;
    float step = 0.01f;
    float val = 0.0f;
    int decimals = 2;
    bool dragging = false;
};

LRESULT CALLBACK FlatSliderProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* d = reinterpret_cast<FlatSliderData*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    auto update_from_x = [&](int x) {
        if (!d) return;
        RECT rc; GetClientRect(hwnd, &rc);
        int pad = 6;
        float t = std::clamp(static_cast<float>(x - pad) / std::max(1, static_cast<int>(rc.right - 2 * pad)), 0.0f, 1.0f);
        float raw = d->min_v + t * (d->max_v - d->min_v);
        if (d->step > 0.0f) raw = std::round(raw / d->step) * d->step;
        raw = std::clamp(raw, d->min_v, d->max_v);
        if (std::fabs(raw - d->val) > 1e-5f) {
            d->val = raw;
            InvalidateRect(hwnd, nullptr, FALSE);
            SendMessageW(GetAncestor(hwnd, GA_ROOT), WM_APP_SLIDER, d->id, reinterpret_cast<LPARAM>(d));
        }
    };

    switch (msg) {
        case WM_LBUTTONDOWN:
            if (d) { d->dragging = true; SetCapture(hwnd); update_from_x(GET_X_LPARAM(lp)); }
            return 0;
        case WM_MOUSEMOVE:
            if (d && d->dragging) update_from_x(GET_X_LPARAM(lp));
            return 0;
        case WM_LBUTTONUP:
            if (d && d->dragging) { d->dragging = false; ReleaseCapture(); }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_brPanel);
            if (d) {
                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ of = SelectObject(hdc, g_fontSmall);
                RECT lrc{ 2, 0, rc.right - 64, 16 };
                SetTextColor(hdc, Theme::TEXT_MUTED);
                DrawTextW(hdc, d->label.c_str(), -1, &lrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                wchar_t vbuf[64];
                if (d->decimals == 0) swprintf(vbuf, 64, L"%.0f%ls", d->val, d->suffix.c_str());
                else if (d->decimals == 1) swprintf(vbuf, 64, L"%.1f%ls", d->val, d->suffix.c_str());
                else swprintf(vbuf, 64, L"%.2f%ls", d->val, d->suffix.c_str());

                RECT vrc{ rc.right - 72, 0, rc.right - 2, 16 };
                SetTextColor(hdc, Theme::TEXT_MAIN);
                SelectObject(hdc, g_fontMono);
                DrawTextW(hdc, vbuf, -1, &vrc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
                SelectObject(hdc, of);

                int pad = 6;
                int ty = 24;
                int tw = std::max(1, static_cast<int>(rc.right - 2 * pad));
                float t = (d->max_v > d->min_v) ? std::clamp((d->val - d->min_v) / (d->max_v - d->min_v), 0.0f, 1.0f) : 0.0f;
                int fill_x = pad + static_cast<int>(t * tw);

                RECT tr_bg{ pad, ty, rc.right - pad, ty + 3 };
                HBRUSH br_t = CreateSolidBrush(Theme::BORDER);
                FillRect(hdc, &tr_bg, br_t);
                DeleteObject(br_t);

                RECT tr_fg{ pad, ty, fill_x, ty + 3 };
                HBRUSH br_f = CreateSolidBrush(Theme::ACCENT_WHT);
                FillRect(hdc, &tr_fg, br_f);
                DeleteObject(br_f);

                RECT th{ fill_x - 4, ty - 4, fill_x + 4, ty + 7 };
                HBRUSH br_th = CreateSolidBrush(Theme::ACCENT_WHT);
                FillRect(hdc, &th, br_th);
                DeleteObject(br_th);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_DESTROY:
            delete d;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// --- ANA UYGULAMA DURUMU ---
struct AppState {
    HWND hwnd = nullptr;
    HWND sidebar = nullptr;
    HWND canvas = nullptr;
    HWND edit_w = nullptr;
    HWND edit_h = nullptr;
    HWND cmb_alg = nullptr;
    HWND cmb_fmt = nullptr;
    HWND lbl_ram = nullptr;
    HWND lbl_src = nullptr;

    std::vector<HWND> sidebar_children;
    int sidebar_content_h = 0;
    int scroll_y = 0;

    // Kontrol haritalari
    HWND h_btns[64] = {};
    HWND h_tgls[64] = {};
    HWND h_slds[64] = {};

    // Gorsel & Motor durumu
    std::wstring src_path;
    std::wstring last_saved_path;
    Image src_img;
    Image src_thumb;
    std::vector<uint8_t> src_bgra;

    Image out_img;
    Image out_thumb;
    std::vector<uint8_t> out_bgra;

    Image diff_thumb;
    std::vector<uint8_t> diff_bgra;

    Image crop_patch;
    std::vector<uint8_t> crop_bgra;

    Histogram active_hist;

    UpscaleConfig cfg;
    bool mode_custom_px = false;
    float multiplier = 4.0f;
    bool unlock_extreme = false;
    bool keep_aspect = true;
    int custom_w = 3840;
    int custom_h = 2160;
    bool updating_edits = false;

    OutputFormat out_fmt = OutputFormat::Png;
    int jpeg_quality = 95;
    int png_comp = 6;
    bool auto_save = false;
    int max_threads = 4;

    ViewMode view_mode = ViewMode::Original;
    float split_ratio = 0.5f;
    float crop_x = 0.5f;
    float crop_y = 0.5f;
    int crop_zoom = 1; // 1, 2, 4
    bool dragging_canvas = false;
    POINT last_mouse{ 0, 0 };

    // Asenkron Isci
    std::atomic<bool> is_running{ false };
    std::atomic<bool> cancel_flag{ false };
    std::atomic<int> progress{ 0 };
    std::mutex status_mtx;
    std::wstring status_text = L"Hazir. Gorsel sec, yapistir (Ctrl+V) veya surukle-birak.";
    std::wstring toast_text;
    double last_sec = 0.0;
    double last_mp_s = 0.0;

    std::thread worker;
    std::mutex result_mtx;
    Image pending_out;
    Image pending_thumb;
    double pending_sec = 0.0;
};

AppState g_app;

// --- PANO (CLIPBOARD) KOPYALA & YAPISTIR ---
bool paste_from_clipboard(Image& out) {
    if (!OpenClipboard(g_app.hwnd)) return false;
    HANDLE h = GetClipboardData(CF_DIB);
    if (!h) { CloseClipboard(); return false; }

    auto* bih = reinterpret_cast<BITMAPINFOHEADER*>(GlobalLock(h));
    if (!bih || (bih->biBitCount != 24 && bih->biBitCount != 32) || bih->biCompression != BI_RGB) {
        if (bih) GlobalUnlock(h);
        CloseClipboard();
        return false;
    }

    int w = bih->biWidth;
    int h_abs = std::abs(bih->biHeight);
    bool top_down = bih->biHeight < 0;
    int bpp = bih->biBitCount;
    int stride = ((w * bpp + 31) / 32) * 4;
    const uint8_t* bits = reinterpret_cast<const uint8_t*>(bih) + bih->biSize + bih->biClrUsed * 4;

    out.w = w;
    out.h = h_abs;
    out.data.resize(static_cast<size_t>(w) * h_abs * 4);

    for (int y = 0; y < h_abs; ++y) {
        int sy = top_down ? y : (h_abs - 1 - y);
        const uint8_t* srow = bits + static_cast<size_t>(sy) * stride;
        uint8_t* drow = &out.data[static_cast<size_t>(y) * w * 4];
        for (int x = 0; x < w; ++x) {
            int si = x * (bpp / 8);
            drow[x * 4]     = srow[si + 2];
            drow[x * 4 + 1] = srow[si + 1];
            drow[x * 4 + 2] = srow[si];
            drow[x * 4 + 3] = (bpp == 32) ? srow[si + 3] : 255;
        }
    }

    GlobalUnlock(h);
    CloseClipboard();
    return true;
}

bool copy_to_clipboard(const Image& img) {
    if (img.empty()) return false;
    size_t px_bytes = static_cast<size_t>(img.w) * img.h * 4;
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + px_bytes);
    if (!hg) return false;
    auto* ptr = reinterpret_cast<uint8_t*>(GlobalLock(hg));
    auto* bih = reinterpret_cast<BITMAPINFOHEADER*>(ptr);
    std::memset(bih, 0, sizeof(BITMAPINFOHEADER));
    bih->biSize = sizeof(BITMAPINFOHEADER);
    bih->biWidth = img.w;
    bih->biHeight = img.h; // Bottom-up (tum Windows uygulamalariyla uyumlu)
    bih->biPlanes = 1;
    bih->biBitCount = 32;
    bih->biCompression = BI_RGB;
    bih->biSizeImage = static_cast<DWORD>(px_bytes);

    uint8_t* dst = ptr + sizeof(BITMAPINFOHEADER);
    for (int y = 0; y < img.h; ++y) {
        const uint8_t* srow = &img.data[static_cast<size_t>(img.h - 1 - y) * img.w * 4];
        uint8_t* drow = dst + static_cast<size_t>(y) * img.w * 4;
        for (int x = 0; x < img.w; ++x) {
            drow[x * 4]     = srow[x * 4 + 2];
            drow[x * 4 + 1] = srow[x * 4 + 1];
            drow[x * 4 + 2] = srow[x * 4];
            drow[x * 4 + 3] = srow[x * 4 + 3];
        }
    }
    GlobalUnlock(hg);

    if (!OpenClipboard(g_app.hwnd)) { GlobalFree(hg); return false; }
    EmptyClipboard();
    SetClipboardData(CF_DIB, hg);
    CloseClipboard();
    return true;
}

// --- KONTROL YARDIMCILARI ---
HWND find_ctrl(int id) {
    HWND h = GetDlgItem(g_app.hwnd, id);
    if (!h && g_app.sidebar) h = GetDlgItem(g_app.sidebar, id);
    return h;
}

void set_btn_active(int id, bool act) {
    if (HWND h = find_ctrl(id)) {
        if (auto* d = reinterpret_cast<FlatBtnData*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
            d->active = act;
            InvalidateRect(h, nullptr, FALSE);
        }
    }
}

void set_btn_enabled(int id, bool en) {
    if (HWND h = find_ctrl(id)) {
        if (auto* d = reinterpret_cast<FlatBtnData*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
            d->enabled = en;
            InvalidateRect(h, nullptr, FALSE);
        }
    }
}

void set_toggle_val(int id, bool chk) {
    if (HWND h = find_ctrl(id)) {
        if (auto* d = reinterpret_cast<FlatToggleData*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
            d->checked = chk;
            InvalidateRect(h, nullptr, FALSE);
        }
    }
}

void set_slider_val(int id, float v, float new_max = -9999.0f) {
    if (HWND h = find_ctrl(id)) {
        if (auto* d = reinterpret_cast<FlatSliderData*>(GetWindowLongPtrW(h, GWLP_USERDATA))) {
            if (new_max > -9000.0f) d->max_v = new_max;
            d->val = std::clamp(v, d->min_v, d->max_v);
            InvalidateRect(h, nullptr, FALSE);
        }
    }
}

// --- HEDEF BOYUT & CANLI RAM HESAPLAYICI ---
std::pair<int, int> computed_target() {
    int max_dim = g_app.unlock_extreme ? 32768 : 16384;
    if (!g_app.src_img.empty()) {
        if (!g_app.mode_custom_px) {
            int w = std::clamp(static_cast<int>(std::round(g_app.src_img.w * g_app.multiplier)), 1, max_dim);
            int h = std::clamp(static_cast<int>(std::round(g_app.src_img.h * g_app.multiplier)), 1, max_dim);
            return { w, h };
        }
        return { std::clamp(g_app.custom_w, 1, max_dim), std::clamp(g_app.custom_h, 1, max_dim) };
    }
    return { g_app.custom_w, g_app.custom_h };
}

void update_ram_info() {
    if (!g_app.lbl_ram) return;
    if (g_app.src_img.empty()) {
        SetWindowTextW(g_app.lbl_ram, L"Kaynak: -\nHedef:  -\nTahmini RAM: -");
        return;
    }
    auto [tw, th] = computed_target();
    double mp = (static_cast<double>(tw) * th) / 1e6;
    double gb = (static_cast<double>(tw) * th * 4.0 * 2.3) / (1024.0 * 1024.0 * 1024.0);
    wchar_t buf[256];
    swprintf(buf, 256, L"Kaynak: %d x %d px\nHedef:  %d x %d px (%.1f MP)\nTahmini RAM: ~%.2f GB",
             g_app.src_img.w, g_app.src_img.h, tw, th, mp, gb);
    SetWindowTextW(g_app.lbl_ram, buf);
    InvalidateRect(g_app.lbl_ram, nullptr, TRUE);
}

void update_view_buttons() {
    set_btn_active(ID_VIEW_ORIG,  g_app.view_mode == ViewMode::Original);
    set_btn_active(ID_VIEW_OUT,   g_app.view_mode == ViewMode::Upscaled);
    set_btn_active(ID_VIEW_SPLIT, g_app.view_mode == ViewMode::Split);
    set_btn_active(ID_VIEW_CROP,  g_app.view_mode == ViewMode::Crop1To1);
    set_btn_active(ID_VIEW_DIFF,  g_app.view_mode == ViewMode::DiffMap);

    bool has_out = !g_app.out_img.empty();
    bool idle = !g_app.is_running.load();
    set_btn_enabled(ID_VIEW_OUT,   has_out);
    set_btn_enabled(ID_VIEW_SPLIT, has_out);
    set_btn_enabled(ID_VIEW_CROP,  has_out);
    set_btn_enabled(ID_VIEW_DIFF,  has_out);

    set_btn_enabled(ID_ACT_START,    !g_app.src_img.empty() && idle);
    set_btn_enabled(ID_ACT_CANCEL,   !idle);
    set_btn_enabled(ID_ACT_SAVE,     has_out && idle);
    set_btn_enabled(ID_ACT_COPY,     has_out && idle);
    set_btn_enabled(ID_ACT_EXPLORER, !g_app.last_saved_path.empty());
}

void refresh_crop_patch() {
    if (g_app.out_img.empty() || !g_app.canvas) return;
    RECT rc; GetClientRect(g_app.canvas, &rc);
    int vw = std::max(64, static_cast<int>(rc.right - 20) / g_app.crop_zoom);
    int vh = std::max(64, static_cast<int>(rc.bottom - 20) / g_app.crop_zoom);
    g_app.crop_patch = crop_1to1(g_app.out_img, g_app.crop_x, g_app.crop_y, vw, vh);
    g_app.crop_bgra = to_bgra(g_app.crop_patch);
}

void refresh_active_histogram() {
    if (g_app.view_mode == ViewMode::Original || g_app.out_img.empty())
        g_app.active_hist = compute_histogram(g_app.src_img);
    else
        g_app.active_hist = compute_histogram(g_app.out_img);
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void set_source_image(Image&& img, const std::wstring& path_label) {
    g_app.src_img = std::move(img);
    g_app.src_path = path_label;
    g_app.src_thumb = make_preview_thumb(g_app.src_img, 1400);
    g_app.src_bgra = to_bgra(g_app.src_thumb);

    g_app.out_img = {};
    g_app.out_thumb = {};
    g_app.out_bgra.clear();
    g_app.diff_thumb = {};
    g_app.diff_bgra.clear();
    g_app.crop_patch = {};
    g_app.crop_bgra.clear();

    g_app.custom_w = static_cast<int>(std::round(g_app.src_img.w * g_app.multiplier));
    g_app.custom_h = static_cast<int>(std::round(g_app.src_img.h * g_app.multiplier));
    g_app.updating_edits = true;
    SetWindowTextW(g_app.edit_w, std::to_wstring(g_app.custom_w).c_str());
    SetWindowTextW(g_app.edit_h, std::to_wstring(g_app.custom_h).c_str());
    g_app.updating_edits = false;

    size_t pos = path_label.find_last_of(L"\\/");
    std::wstring short_name = (pos == std::wstring::npos) ? path_label : path_label.substr(pos + 1);
    if (g_app.lbl_src) SetWindowTextW(g_app.lbl_src, short_name.c_str());

    g_app.view_mode = ViewMode::Original;
    g_app.toast_text = L"Yuklendi: " + short_name;
    update_ram_info();
    update_view_buttons();
    refresh_active_histogram();
    InvalidateRect(g_app.canvas, nullptr, FALSE);
}

void sync_ui_from_config() {
    SendMessageW(g_app.cmb_alg, CB_SETCURSEL, static_cast<int>(g_app.cfg.algorithm), 0);
    SendMessageW(g_app.cmb_fmt, CB_SETCURSEL, static_cast<int>(g_app.out_fmt), 0);
    set_slider_val(ID_SLD_MUL, g_app.multiplier, g_app.unlock_extreme ? 32.0f : 16.0f);
    set_slider_val(ID_SLD_LOBES, static_cast<float>(g_app.cfg.lanczos_lobes));
    set_slider_val(ID_SLD_MB, g_app.cfg.mitchell_b);
    set_slider_val(ID_SLD_MC, g_app.cfg.mitchell_c);
    set_slider_val(ID_SLD_AR, g_app.cfg.anti_ringing);
    set_toggle_val(ID_TGL_LIN, g_app.cfg.linear_light);
    set_toggle_val(ID_TGL_PREMUL, g_app.cfg.premultiply_alpha);
    set_toggle_val(ID_TGL_ITER, g_app.cfg.iterative_passes);
    set_slider_val(ID_SLD_INTER_CAS, g_app.cfg.inter_pass_cas);
    set_slider_val(ID_SLD_THREADS, static_cast<float>(g_app.cfg.threads));
    set_toggle_val(ID_TGL_MEDIAN, g_app.cfg.median_denoise);
    set_slider_val(ID_SLD_DENOISE, g_app.cfg.pre_denoise);
    set_slider_val(ID_SLD_CA, g_app.cfg.ca_shift);
    set_toggle_val(ID_TGL_CAS, g_app.cfg.cas_enabled);
    set_slider_val(ID_SLD_CAS, g_app.cfg.cas_strength);
    set_toggle_val(ID_TGL_USM, g_app.cfg.usm_enabled);
    set_slider_val(ID_SLD_USM_AMT, g_app.cfg.usm_amount);
    set_slider_val(ID_SLD_USM_RAD, static_cast<float>(g_app.cfg.usm_radius));
    set_slider_val(ID_SLD_USM_THR, static_cast<float>(g_app.cfg.usm_threshold));
    set_slider_val(ID_SLD_CONTRAST, g_app.cfg.contrast);
    set_slider_val(ID_SLD_VIBRANCE, g_app.cfg.vibrance);
    set_slider_val(ID_SLD_GRAIN, g_app.cfg.film_grain);
    set_slider_val(ID_SLD_JPGQ, static_cast<float>(g_app.jpeg_quality));
    set_slider_val(ID_SLD_PNGC, static_cast<float>(g_app.png_comp));
    set_toggle_val(ID_TGL_AUTOSAVE, g_app.auto_save);
    update_ram_info();
}

void apply_preset(int id) {
    auto& c = g_app.cfg;
    c.median_denoise = false; c.ca_shift = 0.0f; c.contrast = 0.0f; c.vibrance = 0.0f; c.film_grain = 0.0f;
    if (id == ID_PRE_PHOTO) {
        c.algorithm = Algorithm::CatmullRom; c.anti_ringing = 0.25f; c.linear_light = true;
        c.iterative_passes = true; c.inter_pass_cas = 0.25f; c.pre_denoise = 0.0f;
        c.cas_enabled = true; c.cas_strength = 0.65f; c.usm_enabled = false;
    } else if (id == ID_PRE_ULTRA) {
        c.algorithm = Algorithm::Lanczos; c.lanczos_lobes = 4; c.anti_ringing = 0.35f; c.linear_light = true;
        c.iterative_passes = true; c.inter_pass_cas = 0.45f; c.pre_denoise = 0.15f;
        c.cas_enabled = true; c.cas_strength = 1.15f; c.usm_enabled = true;
        c.usm_amount = 0.9f; c.usm_radius = 2; c.usm_threshold = 4;
    } else if (id == ID_PRE_ANIME) {
        c.algorithm = Algorithm::Spline36; c.anti_ringing = 0.55f; c.linear_light = true;
        c.iterative_passes = true; c.inter_pass_cas = 0.50f; c.pre_denoise = 0.45f;
        c.cas_enabled = true; c.cas_strength = 0.95f; c.usm_enabled = false;
    } else if (id == ID_PRE_PIXEL) {
        c.algorithm = Algorithm::Nearest; c.anti_ringing = 0.0f; c.linear_light = false;
        c.premultiply_alpha = false; c.iterative_passes = false; c.pre_denoise = 0.0f;
        c.cas_enabled = false; c.usm_enabled = false;
    } else if (id == ID_PRE_SPEED) {
        c.algorithm = Algorithm::Bilinear; c.anti_ringing = 0.0f; c.linear_light = false;
        c.iterative_passes = false; c.pre_denoise = 0.0f; c.cas_enabled = true;
        c.cas_strength = 0.5f; c.usm_enabled = false;
    }
    sync_ui_from_config();
}

// --- OTOMATIK VEYA DIYALOGLU KAYDETME ---
std::wstring build_default_save_path(const std::wstring& src_p, int w, int h, OutputFormat fmt) {
    std::wstring base = src_p.empty() || src_p == L"Pano (Clipboard)" ? L"upscaled" : src_p;
    size_t dot = base.find_last_of(L'.');
    size_t slash = base.find_last_of(L"\\/");
    if (dot != std::wstring::npos && (slash == std::wstring::npos || dot > slash))
        base = base.substr(0, dot);
    return base + L"_up_" + std::to_wstring(w) + L"x" + std::to_wstring(h) + L"." + format_ext(fmt);
}

void save_output_dialog() {
    if (g_app.out_img.empty()) return;
    std::wstring def = build_default_save_path(g_app.src_path, g_app.out_img.w, g_app.out_img.h, g_app.out_fmt);
    wchar_t buf[MAX_PATH] = {};
    wcsncpy(buf, def.c_str(), MAX_PATH - 1);

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = L"Tum Desteklenen\0*.png;*.jpg;*.bmp;*.tga;*.tiff\0PNG\0*.png\0JPEG\0*.jpg\0BMP\0*.bmp\0TGA\0*.tga\0TIFF\0*.tiff\0\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    ofn.lpstrDefExt = format_ext(g_app.out_fmt);

    if (GetSaveFileNameW(&ofn)) {
        if (save_image_unicode(buf, g_app.out_img, g_app.out_fmt, g_app.jpeg_quality, g_app.png_comp)) {
            g_app.last_saved_path = buf;
            g_app.toast_text = L"Kaydedildi: " + std::wstring(buf);
            update_view_buttons();
        } else {
            g_app.toast_text = L"Kaydetme basarisiz!";
        }
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

// --- TEKLI & TOPLU ASENKRON UPSCALE ---
void start_single_upscale() {
    if (g_app.src_img.empty() || g_app.is_running.load()) return;
    if (g_app.worker.joinable()) g_app.worker.join();

    auto [tw, th] = computed_target();
    UpscaleConfig cfg = g_app.cfg;
    cfg.target_w = tw;
    cfg.target_h = th;
    Image src_copy = g_app.src_img;

    g_app.is_running.store(true);
    g_app.cancel_flag.store(false);
    g_app.progress.store(0);
    {
        std::lock_guard<std::mutex> lk(g_app.status_mtx);
        g_app.status_text = L"Baslatiliyor...";
    }
    update_view_buttons();
    SetTimer(g_app.hwnd, 1, 50, nullptr);

    g_app.worker = std::thread([src_copy = std::move(src_copy), cfg]() {
        auto t0 = std::chrono::high_resolution_clock::now();
        Image res = run_upscale(src_copy, cfg, g_app.progress, g_app.cancel_flag, g_app.status_mtx, g_app.status_text);
        auto t1 = std::chrono::high_resolution_clock::now();
        double sec = std::chrono::duration<double>(t1 - t0).count();
        Image thumb = res.empty() ? Image{} : make_preview_thumb(res, 1400);

        {
            std::lock_guard<std::mutex> lk(g_app.result_mtx);
            g_app.pending_out = std::move(res);
            g_app.pending_thumb = std::move(thumb);
            g_app.pending_sec = sec;
        }
        PostMessageW(g_app.hwnd, WM_APP_DONE, 0, 0);
    });
}

void start_batch_upscale(std::vector<std::wstring> files) {
    if (files.empty() || g_app.is_running.load()) return;
    if (g_app.worker.joinable()) g_app.worker.join();

    UpscaleConfig cfg = g_app.cfg;
    bool custom_px = g_app.mode_custom_px;
    float mult = g_app.multiplier;
    int cw = g_app.custom_w, ch = g_app.custom_h;
    int max_dim = g_app.unlock_extreme ? 32768 : 16384;
    OutputFormat fmt = g_app.out_fmt;
    int jq = g_app.jpeg_quality, pc = g_app.png_comp;

    g_app.is_running.store(true);
    g_app.cancel_flag.store(false);
    g_app.progress.store(0);
    update_view_buttons();
    SetTimer(g_app.hwnd, 1, 50, nullptr);

    g_app.worker = std::thread([files = std::move(files), cfg, custom_px, mult, cw, ch, max_dim, fmt, jq, pc]() mutable {
        int done = 0;
        int total = static_cast<int>(files.size());
        for (int i = 0; i < total; ++i) {
            if (g_app.cancel_flag.load()) break;
            Image im;
            if (!load_image_unicode(files[i], im)) continue;
            cfg.target_w = custom_px ? std::clamp(cw, 1, max_dim) : std::clamp(static_cast<int>(std::round(im.w * mult)), 1, max_dim);
            cfg.target_h = custom_px ? std::clamp(ch, 1, max_dim) : std::clamp(static_cast<int>(std::round(im.h * mult)), 1, max_dim);

            std::atomic<int> sub_p{ 0 };
            std::wstring sub_st;
            {
                std::lock_guard<std::mutex> lk(g_app.status_mtx);
                g_app.status_text = L"Toplu [" + std::to_wstring(i + 1) + L"/" + std::to_wstring(total) + L"] Isleniyor...";
            }
            Image out = run_upscale(im, cfg, sub_p, g_app.cancel_flag, g_app.status_mtx, sub_st);
            if (!out.empty() && !g_app.cancel_flag.load()) {
                std::wstring outp = build_default_save_path(files[i], out.w, out.h, fmt);
                save_image_unicode(outp, out, fmt, jq, pc);
                done++;
            }
            g_app.progress.store(((i + 1) * 1000) / std::max(1, total));
        }
        {
            std::lock_guard<std::mutex> lk(g_app.status_mtx);
            g_app.status_text = g_app.cancel_flag.load()
                ? L"Toplu islem iptal edildi."
                : (L"Toplu islem tamamlandi: " + std::to_wstring(done) + L"/" + std::to_wstring(total) + L" dosya kaydedildi.");
        }
        PostMessageW(g_app.hwnd, WM_APP_BATCH_UPD, done, total);
    });
}

// --- ONIZLEME CANVAS (DOUBLE BUFFER + SPLIT WIPE + 1:1 PAN/ZOOM) ---
RECT calc_fit_rect(int vw, int vh, int iw, int ih) {
    if (iw <= 0 || ih <= 0) return { 0, 0, 0, 0 };
    float sc = std::min(static_cast<float>(vw - 16) / iw, static_cast<float>(vh - 16) / ih);
    sc = std::max(0.01f, sc);
    int dw = static_cast<int>(iw * sc);
    int dh = static_cast<int>(ih * sc);
    int x = (vw - dw) / 2;
    int y = (vh - dh) / 2;
    return { x, y, x + dw, y + dh };
}

void draw_bgra_fit(HDC hdc, const RECT& dst, const std::vector<uint8_t>& bgra, int iw, int ih, bool nearest) {
    if (bgra.empty() || iw <= 0 || ih <= 0) return;
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = iw;
    bmi.bmiHeader.biHeight = -ih; // Top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    SetStretchBltMode(hdc, nearest ? COLORONCOLOR : HALFTONE);
    StretchDIBits(hdc, dst.left, dst.top, dst.right - dst.left, dst.bottom - dst.top,
                  0, 0, iw, ih, bgra.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
}

LRESULT CALLBACK CanvasProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_LBUTTONDOWN: {
            g_app.dragging_canvas = true;
            g_app.last_mouse = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            SetCapture(hwnd);
            if (g_app.view_mode == ViewMode::Split && !g_app.out_thumb.empty()) {
                RECT rc; GetClientRect(hwnd, &rc);
                RECT fit = calc_fit_rect(rc.right, rc.bottom, g_app.out_thumb.w, g_app.out_thumb.h);
                g_app.split_ratio = std::clamp(static_cast<float>(g_app.last_mouse.x - fit.left) / std::max(1L, fit.right - fit.left), 0.0f, 1.0f);
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSEMOVE: {
            if (!g_app.dragging_canvas) return 0;
            int mx = GET_X_LPARAM(lp), my = GET_Y_LPARAM(lp);
            if (g_app.view_mode == ViewMode::Split && !g_app.out_thumb.empty()) {
                RECT rc; GetClientRect(hwnd, &rc);
                RECT fit = calc_fit_rect(rc.right, rc.bottom, g_app.out_thumb.w, g_app.out_thumb.h);
                g_app.split_ratio = std::clamp(static_cast<float>(mx - fit.left) / std::max(1L, fit.right - fit.left), 0.0f, 1.0f);
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (g_app.view_mode == ViewMode::Crop1To1 && !g_app.out_img.empty()) {
                int dx = mx - g_app.last_mouse.x;
                int dy = my - g_app.last_mouse.y;
                float denom_x = static_cast<float>(std::max(1, g_app.out_img.w - g_app.crop_patch.w));
                float denom_y = static_cast<float>(std::max(1, g_app.out_img.h - g_app.crop_patch.h));
                g_app.crop_x = std::clamp(g_app.crop_x - (dx / static_cast<float>(g_app.crop_zoom)) / denom_x, 0.0f, 1.0f);
                g_app.crop_y = std::clamp(g_app.crop_y - (dy / static_cast<float>(g_app.crop_zoom)) / denom_y, 0.0f, 1.0f);
                refresh_crop_patch();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            g_app.last_mouse = { mx, my };
            return 0;
        }
        case WM_LBUTTONUP:
            if (g_app.dragging_canvas) { g_app.dragging_canvas = false; ReleaseCapture(); }
            return 0;
        case WM_MOUSEWHEEL: {
            if (g_app.view_mode == ViewMode::Crop1To1 && !g_app.out_img.empty()) {
                int delta = GET_WHEEL_DELTA_WPARAM(wp);
                if (delta > 0) g_app.crop_zoom = std::min(4, g_app.crop_zoom * 2);
                else g_app.crop_zoom = std::max(1, g_app.crop_zoom / 2);
                refresh_crop_patch();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right, h = rc.bottom;

            HDC mem = CreateCompatibleDC(hdc);
            HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
            HGDIOBJ oldB = SelectObject(mem, bmp);

            FillRect(mem, &rc, g_brRoot);

            if (g_app.src_img.empty()) {
                SetBkMode(mem, TRANSPARENT);
                SetTextColor(mem, Theme::TEXT_MUTED);
                HGDIOBJ of = SelectObject(mem, g_fontUI);
                DrawTextW(mem, L"Gorsel sec, panodan yapistir (Ctrl+V) veya pencereye surukle-birak.\nBirden fazla dosya suruklersen toplu isleme baslar.", -1, &rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                SelectObject(mem, of);
            } else if (g_app.view_mode == ViewMode::Original) {
                RECT fit = calc_fit_rect(w, h, g_app.src_thumb.w, g_app.src_thumb.h);
                draw_bgra_fit(mem, fit, g_app.src_bgra, g_app.src_thumb.w, g_app.src_thumb.h, false);
            } else if (g_app.view_mode == ViewMode::Upscaled && !g_app.out_thumb.empty()) {
                RECT fit = calc_fit_rect(w, h, g_app.out_thumb.w, g_app.out_thumb.h);
                draw_bgra_fit(mem, fit, g_app.out_bgra, g_app.out_thumb.w, g_app.out_thumb.h, false);
            } else if (g_app.view_mode == ViewMode::DiffMap && !g_app.diff_thumb.empty()) {
                RECT fit = calc_fit_rect(w, h, g_app.diff_thumb.w, g_app.diff_thumb.h);
                draw_bgra_fit(mem, fit, g_app.diff_bgra, g_app.diff_thumb.w, g_app.diff_thumb.h, false);
            } else if (g_app.view_mode == ViewMode::Split && !g_app.out_thumb.empty()) {
                RECT fit = calc_fit_rect(w, h, g_app.out_thumb.w, g_app.out_thumb.h);
                int sx = fit.left + static_cast<int>((fit.right - fit.left) * g_app.split_ratio);

                // Sol: Orijinal
                HRGN rL = CreateRectRgn(fit.left, fit.top, sx, fit.bottom);
                SelectClipRgn(mem, rL);
                draw_bgra_fit(mem, fit, g_app.src_bgra, g_app.src_thumb.w, g_app.src_thumb.h, false);
                DeleteObject(rL);

                // Sag: Upscaled
                HRGN rR = CreateRectRgn(sx, fit.top, fit.right, fit.bottom);
                SelectClipRgn(mem, rR);
                draw_bgra_fit(mem, fit, g_app.out_bgra, g_app.out_thumb.w, g_app.out_thumb.h, false);
                DeleteObject(rR);
                SelectClipRgn(mem, nullptr);

                // Ayirici cizgi + etiketler
                HPEN pen = CreatePen(PS_SOLID, 1, Theme::ACCENT_WHT);
                HGDIOBJ op = SelectObject(mem, pen);
                MoveToEx(mem, sx, fit.top, nullptr);
                LineTo(mem, sx, fit.bottom);
                SelectObject(mem, op);
                DeleteObject(pen);

                RECT hdl{ sx - 4, (fit.top + fit.bottom) / 2 - 14, sx + 5, (fit.top + fit.bottom) / 2 + 14 };
                HBRUSH hb = CreateSolidBrush(Theme::ACCENT_WHT);
                FillRect(mem, &hdl, hb);
                DeleteObject(hb);

                SetBkMode(mem, OPAQUE);
                SetBkColor(mem, RGB(14, 14, 18));
                SetTextColor(mem, Theme::TEXT_MAIN);
                HGDIOBJ of = SelectObject(mem, g_fontSmall);
                TextOutW(mem, fit.left + 8, fit.top + 8, L" ORIJINAL ", 10);
                TextOutW(mem, fit.right - 74, fit.top + 8, L" UPSCALED ", 10);
                SelectObject(mem, of);
            } else if (g_app.view_mode == ViewMode::Crop1To1 && !g_app.crop_patch.empty()) {
                int dw = g_app.crop_patch.w * g_app.crop_zoom;
                int dh = g_app.crop_patch.h * g_app.crop_zoom;
                RECT dst{ (w - dw) / 2, (h - dh) / 2, (w + dw) / 2, (h + dh) / 2 };
                draw_bgra_fit(mem, dst, g_app.crop_bgra, g_app.crop_patch.w, g_app.crop_patch.h, true);

                wchar_t zbuf[64];
                swprintf(zbuf, 64, L" 1:1 DETAY | ZOOM %dx (Surukle: Gez | Tekerlek: Zoom) ", g_app.crop_zoom);
                SetBkMode(mem, OPAQUE);
                SetBkColor(mem, RGB(14, 14, 18));
                SetTextColor(mem, Theme::TEXT_MAIN);
                HGDIOBJ of = SelectObject(mem, g_fontSmall);
                TextOutW(mem, 10, 10, zbuf, static_cast<int>(wcslen(zbuf)));
                SelectObject(mem, of);
            }

            BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
            SelectObject(mem, oldB);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// --- KAYDIRILABILIR SOL PANEL ---
void scroll_sidebar_to(int new_y) {
    RECT rc; GetClientRect(g_app.sidebar, &rc);
    int max_scroll = std::max(0, g_app.sidebar_content_h - static_cast<int>(rc.bottom));
    new_y = std::clamp(new_y, 0, max_scroll);
    int dy = g_app.scroll_y - new_y;
    if (dy == 0) return;
    g_app.scroll_y = new_y;

    for (HWND c : g_app.sidebar_children) {
        RECT cr; GetWindowRect(c, &cr);
        POINT pt{ cr.left, cr.top };
        ScreenToClient(g_app.sidebar, &pt);
        SetWindowPos(c, nullptr, pt.x, pt.y + dy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    InvalidateRect(g_app.sidebar, nullptr, TRUE);
}

LRESULT CALLBACK SidebarProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            scroll_sidebar_to(g_app.scroll_y - (delta / 2));
            return 0;
        }
        case WM_COMMAND:
            return SendMessageW(g_app.hwnd, msg, wp, lp);
        case WM_CTLCOLORSTATIC:
            SetTextColor(reinterpret_cast<HDC>(wp), Theme::TEXT_MUTED);
            SetBkColor(reinterpret_cast<HDC>(wp), Theme::BG_PANEL);
            return reinterpret_cast<LRESULT>(g_brPanel);
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            SetTextColor(reinterpret_cast<HDC>(wp), Theme::TEXT_MAIN);
            SetBkColor(reinterpret_cast<HDC>(wp), Theme::BG_CTRL);
            return reinterpret_cast<LRESULT>(g_brCtrl);
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (dis->CtlType == ODT_COMBOBOX) {
                bool sel = (dis->itemState & ODS_SELECTED) != 0;
                HBRUSH bg = CreateSolidBrush(sel ? Theme::BG_ACTIVE : Theme::BG_CTRL);
                FillRect(dis->hDC, &dis->rcItem, bg);
                DeleteObject(bg);
                if (dis->itemID != static_cast<UINT>(-1)) {
                    wchar_t txt[128] = {};
                    SendMessageW(dis->hwndItem, CB_GETLBTEXT, dis->itemID, reinterpret_cast<LPARAM>(txt));
                    SetBkMode(dis->hDC, TRANSPARENT);
                    SetTextColor(dis->hDC, Theme::TEXT_MAIN);
                    RECT tr = dis->rcItem; tr.left += 6;
                    DrawTextW(dis->hDC, txt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                }
                return TRUE;
            }
            break;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_brPanel);

            // Ince sag sinir cizgisi
            HPEN pen = CreatePen(PS_SOLID, 1, Theme::BORDER);
            HGDIOBJ op = SelectObject(hdc, pen);
            MoveToEx(hdc, rc.right - 1, 0, nullptr);
            LineTo(hdc, rc.right - 1, rc.bottom);
            SelectObject(hdc, op);
            DeleteObject(pen);

            // Minimal kaydirma gostergesi
            if (g_app.sidebar_content_h > rc.bottom) {
                int bar_h = std::max(28, static_cast<int>(rc.bottom * rc.bottom / g_app.sidebar_content_h));
                int max_s = g_app.sidebar_content_h - rc.bottom;
                int bar_y = (rc.bottom - bar_h) * g_app.scroll_y / std::max(1, max_s);
                RECT sb{ rc.right - 5, bar_y, rc.right - 1, bar_y + bar_h };
                HBRUSH sbr = CreateSolidBrush(RGB(75, 75, 86));
                FillRect(hdc, &sb, sbr);
                DeleteObject(sbr);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// --- KONTROL OLUSTURMA YARDIMCILARI ---
HWND add_btn(HWND parent, int id, const wchar_t* txt, int x, int y, int w, int h, bool primary = false, bool danger = false, bool track_sb = true) {
    HWND cw = CreateWindowExW(0, L"FlatBtn", L"", WS_CHILD | WS_VISIBLE, x, y, w, h, parent, reinterpret_cast<HMENU>(static_cast<intptr_t>(id)), nullptr, nullptr);
    auto* d = new FlatBtnData{ id, txt, primary, danger, false, true, false };
    SetWindowLongPtrW(cw, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
    if (track_sb) g_app.sidebar_children.push_back(cw);
    return cw;
}

HWND add_toggle(HWND parent, int id, const wchar_t* txt, int x, int y, int w, bool init) {
    HWND cw = CreateWindowExW(0, L"FlatToggle", L"", WS_CHILD | WS_VISIBLE, x, y, w, 22, parent, reinterpret_cast<HMENU>(static_cast<intptr_t>(id)), nullptr, nullptr);
    auto* d = new FlatToggleData{ id, txt, init, false };
    SetWindowLongPtrW(cw, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
    g_app.sidebar_children.push_back(cw);
    return cw;
}

HWND add_slider(HWND parent, int id, const wchar_t* lbl, const wchar_t* suf, int x, int y, int w, float mn, float mx, float stp, float val, int dec) {
    HWND cw = CreateWindowExW(0, L"FlatSlider", L"", WS_CHILD | WS_VISIBLE, x, y, w, 34, parent, reinterpret_cast<HMENU>(static_cast<intptr_t>(id)), nullptr, nullptr);
    auto* d = new FlatSliderData{ id, lbl, suf, mn, mx, stp, val, dec, false };
    SetWindowLongPtrW(cw, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
    g_app.sidebar_children.push_back(cw);
    return cw;
}

HWND add_label(HWND parent, const wchar_t* txt, int x, int y, int w, int h, HFONT f = nullptr) {
    HWND cw = CreateWindowExW(0, L"STATIC", txt, WS_CHILD | WS_VISIBLE, x, y, w, h, parent, nullptr, nullptr, nullptr);
    SendMessageW(cw, WM_SETFONT, reinterpret_cast<WPARAM>(f ? f : g_fontBold), TRUE);
    g_app.sidebar_children.push_back(cw);
    return cw;
}

void build_sidebar(HWND sb) {
    int y = 14;
    const int X = 14;
    const int W = 316;

    add_label(sb, L"HYPER-UPSCALER // C++17 MULTI-THREAD", X, y, W, 20, g_fontBold); y += 22;
    g_app.lbl_src = add_label(sb, L"Gorsel bekleniyor...", X, y, W, 18, g_fontSmall); y += 26;

    // 1. KAYNAK & ARACLAR
    add_label(sb, L"1. KAYNAK & ISLEMLER", X, y, W, 18, g_fontBold); y += 22;
    add_btn(sb, ID_BTN_OPEN,  L"Gorsel Sec", X, y, 102, 26);
    add_btn(sb, ID_BTN_BATCH, L"Toplu Islem", X + 107, y, 102, 26);
    add_btn(sb, ID_BTN_PASTE, L"Yapistir", X + 214, y, 102, 26); y += 31;

    add_btn(sb, ID_BTN_ROT90, L"90 Dondur", X, y, 102, 24);
    add_btn(sb, ID_BTN_FLIPH, L"Yatay Ayna", X + 107, y, 102, 24);
    add_btn(sb, ID_BTN_FLIPV, L"Dikey Ayna", X + 214, y, 102, 24); y += 29;

    add_btn(sb, ID_BTN_INI_LOAD, L"Profil Yukle (.ini)", X, y, 155, 24);
    add_btn(sb, ID_BTN_INI_SAVE, L"Profil Kaydet (.ini)", X + 161, y, 155, 24); y += 36;

    // 2. HIZLI PROFILLER
    add_label(sb, L"2. HIZLI PROFILLER", X, y, W, 18, g_fontBold); y += 22;
    add_btn(sb, ID_PRE_PHOTO, L"Fotograf", X, y, 102, 24);
    add_btn(sb, ID_PRE_ULTRA, L"Ultra Detay", X + 107, y, 102, 24);
    add_btn(sb, ID_PRE_ANIME, L"Anime", X + 214, y, 102, 24); y += 29;
    add_btn(sb, ID_PRE_PIXEL, L"Pixel Art", X, y, 155, 24);
    add_btn(sb, ID_PRE_SPEED, L"Hiz Canavari", X + 161, y, 155, 24); y += 36;

    // 3. BOYUT & CARPAN
    add_label(sb, L"3. BOYUT & CARPAN", X, y, W, 18, g_fontBold); y += 22;
    add_btn(sb, ID_BTN_MODE_MUL, L"Carpan (x)", X, y, 155, 24);
    add_btn(sb, ID_BTN_MODE_PX,  L"Ozel Piksel (WxH)", X + 161, y, 155, 24); y += 30;
    set_btn_active(ID_BTN_MODE_MUL, true);

    add_toggle(sb, ID_TGL_EXTREME, L"Abarti Kilidini Ac (32x / 32768px)", X, y, W, false); y += 26;
    add_slider(sb, ID_SLD_MUL, L"Carpan", L"x", X, y, W, 1.0f, 16.0f, 0.5f, 4.0f, 1); y += 38;

    add_btn(sb, ID_MUL_2X,  L"2x",  X, y, 75, 22);
    add_btn(sb, ID_MUL_4X,  L"4x",  X + 80, y, 75, 22);
    add_btn(sb, ID_MUL_8X,  L"8x",  X + 160, y, 75, 22);
    add_btn(sb, ID_MUL_16X, L"16x", X + 240, y, 76, 22); y += 30;

    add_toggle(sb, ID_TGL_ASPECT, L"En-Boy Oranini Koru", X, y, W, true); y += 26;
    add_label(sb, L"W:", X, y + 3, 22, 20, g_fontSmall);
    g_app.edit_w = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"3840", WS_CHILD | WS_VISIBLE | ES_NUMBER, X + 24, y, 120, 22, sb, reinterpret_cast<HMENU>(ID_EDIT_W), nullptr, nullptr);
    SendMessageW(g_app.edit_w, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontMono), TRUE);
    g_app.sidebar_children.push_back(g_app.edit_w);

    add_label(sb, L"H:", X + 158, y + 3, 22, 20, g_fontSmall);
    g_app.edit_h = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"2160", WS_CHILD | WS_VISIBLE | ES_NUMBER, X + 182, y, 134, 22, sb, reinterpret_cast<HMENU>(ID_EDIT_H), nullptr, nullptr);
    SendMessageW(g_app.edit_h, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontMono), TRUE);
    g_app.sidebar_children.push_back(g_app.edit_h);
    y += 30;

    g_app.lbl_ram = add_label(sb, L"Kaynak: -\nHedef:  -\nTahmini RAM: -", X, y, W, 52, g_fontMono); y += 60;

    // 4. MOTOR & ALGORITMA
    add_label(sb, L"4. MOTOR & ALGORITMA", X, y, W, 18, g_fontBold); y += 22;
    g_app.cmb_alg = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
                                    X, y, W, 240, sb, reinterpret_cast<HMENU>(ID_CMB_ALG), nullptr, nullptr);
    SendMessageW(g_app.cmb_alg, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontUI), TRUE);
    for (int i = 0; i < ALGORITHM_COUNT; ++i)
        SendMessageW(g_app.cmb_alg, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(algorithm_name(static_cast<Algorithm>(i))));
    SendMessageW(g_app.cmb_alg, CB_SETCURSEL, static_cast<int>(g_app.cfg.algorithm), 0);
    g_app.sidebar_children.push_back(g_app.cmb_alg);
    y += 32;

    add_slider(sb, ID_SLD_LOBES, L"Lanczos / Blackman Lob", L"", X, y, W, 2.0f, 6.0f, 1.0f, 3.0f, 0); y += 36;
    add_slider(sb, ID_SLD_MB, L"Mitchell B (Yumusaklik)", L"", X, y, W, 0.0f, 1.0f, 0.05f, 0.33f, 2); y += 36;
    add_slider(sb, ID_SLD_MC, L"Mitchell C (Keskinlik)", L"", X, y, W, 0.0f, 1.0f, 0.05f, 0.33f, 2); y += 36;
    add_slider(sb, ID_SLD_AR, L"Anti-Ringing Bastirma", L"", X, y, W, 0.0f, 1.0f, 0.05f, 0.25f, 2); y += 38;

    add_toggle(sb, ID_TGL_LIN,    L"Linear-Light Isleme (Dogru Gama)", X, y, W, true); y += 24;
    add_toggle(sb, ID_TGL_PREMUL, L"Premultiplied Alpha (Temiz PNG)", X, y, W, true); y += 24;
    add_toggle(sb, ID_TGL_ITER,   L"Kademeli Buyutme (2x Multi-Pass)", X, y, W, true); y += 26;
    add_slider(sb, ID_SLD_INTER_CAS, L"Ara Adim CAS", L"", X, y, W, 0.0f, 1.0f, 0.05f, 0.25f, 2); y += 36;
    add_slider(sb, ID_SLD_THREADS, L"CPU Thread (0 = Tumu)", L"", X, y, W, 0.0f, static_cast<float>(g_app.max_threads), 1.0f, 0.0f, 0); y += 44;

    // 5. ON TEMIZLIK & LENS
    add_label(sb, L"5. ON TEMIZLIK & LENS", X, y, W, 18, g_fontBold); y += 22;
    add_toggle(sb, ID_TGL_MEDIAN, L"3x3 Medyan (Hot Pixel Temizle)", X, y, W, false); y += 26;
    add_slider(sb, ID_SLD_DENOISE, L"Bilateral Gurultu Temizleme", L"", X, y, W, 0.0f, 1.0f, 0.05f, 0.0f, 2); y += 36;
    add_slider(sb, ID_SLD_CA, L"Kromatik Aberasyon (CA) Kayma", L"px", X, y, W, -3.0f, 3.0f, 0.1f, 0.0f, 1); y += 44;

    // 6. KESKINLESTIRME & RENK
    add_label(sb, L"6. KESKINLESTIRME & TONLAMA", X, y, W, 18, g_fontBold); y += 22;
    add_toggle(sb, ID_TGL_CAS, L"AMD FidelityFX CAS", X, y, W, true); y += 24;
    add_slider(sb, ID_SLD_CAS, L"CAS Guc (>1.0 Overdrive)", L"", X, y, W, 0.0f, 1.5f, 0.05f, 0.65f, 2); y += 38;

    add_toggle(sb, ID_TGL_USM, L"Unsharp Mask (USM)", X, y, W, false); y += 24;
    add_slider(sb, ID_SLD_USM_AMT, L"USM Siddet", L"", X, y, W, 0.0f, 3.0f, 0.1f, 0.8f, 1); y += 36;
    add_slider(sb, ID_SLD_USM_RAD, L"USM Yaricap", L"px", X, y, W, 1.0f, 8.0f, 1.0f, 2.0f, 0); y += 36;
    add_slider(sb, ID_SLD_USM_THR, L"USM Esik", L"", X, y, W, 0.0f, 50.0f, 1.0f, 4.0f, 0); y += 38;

    add_slider(sb, ID_SLD_CONTRAST, L"Kontrast", L"", X, y, W, -0.5f, 0.5f, 0.05f, 0.0f, 2); y += 36;
    add_slider(sb, ID_SLD_VIBRANCE, L"Vibrance (Canlilik)", L"", X, y, W, -1.0f, 1.0f, 0.05f, 0.0f, 2); y += 36;
    add_slider(sb, ID_SLD_GRAIN,    L"Film Grain (Mikro Doku)", L"", X, y, W, 0.0f, 0.25f, 0.01f, 0.0f, 2); y += 44;

    // 7. CIKTI FORMATI
    add_label(sb, L"7. CIKTI & KAYIT", X, y, W, 18, g_fontBold); y += 22;
    g_app.cmb_fmt = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
                                    X, y, W, 180, sb, reinterpret_cast<HMENU>(ID_CMB_FMT), nullptr, nullptr);
    SendMessageW(g_app.cmb_fmt, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontUI), TRUE);
    for (int i = 0; i < FORMAT_COUNT; ++i)
        SendMessageW(g_app.cmb_fmt, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(format_label(static_cast<OutputFormat>(i))));
    SendMessageW(g_app.cmb_fmt, CB_SETCURSEL, 0, 0);
    g_app.sidebar_children.push_back(g_app.cmb_fmt);
    y += 32;

    add_slider(sb, ID_SLD_JPGQ, L"JPEG Kalite", L"%", X, y, W, 50.0f, 100.0f, 1.0f, 95.0f, 0); y += 36;
    add_slider(sb, ID_SLD_PNGC, L"PNG Sikistirma (0=Hizli)", L"", X, y, W, 0.0f, 10.0f, 1.0f, 6.0f, 0); y += 38;
    add_toggle(sb, ID_TGL_AUTOSAVE, L"Islem Bitince Otomatik Kaydet", X, y, W, false); y += 36;

    g_app.sidebar_content_h = y + 20;
}

// --- DOSYA ACMA DIYALOGLARI ---
void open_single_file_dialog() {
    wchar_t buf[MAX_PATH] = {};
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = L"Gorseller\0*.png;*.jpg;*.jpeg;*.bmp;*.tga;*.psd;*.gif\0Tum Dosyalar\0*.*\0\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        Image im;
        if (load_image_unicode(buf, im)) set_source_image(std::move(im), buf);
        else MessageBoxW(g_app.hwnd, L"Gorsel acilamadi.", L"Hata", MB_ICONERROR);
    }
}

void open_batch_files_dialog() {
    std::vector<wchar_t> buf(32768, L'\0');
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = L"Gorseller\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0\0";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = static_cast<DWORD>(buf.size());
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (!GetOpenFileNameW(&ofn)) return;

    std::vector<std::wstring> files;
    const wchar_t* p = buf.data();
    std::wstring first = p;
    p += first.size() + 1;
    if (*p == L'\0') {
        files.push_back(first);
    } else {
        while (*p) {
            std::wstring name = p;
            files.push_back(first + L"\\" + name);
            p += name.size() + 1;
        }
    }
    start_batch_upscale(std::move(files));
}

// --- ANA PENCERE YERLESIMI & CIZIMI ---
void layout_main_window(HWND hwnd) {
    RECT rc; GetClientRect(hwnd, &rc);
    int W = rc.right, H = rc.bottom;
    const int SB_W = 350;
    const int TOP_H = 104;
    const int BOT_H = 58;

    SetWindowPos(g_app.sidebar, nullptr, 0, 0, SB_W, H, SWP_NOZORDER);
    SetWindowPos(g_app.canvas, nullptr, SB_W, TOP_H, std::max(100, W - SB_W), std::max(100, H - TOP_H - BOT_H), SWP_NOZORDER);
    scroll_sidebar_to(g_app.scroll_y);
    if (g_app.view_mode == ViewMode::Crop1To1) refresh_crop_patch();
    InvalidateRect(hwnd, nullptr, FALSE);
}

void draw_top_and_bottom_bars(HWND hwnd, HDC hdc) {
    RECT rc; GetClientRect(hwnd, &rc);
    const int SB_W = 350;
    const int W = rc.right;
    const int H = rc.bottom;

    // Ust Panel Arkaplan
    RECT top_rc{ SB_W, 0, W, 104 };
    FillRect(hdc, &top_rc, g_brPanel);

    // Ilerleme Cubugu (y=46..66)
    RECT pb{ SB_W + 12, 46, W - 12, 64 };
    HBRUSH br_bg = CreateSolidBrush(Theme::BG_ROOT);
    FillRect(hdc, &pb, br_bg);
    DeleteObject(br_bg);

    int pr = g_app.progress.load(std::memory_order_relaxed);
    if (pr > 0) {
        int fw = static_cast<int>((pb.right - pb.left) * std::clamp(pr, 0, 1000) / 1000);
        RECT pbf{ pb.left, pb.top, pb.left + fw, pb.bottom };
        HBRUSH br_f = CreateSolidBrush(g_app.is_running.load() ? Theme::ACCENT_WHT : Theme::ACCENT_OK);
        FillRect(hdc, &pbf, br_f);
        DeleteObject(br_f);
    }

    HPEN pen = CreatePen(PS_SOLID, 1, Theme::BORDER);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, pb.left, pb.top, pb.right, pb.bottom);
    MoveToEx(hdc, SB_W, 103, nullptr); LineTo(hdc, W, 103);

    // Durum Metni & Hiz Istatistigi
    std::wstring st;
    { std::lock_guard<std::mutex> lk(g_app.status_mtx); st = g_app.status_text; }
    if (!g_app.is_running.load() && g_app.last_sec > 0.0) {
        wchar_t sp[128];
        swprintf(sp, 128, L"  |  %.2f sn (%.1f MP/sn)", g_app.last_sec, g_app.last_mp_s);
        st += sp;
    }
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, (pr > 500) ? RGB(12, 12, 14) : Theme::TEXT_MAIN);
    HGDIOBJ of = SelectObject(hdc, g_fontSmall);
    RECT st_rc = pb; st_rc.left += 8;
    DrawTextW(hdc, st.c_str(), -1, &st_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    // Alt Bilgi & Canli Histogram Seridi
    RECT bot_rc{ SB_W, H - 58, W, H };
    FillRect(hdc, &bot_rc, g_brPanel);
    MoveToEx(hdc, SB_W, H - 58, nullptr); LineTo(hdc, W, H - 58);

    RECT info_rc{ SB_W + 14, H - 52, W - 280, H - 6 };
    SetTextColor(hdc, Theme::TEXT_MUTED);
    std::wstring foot = g_app.toast_text.empty() ? L"Kisayollar: Ctrl+O Ac | Ctrl+S Kaydet | Ctrl+V Yapistir | Space Baslat | Esc Iptal | 1-5 Gorunum" : g_app.toast_text;
    DrawTextW(hdc, foot.c_str(), -1, &info_rc, DT_LEFT | DT_VCENTER | DT_WORDBREAK);

    // Canli RGB + Luma Histogram (256px genislik)
    RECT hr{ W - 268, H - 50, W - 12, H - 8 };
    HBRUSH hbg = CreateSolidBrush(Theme::BG_ROOT);
    FillRect(hdc, &hr, hbg);
    DeleteObject(hbg);
    Rectangle(hdc, hr.left, hr.top, hr.right, hr.bottom);

    int hh = hr.bottom - hr.top - 2;
    uint32_t mv = std::max<uint32_t>(1, g_app.active_hist.max_val);
    HPEN pL = CreatePen(PS_SOLID, 1, RGB(190, 190, 200));
    HPEN pR = CreatePen(PS_SOLID, 1, RGB(180, 65, 65));
    HPEN pG = CreatePen(PS_SOLID, 1, RGB(65, 175, 95));
    HPEN pB = CreatePen(PS_SOLID, 1, RGB(65, 115, 200));

    for (int i = 0; i < 256; ++i) {
        int x = hr.left + i;
        auto draw_bar = [&](uint32_t val, HPEN p) {
            int bh = std::min(hh, static_cast<int>(static_cast<double>(val) * hh / mv));
            if (bh > 0) {
                SelectObject(hdc, p);
                MoveToEx(hdc, x, hr.bottom - 1, nullptr);
                LineTo(hdc, x, hr.bottom - 1 - bh);
            }
        };
        draw_bar(g_app.active_hist.b[i], pB);
        draw_bar(g_app.active_hist.g[i], pG);
        draw_bar(g_app.active_hist.r[i], pR);
        draw_bar(g_app.active_hist.luma[i], pL);
    }
    DeleteObject(pL); DeleteObject(pR); DeleteObject(pG); DeleteObject(pB);

    SelectObject(hdc, op); SelectObject(hdc, ob); SelectObject(hdc, of);
    DeleteObject(pen);
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            g_app.hwnd = hwnd;
            enable_dark_titlebar(hwnd);

            g_app.sidebar = CreateWindowExW(0, L"FlatSidebar", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 350, 700, hwnd, nullptr, nullptr, nullptr);
            g_app.canvas  = CreateWindowExW(0, L"PreviewCanvas", L"", WS_CHILD | WS_VISIBLE, 350, 104, 800, 500, hwnd, nullptr, nullptr, nullptr);
            build_sidebar(g_app.sidebar);

            // Ust Aksiyon Cubugu Butonlari
            int bx = 362;
            add_btn(hwnd, ID_ACT_START,    L"UPSCALE BASLAT", bx, 10, 145, 28, true, false, false); bx += 151;
            add_btn(hwnd, ID_ACT_CANCEL,   L"Iptal",          bx, 10, 68,  28, false, true, false); bx += 74;
            add_btn(hwnd, ID_ACT_SAVE,     L"Kaydet",         bx, 10, 82,  28, false, false, false); bx += 88;
            add_btn(hwnd, ID_ACT_COPY,     L"Kopyala",        bx, 10, 82,  28, false, false, false); bx += 88;
            add_btn(hwnd, ID_ACT_EXPLORER, L"Klasorde Goster",bx, 10, 118, 28, false, false, false);

            // Gorunum Sekmeleri
            int vx = 362;
            add_btn(hwnd, ID_VIEW_ORIG,  L"1. Orijinal",     vx, 71, 95, 24, false, false, false); vx += 100;
            add_btn(hwnd, ID_VIEW_OUT,   L"2. Upscaled",     vx, 71, 95, 24, false, false, false); vx += 100;
            add_btn(hwnd, ID_VIEW_SPLIT, L"3. Once / Sonra", vx, 71, 118, 24, false, false, false); vx += 123;
            add_btn(hwnd, ID_VIEW_CROP,  L"4. 1:1 Detay",    vx, 71, 102, 24, false, false, false); vx += 107;
            add_btn(hwnd, ID_VIEW_DIFF,  L"5. Fark Haritasi",vx, 71, 118, 24, false, false, false);

            update_view_buttons();
            layout_main_window(hwnd);
            return 0;
        }
        case WM_SIZE:
            layout_main_window(hwnd);
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize = { 960, 620 };
            return 0;
        }
        case WM_TIMER:
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_DROPFILES: {
            if (g_app.is_running.load()) { DragFinish(reinterpret_cast<HDROP>(wp)); return 0; }
            HDROP hd = reinterpret_cast<HDROP>(wp);
            UINT count = DragQueryFileW(hd, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::wstring> files;
            for (UINT i = 0; i < count; ++i) {
                wchar_t f[MAX_PATH];
                if (DragQueryFileW(hd, i, f, MAX_PATH)) files.push_back(f);
            }
            DragFinish(hd);
            if (files.size() == 1) {
                Image im;
                if (load_image_unicode(files[0], im)) set_source_image(std::move(im), files[0]);
            } else if (files.size() > 1) {
                start_batch_upscale(std::move(files));
            }
            return 0;
        }
        case WM_APP_DONE: {
            KillTimer(hwnd, 1);
            g_app.is_running.store(false);
            if (g_app.worker.joinable()) g_app.worker.join();
            {
                std::lock_guard<std::mutex> lk(g_app.result_mtx);
                if (!g_app.pending_out.empty()) {
                    g_app.out_img = std::move(g_app.pending_out);
                    g_app.out_thumb = std::move(g_app.pending_thumb);
                    g_app.out_bgra = to_bgra(g_app.out_thumb);
                    g_app.diff_thumb = make_diff_map(g_app.src_thumb, g_app.out_thumb);
                    g_app.diff_bgra = to_bgra(g_app.diff_thumb);
                    g_app.last_sec = g_app.pending_sec;
                    double mp = (static_cast<double>(g_app.out_img.w) * g_app.out_img.h) / 1e6;
                    g_app.last_mp_s = mp / std::max(0.001, g_app.last_sec);
                    g_app.view_mode = ViewMode::Split;
                    refresh_crop_patch();
                    refresh_active_histogram();

                    if (g_app.auto_save) {
                        std::wstring outp = build_default_save_path(g_app.src_path, g_app.out_img.w, g_app.out_img.h, g_app.out_fmt);
                        if (save_image_unicode(outp, g_app.out_img, g_app.out_fmt, g_app.jpeg_quality, g_app.png_comp)) {
                            g_app.last_saved_path = outp;
                            g_app.toast_text = L"Otomatik kaydedildi: " + outp;
                        }
                    }
                }
            }
            update_view_buttons();
            InvalidateRect(hwnd, nullptr, FALSE);
            InvalidateRect(g_app.canvas, nullptr, FALSE);
            return 0;
        }
        case WM_APP_BATCH_UPD: {
            KillTimer(hwnd, 1);
            g_app.is_running.store(false);
            if (g_app.worker.joinable()) g_app.worker.join();
            g_app.toast_text = L"Toplu islem bitti: " + std::to_wstring(wp) + L"/" + std::to_wstring(lp);
            update_view_buttons();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_APP_BTN: {
            int id = static_cast<int>(wp);
            switch (id) {
                case ID_BTN_OPEN: open_single_file_dialog(); break;
                case ID_BTN_BATCH: open_batch_files_dialog(); break;
                case ID_BTN_PASTE: {
                    Image im;
                    if (paste_from_clipboard(im)) set_source_image(std::move(im), L"Pano (Clipboard)");
                    else { g_app.toast_text = L"Panoda gecerli gorsel bulunamadi."; InvalidateRect(hwnd, nullptr, FALSE); }
                    break;
                }
                case ID_BTN_ROT90:
                    if (!g_app.src_img.empty() && !g_app.is_running.load()) set_source_image(rotate_90_cw(g_app.src_img), g_app.src_path);
                    break;
                case ID_BTN_FLIPH:
                    if (!g_app.src_img.empty() && !g_app.is_running.load()) set_source_image(flip_horizontal(g_app.src_img), g_app.src_path);
                    break;
                case ID_BTN_FLIPV:
                    if (!g_app.src_img.empty() && !g_app.is_running.load()) set_source_image(flip_vertical(g_app.src_img), g_app.src_path);
                    break;
                case ID_BTN_INI_SAVE: {
                    wchar_t f[MAX_PATH] = L"hyper_profil.ini";
                    OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = L"INI Profil\0*.ini\0\0"; ofn.lpstrFile = f; ofn.nMaxFile = MAX_PATH; ofn.lpstrDefExt = L"ini";
                    if (GetSaveFileNameW(&ofn)) {
                        save_config_ini(f, g_app.cfg, g_app.jpeg_quality, g_app.png_comp, static_cast<int>(g_app.out_fmt), g_app.multiplier);
                        g_app.toast_text = L"Profil kaydedildi."; InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    break;
                }
                case ID_BTN_INI_LOAD: {
                    wchar_t f[MAX_PATH] = {};
                    OPENFILENAMEW ofn{}; ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = L"INI Profil\0*.ini\0\0"; ofn.lpstrFile = f; ofn.nMaxFile = MAX_PATH; ofn.Flags = OFN_FILEMUSTEXIST;
                    if (GetOpenFileNameW(&ofn)) {
                        int fmt_i = 0;
                        if (load_config_ini(f, g_app.cfg, g_app.jpeg_quality, g_app.png_comp, fmt_i, g_app.multiplier)) {
                            g_app.out_fmt = static_cast<OutputFormat>(fmt_i);
                            sync_ui_from_config();
                            g_app.toast_text = L"Profil yuklendi."; InvalidateRect(hwnd, nullptr, FALSE);
                        }
                    }
                    break;
                }
                case ID_PRE_PHOTO: case ID_PRE_ULTRA: case ID_PRE_ANIME: case ID_PRE_PIXEL: case ID_PRE_SPEED:
                    apply_preset(id); break;
                case ID_BTN_MODE_MUL:
                    g_app.mode_custom_px = false;
                    set_btn_active(ID_BTN_MODE_MUL, true); set_btn_active(ID_BTN_MODE_PX, false);
                    update_ram_info(); break;
                case ID_BTN_MODE_PX:
                    g_app.mode_custom_px = true;
                    set_btn_active(ID_BTN_MODE_MUL, false); set_btn_active(ID_BTN_MODE_PX, true);
                    update_ram_info(); break;
                case ID_MUL_2X:  g_app.multiplier = 2.0f;  set_slider_val(ID_SLD_MUL, 2.0f);  update_ram_info(); break;
                case ID_MUL_4X:  g_app.multiplier = 4.0f;  set_slider_val(ID_SLD_MUL, 4.0f);  update_ram_info(); break;
                case ID_MUL_8X:  g_app.multiplier = 8.0f;  set_slider_val(ID_SLD_MUL, 8.0f);  update_ram_info(); break;
                case ID_MUL_16X: g_app.multiplier = 16.0f; set_slider_val(ID_SLD_MUL, 16.0f); update_ram_info(); break;
                case ID_ACT_START:  start_single_upscale(); break;
                case ID_ACT_CANCEL: g_app.cancel_flag.store(true); break;
                case ID_ACT_SAVE:   save_output_dialog(); break;
                case ID_ACT_COPY:
                    if (copy_to_clipboard(g_app.out_img)) {
                        g_app.toast_text = L"Sonuc panoya kopyalandi (Ctrl+V ile yapistirabilirsin).";
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    break;
                case ID_ACT_EXPLORER:
                    if (!g_app.last_saved_path.empty()) {
                        std::wstring arg = L"/select,\"" + g_app.last_saved_path + L"\"";
                        ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
                    }
                    break;
                case ID_VIEW_ORIG:  g_app.view_mode = ViewMode::Original; update_view_buttons(); refresh_active_histogram(); InvalidateRect(g_app.canvas, nullptr, FALSE); break;
                case ID_VIEW_OUT:   g_app.view_mode = ViewMode::Upscaled; update_view_buttons(); refresh_active_histogram(); InvalidateRect(g_app.canvas, nullptr, FALSE); break;
                case ID_VIEW_SPLIT: g_app.view_mode = ViewMode::Split;    update_view_buttons(); refresh_active_histogram(); InvalidateRect(g_app.canvas, nullptr, FALSE); break;
                case ID_VIEW_CROP:  g_app.view_mode = ViewMode::Crop1To1; refresh_crop_patch(); update_view_buttons(); InvalidateRect(g_app.canvas, nullptr, FALSE); break;
                case ID_VIEW_DIFF:  g_app.view_mode = ViewMode::DiffMap;  update_view_buttons(); InvalidateRect(g_app.canvas, nullptr, FALSE); break;
            }
            return 0;
        }
        case WM_APP_TOGGLE: {
            int id = static_cast<int>(wp);
            bool v = lp != 0;
            switch (id) {
                case ID_TGL_EXTREME: g_app.unlock_extreme = v; set_slider_val(ID_SLD_MUL, g_app.multiplier, v ? 32.0f : 16.0f); update_ram_info(); break;
                case ID_TGL_ASPECT:   g_app.keep_aspect = v; break;
                case ID_TGL_LIN:      g_app.cfg.linear_light = v; break;
                case ID_TGL_PREMUL:   g_app.cfg.premultiply_alpha = v; break;
                case ID_TGL_ITER:     g_app.cfg.iterative_passes = v; break;
                case ID_TGL_MEDIAN:   g_app.cfg.median_denoise = v; break;
                case ID_TGL_CAS:      g_app.cfg.cas_enabled = v; break;
                case ID_TGL_USM:      g_app.cfg.usm_enabled = v; break;
                case ID_TGL_AUTOSAVE: g_app.auto_save = v; break;
            }
            return 0;
        }
        case WM_APP_SLIDER: {
            int id = static_cast<int>(wp);
            float v = reinterpret_cast<FlatSliderData*>(lp)->val;
            switch (id) {
                case ID_SLD_MUL:       g_app.multiplier = v; update_ram_info(); break;
                case ID_SLD_LOBES:     g_app.cfg.lanczos_lobes = static_cast<int>(v); break;
                case ID_SLD_MB:        g_app.cfg.mitchell_b = v; break;
                case ID_SLD_MC:        g_app.cfg.mitchell_c = v; break;
                case ID_SLD_AR:        g_app.cfg.anti_ringing = v; break;
                case ID_SLD_INTER_CAS: g_app.cfg.inter_pass_cas = v; break;
                case ID_SLD_THREADS:   g_app.cfg.threads = static_cast<int>(v); break;
                case ID_SLD_DENOISE:   g_app.cfg.pre_denoise = v; break;
                case ID_SLD_CA:        g_app.cfg.ca_shift = v; break;
                case ID_SLD_CAS:       g_app.cfg.cas_strength = v; break;
                case ID_SLD_USM_AMT:   g_app.cfg.usm_amount = v; break;
                case ID_SLD_USM_RAD:   g_app.cfg.usm_radius = static_cast<int>(v); break;
                case ID_SLD_USM_THR:   g_app.cfg.usm_threshold = static_cast<int>(v); break;
                case ID_SLD_CONTRAST:  g_app.cfg.contrast = v; break;
                case ID_SLD_VIBRANCE:  g_app.cfg.vibrance = v; break;
                case ID_SLD_GRAIN:     g_app.cfg.film_grain = v; break;
                case ID_SLD_JPGQ:      g_app.jpeg_quality = static_cast<int>(v); break;
                case ID_SLD_PNGC:      g_app.png_comp = static_cast<int>(v); break;
            }
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp), code = HIWORD(wp);
            if (id == ID_CMB_ALG && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(g_app.cmb_alg, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < ALGORITHM_COUNT) g_app.cfg.algorithm = static_cast<Algorithm>(sel);
            } else if (id == ID_CMB_FMT && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(g_app.cmb_fmt, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < FORMAT_COUNT) g_app.out_fmt = static_cast<OutputFormat>(sel);
            } else if ((id == ID_EDIT_W || id == ID_EDIT_H) && code == EN_CHANGE && !g_app.updating_edits) {
                wchar_t buf[32];
                GetWindowTextW(id == ID_EDIT_W ? g_app.edit_w : g_app.edit_h, buf, 32);
                int val = std::max(1, _wtoi(buf));
                float asp = g_app.src_img.empty() ? (16.0f / 9.0f) : (static_cast<float>(g_app.src_img.w) / std::max(1, g_app.src_img.h));
                g_app.updating_edits = true;
                if (id == ID_EDIT_W) {
                    g_app.custom_w = val;
                    if (g_app.keep_aspect) {
                        g_app.custom_h = std::max(1, static_cast<int>(std::round(val / asp)));
                        SetWindowTextW(g_app.edit_h, std::to_wstring(g_app.custom_h).c_str());
                    }
                } else {
                    g_app.custom_h = val;
                    if (g_app.keep_aspect) {
                        g_app.custom_w = std::max(1, static_cast<int>(std::round(val * asp)));
                        SetWindowTextW(g_app.edit_w, std::to_wstring(g_app.custom_w).c_str());
                    }
                }
                g_app.updating_edits = false;
                update_ram_info();
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            draw_top_and_bottom_bars(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CLOSE:
            g_app.cancel_flag.store(true);
            if (g_app.worker.joinable()) g_app.worker.join();
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow) {
    SetProcessDPIAware();
    g_app.max_threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));

    g_fontUI    = CreateFontW(-13, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontBold  = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontSmall = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fontMono  = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");

    g_brRoot  = CreateSolidBrush(Theme::BG_ROOT);
    g_brPanel = CreateSolidBrush(Theme::BG_PANEL);
    g_brCtrl  = CreateSolidBrush(Theme::BG_CTRL);

    auto reg = [&](const wchar_t* cls, WNDPROC proc, HBRUSH br = nullptr) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = proc;
        wc.hInstance = hInst;
        wc.lpszClassName = cls;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = br;
        RegisterClassW(&wc);
    };

    reg(L"FlatBtn",       FlatBtnProc);
    reg(L"FlatToggle",    FlatToggleProc);
    reg(L"FlatSlider",    FlatSliderProc);
    reg(L"FlatSidebar",   SidebarProc, g_brPanel);
    reg(L"PreviewCanvas", CanvasProc,  g_brRoot);
    reg(L"HyperMainCls",  MainWndProc, g_brRoot);

    HWND hwnd = CreateWindowExW(
        WS_EX_ACCEPTFILES, L"HyperMainCls", L"HYPER-UPSCALER // Native C++17 Engine",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        nullptr, nullptr, hInst, nullptr
    );
    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        // Global klavye kisayollari
        if (msg.message == WM_KEYDOWN) {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            HWND foc = GetFocus();
            bool in_edit = (foc == g_app.edit_w || foc == g_app.edit_h);
            if (ctrl && msg.wParam == 'O') { SendMessageW(hwnd, WM_APP_BTN, ID_BTN_OPEN, 0); continue; }
            if (ctrl && msg.wParam == 'S') { SendMessageW(hwnd, WM_APP_BTN, ID_ACT_SAVE, 0); continue; }
            if (ctrl && msg.wParam == 'V' && !in_edit) { SendMessageW(hwnd, WM_APP_BTN, ID_BTN_PASTE, 0); continue; }
            if (ctrl && msg.wParam == 'C' && !in_edit) { SendMessageW(hwnd, WM_APP_BTN, ID_ACT_COPY, 0); continue; }
            if (msg.wParam == VK_ESCAPE && g_app.is_running.load()) { g_app.cancel_flag.store(true); continue; }
            if (!in_edit && !ctrl) {
                if (msg.wParam == VK_SPACE) { SendMessageW(hwnd, WM_APP_BTN, ID_ACT_START, 0); continue; }
                if (msg.wParam == '1') { SendMessageW(hwnd, WM_APP_BTN, ID_VIEW_ORIG, 0); continue; }
                if (msg.wParam == '2' && !g_app.out_img.empty()) { SendMessageW(hwnd, WM_APP_BTN, ID_VIEW_OUT, 0); continue; }
                if (msg.wParam == '3' && !g_app.out_img.empty()) { SendMessageW(hwnd, WM_APP_BTN, ID_VIEW_SPLIT, 0); continue; }
                if (msg.wParam == '4' && !g_app.out_img.empty()) { SendMessageW(hwnd, WM_APP_BTN, ID_VIEW_CROP, 0); continue; }
                if (msg.wParam == '5' && !g_app.out_img.empty()) { SendMessageW(hwnd, WM_APP_BTN, ID_VIEW_DIFF, 0); continue; }
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    DeleteObject(g_fontUI); DeleteObject(g_fontBold); DeleteObject(g_fontSmall); DeleteObject(g_fontMono);
    DeleteObject(g_brRoot); DeleteObject(g_brPanel); DeleteObject(g_brCtrl);
    return 0;
}