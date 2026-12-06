/*
 * kupfer_gui.cpp - 60 FPS Direct2D + DirectWrite Hardware UI Implementation for AFB16 KUPFER
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "kupfer_gui.h"
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

extern HINSTANCE g_kupferModuleInstance;

struct KupferEditorGui::D2DContext {
    ID2D1Factory          *factory      = nullptr;
    IDWriteFactory        *dwrite       = nullptr;
    ID2D1HwndRenderTarget *rt           = nullptr;
    ID2D1SolidColorBrush  *brush        = nullptr;
    IDWriteTextFormat     *fontTitle    = nullptr;
    IDWriteTextFormat     *fontSub      = nullptr;
    IDWriteTextFormat     *fontBanner   = nullptr;
    IDWriteTextFormat     *fontLabel    = nullptr;
    IDWriteTextFormat     *fontTiny     = nullptr;

    ~D2DContext() {
        if (brush)      brush->Release();
        if (rt)         rt->Release();
        if (fontTitle)  fontTitle->Release();
        if (fontSub)    fontSub->Release();
        if (fontBanner) fontBanner->Release();
        if (fontLabel)  fontLabel->Release();
        if (fontTiny)   fontTiny->Release();
        if (dwrite)     dwrite->Release();
        if (factory)    factory->Release();
    }
};

static D2D1_COLOR_F rgba(uint32_t hex, float a = 1.0f)
{
    return D2D1::ColorF(
        ((hex >> 16) & 0xFF) / 255.0f,
        ((hex >>  8) & 0xFF) / 255.0f,
        ((hex >>  0) & 0xFF) / 255.0f,
        a
    );
}

static D2D1_RECT_F toD2D(const RECT &r)
{
    return D2D1::RectF((float)r.left, (float)r.top, (float)r.right, (float)r.bottom);
}

static bool ptIn(const RECT &r, int x, int y)
{
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

static void drawWideText(
    ID2D1RenderTarget *rt,
    IDWriteTextFormat *fmt,
    ID2D1SolidColorBrush *br,
    const char *utf8,
    const D2D1_RECT_F &rc,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_CENTER)
{
    if (!rt || !fmt || !br || !utf8) return;
    WCHAR wbuf[256];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 255);
    if (n <= 1) return;
    fmt->SetTextAlignment(align);
    rt->DrawText(wbuf, (UINT32)(n - 1), fmt, rc, br, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

/* ============================================================================
 * Construction & Layout Geometry (`1180 x 740`)
 * ============================================================================ */

KupferEditorGui::KupferEditorGui(KupferDspEngine *engine, ParamChangeCallback hostNotify)
    : m_engine(engine), m_hostNotify(hostNotify)
{
    m_d2d = new D2DContext();
    snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "READY  //  16 ANALOG FILTERS + GRANULAR + FM");
    buildLayout();
}

KupferEditorGui::~KupferEditorGui()
{
    close();
    delete m_d2d;
    m_d2d = nullptr;
}

void KupferEditorGui::buildLayout()
{
    m_knobs.clear();

    /* Top bar controls */
    m_presetPrevRect = { 430, 12, 456, 36 };
    m_presetNameRect = { 458, 12, 730, 36 };
    m_presetNextRect = { 732, 12, 758, 36 };
    m_hwBadgeRect    = { 772, 12, 952, 36 };
    m_lockBadgeRect  = { 958, 12, 1044, 36 };

    /* Left Spectrum / Granular / Scope Analyzer */
    m_spectrumRect   = { 16, 74, 700, 326 };

    /* Right Engine Mode Tabs (2 rows of 4 above the 20x18 Pin Matrix) */
    for (int m = 0; m < ENGINE_MODE_COUNT; ++m) {
        int col = m & 3;
        int row = m >> 2;
        int x0  = 712 + col * 114;
        int y0  = 74  + row * 26;
        m_modeTabRects[m] = { x0, y0, x0 + 110, y0 + 23 };
    }

    /* Right 20x18 Pin Matrix Grid */
    m_matrixGridRect = { 746, 146, 1160, 566 };

    /* Middle Left Knob Rows (3 rows of 7 precision knobs: y = 338..568) */
    struct KnobSpec { int id; const char *lbl; float defVal; };
    static const KnobSpec s_row1[7] = {
        { PARAM_MASTER_CUTOFF,    "CUTOFF",     0.48f },
        { PARAM_SPREAD_INTERVAL,  "SPREAD",     0.50f },
        { PARAM_MASTER_RESONANCE, "RESONANCE",  0.75f },
        { PARAM_MASTER_DRIVE,     "VCA DRIVE",  0.25f },
        { PARAM_FILTER_SLOPE,     "24/12 SLOPE",0.00f },
        { PARAM_CUTOFF_GLIDE,     "CV GLIDE",   0.18f },
        { PARAM_SVF_MORPH,        "SVF MORPH",  0.00f }
    };
    static const KnobSpec s_row2[7] = {
        { PARAM_GRAIN_DENSITY,    "GR DENSITY", 0.45f },
        { PARAM_GRAIN_SIZE,       "GR SIZE",    0.35f },
        { PARAM_GRAIN_PITCH,      "GR PITCH",   0.50f },
        { PARAM_GRAIN_POSITION,   "GR SCRUB",   0.50f },
        { PARAM_GRAIN_SPRAY,      "GR SPRAY",   0.35f },
        { PARAM_FM_AMOUNT,        "FM DEPTH",   0.15f },
        { PARAM_FM_RATIO,         "FM RATIO",   0.38f }
    };
    static const KnobSpec s_row3[7] = {
        { PARAM_FM_FEEDBACK,      "FEEDBACK",   0.50f },
        { PARAM_KEYTRACK_AMOUNT,  "KEYTRACK",   1.00f },
        { PARAM_ENV_DECAY,        "ENV DECAY",  0.45f },
        { PARAM_ENV_AMOUNT,       "ENV->CUT",   0.65f },
        { PARAM_MOD_LFO_RATE,     "SWIRL HZ",   0.20f },
        { PARAM_MOD_LFO_DEPTH,    "SWIRL MOD",  0.22f },
        { PARAM_DRY_WET,          "DRY / WET",  0.90f }
    };

    auto addRow = [&](const KnobSpec *row, int count, int yTop) {
        for (int k = 0; k < count; ++k) {
            int x0 = 22 + k * 78;
            KnobWidget kw;
            kw.paramId     = row[k].id;
            kw.bounds      = { x0, yTop, x0 + 70, yTop + 70 };
            kw.shortLabel  = row[k].lbl;
            kw.defaultNorm = row[k].defVal;
            m_knobs.push_back(kw);
        }
    };
    addRow(s_row1, 7, 344);
    addRow(s_row2, 7, 420);
    addRow(s_row3, 7, 496);

    /* Right column of the knob bay (x = 574..700): Scale, Freeze, Exciter, Width, Out Gain */
    m_scaleBtnRect   = { 574, 346, 700, 376 };
    m_freezeBtnRect  = { 574, 382, 700, 412 };
    m_exciterBtnRect = { 574, 418, 700, 448 };

    m_knobs.push_back({ PARAM_EXCITER_LEVEL, { 574, 454, 634, 514 }, "EXC LVL",  0.45f });
    m_knobs.push_back({ PARAM_ROOT_NOTE,     { 640, 454, 700, 514 }, "ROOT KEY", 0.00f });
    m_knobs.push_back({ PARAM_STEREO_WIDTH,  { 574, 516, 634, 574 }, "WIDTH",    0.85f });
    m_knobs.push_back({ PARAM_OUTPUT_GAIN,   { 640, 516, 700, 574 }, "OUT GAIN", 0.67f });

    /* Bottom 16 Individual Analog Channel Strips (y = 578..696) */
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        int x0 = 16 + ch * 72;
        m_channelRects[ch] = { x0, 580, x0 + 68, 696 };
    }

    /* Bottom Playable 2-Octave Chromatic Ribbon Keyboard (y = 702..734) */
    m_keyboardRect = { 16, 702, 1164, 734 };
}

/* ============================================================================
 * Win32 Child Window Creation & Lifecycle
 * ============================================================================ */

bool KupferEditorGui::open(HWND parentHwnd)
{
    close();

    static bool s_classRegistered = false;
    const wchar_t *clsName = L"WaldorfAFB16KupferEditorWnd";
    HINSTANCE hInst = g_kupferModuleInstance ? g_kupferModuleInstance : GetModuleHandleW(NULL);

    if (!s_classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize        = sizeof(wc);
        wc.style         = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
        wc.lpfnWndProc   = KupferEditorGui::WndProcStatic;
        wc.hInstance     = hInst;
        wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
        wc.lpszClassName = clsName;
        if (RegisterClassExW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
            s_classRegistered = true;
        }
    }

    DWORD style = parentHwnd ? (WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN)
                             : (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE);
    RECT wr = { 0, 0, KUPFER_UI_WIDTH, KUPFER_UI_HEIGHT };
    if (!parentHwnd) {
        AdjustWindowRect(&wr, style, FALSE);
    }

    m_hwnd = CreateWindowExW(
        0,
        clsName,
        L"Waldorf AFB16 KUPFER — 16-Channel Analog Matrix, Resonator, Granular & FM",
        style,
        parentHwnd ? 0 : CW_USEDEFAULT,
        parentHwnd ? 0 : CW_USEDEFAULT,
        wr.right - wr.left,
        wr.bottom - wr.top,
        parentHwnd,
        NULL,
        hInst,
        this
    );
    if (!m_hwnd) return false;

    m_timerId = SetTimer(m_hwnd, 1, 16, NULL); /* ~60 FPS UI refresh */
    return true;
}

void KupferEditorGui::close()
{
    if (m_activeMouseNote >= 0 && m_engine) {
        m_engine->noteOff(m_activeMouseNote);
        m_activeMouseNote = -1;
    }
    if (m_hwnd) {
        if (m_timerId) {
            KillTimer(m_hwnd, m_timerId);
            m_timerId = 0;
        }
        discardD2DResources();
        DestroyWindow(m_hwnd);
        m_hwnd = NULL;
    }
}

LRESULT CALLBACK KupferEditorGui::WndProcStatic(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    KupferEditorGui *self = nullptr;
    if (msg == WM_NCCREATE) {
        CREATESTRUCTW *cs = reinterpret_cast<CREATESTRUCTW *>(lParam);
        self = static_cast<KupferEditorGui *>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<KupferEditorGui *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT KupferEditorGui::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(m_hwnd, &ps);
            render();
            EndPaint(m_hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (m_bannerHoldTicks > 0) m_bannerHoldTicks--;
            InvalidateRect(m_hwnd, NULL, FALSE);
            return 0;
        case WM_LBUTTONDOWN:
            SetFocus(m_hwnd);
            SetCapture(m_hwnd);
            onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), false);
            return 0;
        case WM_RBUTTONDOWN:
            onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), true);
            return 0;
        case WM_LBUTTONDBLCLK:
            onDoubleClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            return 0;
        case WM_MOUSEMOVE:
            onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), wParam);
            return 0;
        case WM_LBUTTONUP:
            ReleaseCapture();
            onMouseUp();
            return 0;
        case WM_MOUSEWHEEL: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(m_hwnd, &pt);
            onMouseWheel(pt.x, pt.y, GET_WHEEL_DELTA_WPARAM(wParam));
            return 0;
        }
        case WM_KEYDOWN:
            if (!(lParam & (1 << 30))) onKey(wParam, true);
            return 0;
        case WM_KEYUP:
            onKey(wParam, false);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(m_hwnd, msg, wParam, lParam);
}

/* ============================================================================
 * Direct2D Resource Initialization & 60 FPS Hardware Rendering
 * ============================================================================ */

bool KupferEditorGui::ensureD2DResources()
{
    if (!m_hwnd) return false;
    if (!m_d2d->factory) {
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &m_d2d->factory))) {
            return false;
        }
    }
    if (!m_d2d->dwrite) {
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown **>(&m_d2d->dwrite)))) {
            return false;
        }
        m_d2d->dwrite->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 17.0f, L"en-us", &m_d2d->fontTitle);
        m_d2d->dwrite->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-us", &m_d2d->fontSub);
        m_d2d->dwrite->CreateTextFormat(L"Consolas", NULL, DWRITE_FONT_WEIGHT_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-us", &m_d2d->fontBanner);
        m_d2d->dwrite->CreateTextFormat(L"Segoe UI", NULL, DWRITE_FONT_WEIGHT_SEMI_BOLD,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 9.5f, L"en-us", &m_d2d->fontLabel);
        m_d2d->dwrite->CreateTextFormat(L"Consolas", NULL, DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 8.8f, L"en-us", &m_d2d->fontTiny);

        IDWriteTextFormat *fmts[] = {
            m_d2d->fontTitle, m_d2d->fontSub, m_d2d->fontBanner, m_d2d->fontLabel, m_d2d->fontTiny
        };
        for (auto *f : fmts) {
            if (f) f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
    }
    if (!m_d2d->rt) {
        RECT rc;
        GetClientRect(m_hwnd, &rc);
        D2D1_SIZE_U sz = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);
        if (FAILED(m_d2d->factory->CreateHwndRenderTarget(
                D2D1::RenderTargetProperties(),
                D2D1::HwndRenderTargetProperties(m_hwnd, sz),
                &m_d2d->rt))) {
            return false;
        }
        m_d2d->rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        m_d2d->rt->CreateSolidColorBrush(rgba(0xFFFFFF), &m_d2d->brush);
    }
    return (m_d2d->rt != nullptr && m_d2d->brush != nullptr);
}

void KupferEditorGui::discardD2DResources()
{
    if (m_d2d->brush) { m_d2d->brush->Release(); m_d2d->brush = nullptr; }
    if (m_d2d->rt)    { m_d2d->rt->Release();    m_d2d->rt    = nullptr; }
}

void KupferEditorGui::render()
{
    if (!m_engine || !ensureD2DResources()) return;

    ID2D1HwndRenderTarget *rt = m_d2d->rt;
    ID2D1SolidColorBrush  *br = m_d2d->brush;
    KupferVisualTelemetry snap{};
    m_engine->getVisualTelemetry(snap);

    int presetCount = 0;
    const KupferPreset *presets = Kupfer_GetPresets(&presetCount);
    int curEngine = std::clamp((int)std::round(m_engine->getParamNormalized(PARAM_ENGINE_MODE) * (ENGINE_MODE_COUNT - 1)), 0, ENGINE_MODE_COUNT - 1);

    rt->BeginDraw();
    rt->Clear(rgba(0x101216));

    /* 1. Top Brushed Chassis & Waldorf Ruby-Red Acrylic Strip (y = 0..66) */
    br->SetColor(rgba(0x181B22));
    rt->FillRectangle(D2D1::RectF(0, 0, KUPFER_UI_WIDTH, 66), br);

    /* Glowing Ruby Acrylic Strip along y = 42..65 */
    br->SetColor(rgba(0x520712));
    rt->FillRectangle(D2D1::RectF(0, 41, KUPFER_UI_WIDTH, 66), br);
    br->SetColor(rgba(0xB41228, 0.72f));
    rt->FillRectangle(D2D1::RectF(0, 42, KUPFER_UI_WIDTH, 53), br);
    br->SetColor(rgba(0xFF5A6E, 0.25f));
    rt->DrawLine(D2D1::Point2F(0, 42.5f), D2D1::Point2F(KUPFER_UI_WIDTH, 42.5f), br, 1.0f);

    /* Title & Subtitle */
    br->SetColor(rgba(0xF4F6FA));
    drawWideText(rt, m_d2d->fontTitle, br, "WALDORF AFB16  //  KUPFER",
                 D2D1::RectF(18, 6, 420, 28), DWRITE_TEXT_ALIGNMENT_LEADING);
    br->SetColor(rgba(0xD97B48));
    drawWideText(rt, m_d2d->fontLabel, br, "16-CHANNEL ANALOG FILTER MATRIX · TUNED RESONATOR · GRANULAR · THRU-ZERO FM",
                 D2D1::RectF(18, 25, 425, 40), DWRITE_TEXT_ALIGNMENT_LEADING);

    /* Live Acrylic Display Readout + 16 Front-Panel Hardware LEDs */
    if (m_bannerHoldTicks == 0) {
        char modeStr[64];
        Kupfer_FormatParamDisplay(PARAM_ENGINE_MODE, m_engine->getParamNormalized(PARAM_ENGINE_MODE), modeStr, sizeof(modeStr));
        snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "MODE: %s   |   PDC: %d smp",
                 modeStr, snap.pdcLatencySamples);
    }
    br->SetColor(rgba(0xFFE6EA));
    drawWideText(rt, m_d2d->fontBanner, br, m_acrylicBanner,
                 D2D1::RectF(18, 42, 740, 65), DWRITE_TEXT_ALIGNMENT_LEADING);

    for (int ch = 0; ch < 16; ++ch) {
        float lx = 772.0f + ch * 24.5f;
        float ly = 53.5f;
        float energy = std::clamp(snap.chPeakOut[ch] * 1.8f, 0.0f, 1.0f);
        bool lit = ((snap.ledMask & (1u << ch)) != 0) || energy > 0.02f;
        br->SetColor(rgba(0x2A040A));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 6.0f, 6.0f), br);
        if (lit) {
            br->SetColor(rgba(0xFF2846, 0.35f + 0.65f * energy));
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 7.5f, 7.5f), br);
            br->SetColor(rgba(0xFF9AA8, 0.5f + 0.5f * energy));
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), 3.2f, 3.2f), br);
        }
    }

    /* Preset Selector Bar */
    auto drawBtn = [&](const RECT &rc, const char *txt, uint32_t bgHex, uint32_t borderHex, uint32_t fgHex) {
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(toD2D(rc), 4.0f, 4.0f);
        br->SetColor(rgba(bgHex));
        rt->FillRoundedRectangle(rr, br);
        br->SetColor(rgba(borderHex));
        rt->DrawRoundedRectangle(rr, br, 1.0f);
        br->SetColor(rgba(fgHex));
        drawWideText(rt, m_d2d->fontSub, br, txt, toD2D(rc));
    };

    drawBtn(m_presetPrevRect, "<", 0x222630, 0x3A4050, 0xE8ECF4);
    drawBtn(m_presetNameRect, presets[m_currentPreset].name, 0x1E222B, 0x9C2B3B, 0xFFD9DF);
    drawBtn(m_presetNextRect, ">", 0x222630, 0x3A4050, 0xE8ECF4);

    /* Hardware Online vs ZDF Twin Badge */
    bool forceTwin = (m_engine->getParamNormalized(PARAM_HARDWARE_MODE) >= 0.5f);
    if (snap.hardwareConnected && !forceTwin) {
        char hwTxt[48];
        snprintf(hwTxt, sizeof(hwTxt), "AFB16 USB ONLINE (%d CH)", snap.activeHwFilters);
        drawBtn(m_hwBadgeRect, hwTxt, 0x133829, 0x2AD888, 0x9EFFD0);
    } else {
        drawBtn(m_hwBadgeRect, forceTwin ? "ZDF TWIN (FORCED A/B)" : "ZDF TWIN (NO USB HW)",
                0x332216, 0xE07A38, 0xFFD0AE);
    }

    bool locked = (m_engine->getParamNormalized(PARAM_LOCK_FILTERS) >= 0.5f);
    drawBtn(m_lockBadgeRect, locked ? "LOCKED (15)" : "SHARED (13)",
            locked ? 0x4A1220 : 0x222630, locked ? 0xFF3355 : 0x3A4050, 0xF0F2F8);

    /* ========================================================================
     * 2. Left 16-Channel Logarithmic Spectral / Formant / Granular Display
     * ======================================================================== */
    D2D1_RECT_F spRc = toD2D(m_spectrumRect);
    br->SetColor(rgba(0x0B0D11));
    rt->FillRoundedRectangle(D2D1::RoundedRect(spRc, 6.0f, 6.0f), br);
    br->SetColor(rgba(0x2C3240));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(spRc, 6.0f, 6.0f), br, 1.2f);

    /* Frequency grid lines: 50Hz, 100Hz, 200Hz, 500Hz, 1kHz, 2kHz, 5kHz, 10kHz */
    static const float s_gridHz[8] = { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f };
    static const char * const s_gridLbl[8] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
    const float logMin = std::log10(20.0f);
    const float logMax = std::log10(20000.0f);
    auto hzToX = [&](float hz) -> float {
        float t = (std::log10(std::clamp(hz, 20.0f, 20000.0f)) - logMin) / (logMax - logMin);
        return spRc.left + 8.0f + t * (spRc.right - spRc.left - 16.0f);
    };

    for (int g = 0; g < 8; ++g) {
        float gx = hzToX(s_gridHz[g]);
        br->SetColor(rgba(0x1C2029));
        rt->DrawLine(D2D1::Point2F(gx, spRc.top + 4), D2D1::Point2F(gx, spRc.bottom - 16), br, 1.0f);
        br->SetColor(rgba(0x5B6478));
        drawWideText(rt, m_d2d->fontTiny, br, s_gridLbl[g], D2D1::RectF(gx - 14, spRc.bottom - 16, gx + 14, spRc.bottom - 2));
    }

    /* Granular Capture Waveform Backdrop & 16 Grain Playheads */
    float midY = 0.5f * (spRc.top + spRc.bottom);
    br->SetColor(rgba(curEngine == ENGINE_GRANULAR_CLOUD ? 0x3E7B9E : 0x232C3A,
                      curEngine == ENGINE_GRANULAR_CLOUD ? 0.50f : 0.25f));
    for (int k = 1; k < KUPFER_SCOPE_SAMPLES; ++k) {
        float x0 = spRc.left + 8.0f + ((float)(k - 1) / (KUPFER_SCOPE_SAMPLES - 1)) * (spRc.right - spRc.left - 16.0f);
        float x1 = spRc.left + 8.0f + ((float)k       / (KUPFER_SCOPE_SAMPLES - 1)) * (spRc.right - spRc.left - 16.0f);
        float y0 = midY - std::clamp(snap.grainWaveform[k - 1], -1.0f, 1.0f) * 55.0f;
        float y1 = midY - std::clamp(snap.grainWaveform[k],     -1.0f, 1.0f) * 55.0f;
        rt->DrawLine(D2D1::Point2F(x0, y0), D2D1::Point2F(x1, y1), br, 1.0f);
    }

    /* Plot all 16 Analog Filter Transfer Curves! */
    float svfMorph = m_engine->getParamNormalized(PARAM_SVF_MORPH);
    const int nPts = 136;
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        float fc    = std::clamp(snap.chCutoffHz[ch], 20.0f, 20000.0f);
        float res   = snap.chResonance[ch];
        float Q     = 0.707f + res * res * 18.0f;
        bool  is12  = (snap.chSlope12dB[ch] != 0);
        float hueT  = (float)ch / 15.0f;
        D2D1_COLOR_F col = D2D1::ColorF(1.0f, 0.48f * (1.0f - hueT) + 0.12f * hueT, 0.20f + 0.18f * hueT, 0.72f);
        br->SetColor(col);

        D2D1_POINT_2F prevPt{};
        for (int p = 0; p < nPts; ++p) {
            float t  = (float)p / (float)(nPts - 1);
            float hz = std::pow(10.0f, logMin + t * (logMax - logMin));
            float r  = hz / fc;
            float r2 = r * r;

            /* 2-pole or 4-pole resonant magnitude + SVF differential morph */
            float mag2 = 1.0f / std::sqrt((1.0f - r2) * (1.0f - r2) + (r / Q) * (r / Q));
            float lp   = is12 ? mag2 : (mag2 * mag2 * 0.65f + mag2 * 0.35f);
            float bp   = (r / std::max(0.3f, Q * 0.25f)) * mag2;
            float hp   = r2 * mag2;
            float mag  = lp;
            if (curEngine == ENGINE_DIFF_SVF_MORPH || svfMorph > 0.01f) {
                if (svfMorph < 0.33f)      mag = lp * (1.0f - svfMorph * 3.0f) + bp * (svfMorph * 3.0f);
                else if (svfMorph < 0.66f) mag = bp * (1.0f - (svfMorph - 0.33f) * 3.0f) + hp * ((svfMorph - 0.33f) * 3.0f);
                else                       mag = std::fabs(1.0f - bp * 0.5f) * 0.9f;
            }

            float db = 20.0f * std::log10(std::max(0.001f, mag)) + snap.chDrive[ch] * 9.0f;
            float px = spRc.left + 8.0f + t * (spRc.right - spRc.left - 16.0f);
            float py = (spRc.bottom - 38.0f) - std::clamp((db + 36.0f) / 64.0f, 0.0f, 1.0f) * (spRc.bottom - spRc.top - 52.0f);

            D2D1_POINT_2F curPt = D2D1::Point2F(px, py);
            if (p > 0) {
                rt->DrawLine(prevPt, curPt, br, (snap.chActiveGrain[ch] || snap.chPeakOut[ch] > 0.05f) ? 2.1f : 1.2f);
            }
            prevPt = curPt;
        }

        /* Draw glowing cutoff node & grain particle */
        float cx = hzToX(fc);
        float peakBoost = std::clamp(res * 0.65f + snap.chPeakOut[ch] * 0.35f, 0.0f, 1.0f);
        float cy = (spRc.bottom - 42.0f) - peakBoost * (spRc.bottom - spRc.top - 72.0f);
        br->SetColor(D2D1::ColorF(1.0f, 0.78f, 0.55f, 0.90f));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 3.5f, 3.5f), br);

        if (curEngine == ENGINE_GRANULAR_CLOUD && snap.chActiveGrain[ch]) {
            float gx = spRc.left + 12.0f + snap.chGrainPos[ch] * (spRc.right - spRc.left - 24.0f);
            br->SetColor(rgba(0x48E5FF, 0.85f));
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(gx, midY - (ch - 7.5f) * 8.0f), 4.5f, 4.5f), br);
        }
    }

    /* Inset Live Stereo Oscilloscope (Top-Right of Spectrum Analyzer) */
    D2D1_RECT_F oscRc = D2D1::RectF(spRc.right - 178, spRc.top + 8, spRc.right - 8, spRc.top + 72);
    br->SetColor(rgba(0x141820, 0.86f));
    rt->FillRoundedRectangle(D2D1::RoundedRect(oscRc, 4.0f, 4.0f), br);
    br->SetColor(rgba(0x363E4E));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(oscRc, 4.0f, 4.0f), br, 1.0f);

    float oscMid = 0.5f * (oscRc.top + oscRc.bottom);
    for (int s = 1; s < 160; ++s) {
        uint32_t i0 = (snap.scopeWriteIdx + KUPFER_SCOPE_SAMPLES - 160 + s - 1) & (KUPFER_SCOPE_SAMPLES - 1);
        uint32_t i1 = (i0 + 1) & (KUPFER_SCOPE_SAMPLES - 1);
        float x0 = oscRc.left + 4.0f + ((float)(s - 1) / 159.0f) * (oscRc.right - oscRc.left - 8.0f);
        float x1 = oscRc.left + 4.0f + ((float)s       / 159.0f) * (oscRc.right - oscRc.left - 8.0f);
        br->SetColor(rgba(0xFF425B, 0.90f));
        rt->DrawLine(D2D1::Point2F(x0, oscMid - std::clamp(snap.scopeL[i0], -1.0f, 1.0f) * 26.0f),
                     D2D1::Point2F(x1, oscMid - std::clamp(snap.scopeL[i1], -1.0f, 1.0f) * 26.0f), br, 1.3f);
        br->SetColor(rgba(0xFFA048, 0.75f));
        rt->DrawLine(D2D1::Point2F(x0, oscMid - std::clamp(snap.scopeR[i0], -1.0f, 1.0f) * 26.0f),
                     D2D1::Point2F(x1, oscMid - std::clamp(snap.scopeR[i1], -1.0f, 1.0f) * 26.0f), br, 1.1f);
    }

    br->SetColor(rgba(0x7B869C));
    drawWideText(rt, m_d2d->fontTiny, br, "XY DRAG: CUTOFF / RES   |   SHIFT+DRAG: SPREAD",
                 D2D1::RectF(spRc.left + 10, spRc.top + 6, spRc.left + 320, spRc.top + 20),
                 DWRITE_TEXT_ALIGNMENT_LEADING);

    /* ========================================================================
     * 3. Right Engine Mode Tabs & 20x18 Interactive Hardware Pin Matrix
     * ======================================================================== */
    static const char * const s_shortModes[ENGINE_MODE_COUNT] = {
        "1.PARALLEL 16", "2.POLY-16 SYN", "3.CASCADE", "4.GRANULAR",
        "5.8x8 TZ-FM",   "6.SVF MORPH",   "7.DUB COMB", "8.PIN MATRIX"
    };
    for (int m = 0; m < ENGINE_MODE_COUNT; ++m) {
        bool active = (curEngine == m);
        drawBtn(m_modeTabRects[m], s_shortModes[m],
                active ? 0x8F1426 : 0x1A1E26,
                active ? 0xFF4862 : 0x323846,
                active ? 0xFFFFFF : 0xA8B2C4);
    }

    /* Matrix panel frame */
    D2D1_RECT_F mxFrame = D2D1::RectF(712, 128, 1164, 572);
    br->SetColor(rgba(0x14171E));
    rt->FillRoundedRectangle(D2D1::RoundedRect(mxFrame, 6.0f, 6.0f), br);
    br->SetColor(rgba(0x2D3442));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(mxFrame, 6.0f, 6.0f), br, 1.0f);

    const float cellW = (float)(m_matrixGridRect.right - m_matrixGridRect.left) / KUPFER_MATRIX_DSTS;
    const float cellH = (float)(m_matrixGridRect.bottom - m_matrixGridRect.top) / KUPFER_MATRIX_SRCS;

    static const char * const s_srcLabels[KUPFER_MATRIX_SRCS] = {
        "InL", "InR", "Exc", "FM",
        "F01", "F02", "F03", "F04", "F05", "F06", "F07", "F08",
        "F09", "F10", "F11", "F12", "F13", "F14", "F15", "F16"
    };
    static const char * const s_dstLabels[KUPFER_MATRIX_DSTS] = {
        "1", "2", "3", "4", "5", "6", "7", "8",
        "9", "10", "11", "12", "13", "14", "15", "16", "L", "R"
    };

    for (int d = 0; d < KUPFER_MATRIX_DSTS; ++d) {
        float x0 = m_matrixGridRect.left + d * cellW;
        br->SetColor(rgba(d >= 16 ? 0xFFA252 : 0x8D97AB));
        drawWideText(rt, m_d2d->fontTiny, br, s_dstLabels[d],
                     D2D1::RectF(x0, 130.0f, x0 + cellW, 145.0f));
    }

    for (int s = 0; s < KUPFER_MATRIX_SRCS; ++s) {
        float y0 = m_matrixGridRect.top + s * cellH;
        br->SetColor(rgba(s < 4 ? 0xFFA252 : 0x8D97AB));
        drawWideText(rt, m_d2d->fontTiny, br, s_srcLabels[s],
                     D2D1::RectF(714.0f, y0, 744.0f, y0 + cellH), DWRITE_TEXT_ALIGNMENT_TRAILING);

        for (int d = 0; d < KUPFER_MATRIX_DSTS; ++d) {
            float x0 = m_matrixGridRect.left + d * cellW;
            D2D1_RECT_F cRc = D2D1::RectF(x0 + 1.5f, y0 + 1.5f, x0 + cellW - 1.5f, y0 + cellH - 1.5f);
            br->SetColor(rgba(((s + d) & 1) ? 0x1B1F28 : 0x171B23));
            rt->FillRectangle(cRc, br);

            KupferPinState pin = m_engine->getMatrixPin(s, d);
            if (pin != PIN_OFF) {
                float cx = 0.5f * (cRc.left + cRc.right);
                float cy = 0.5f * (cRc.top  + cRc.bottom);
                uint32_t pinCol = (pin == PIN_FULL)   ? 0xFF2848 :
                                  (pin == PIN_HALF)   ? 0xFFA033 :
                                                        0x30E4FF; /* Cyan = -100% Phase Invert! */
                br->SetColor(rgba(pinCol, 0.92f));
                rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 5.8f, 5.8f), br);
                if (pin == PIN_INVERT) {
                    br->SetColor(rgba(0x091018));
                    rt->DrawLine(D2D1::Point2F(cx - 3.2f, cy), D2D1::Point2F(cx + 3.2f, cy), br, 1.6f);
                }
            }
        }
    }

    /* ========================================================================
     * 4. Middle Left Rotary Knob Bay + Scale / Freeze / Exciter Buttons
     * ======================================================================== */
    D2D1_RECT_F knobPanel = D2D1::RectF(16, 336, 704, 572);
    br->SetColor(rgba(0x151820));
    rt->FillRoundedRectangle(D2D1::RoundedRect(knobPanel, 6.0f, 6.0f), br);
    br->SetColor(rgba(0x2A303D));
    rt->DrawRoundedRectangle(D2D1::RoundedRect(knobPanel, 6.0f, 6.0f), br, 1.0f);

    for (const auto &kw : m_knobs) {
        float val = m_engine->getParamNormalized(kw.paramId);
        float cx  = 0.5f * (kw.bounds.left + kw.bounds.right);
        float cy  = kw.bounds.top + 27.0f;
        float rad = 20.5f;

        /* Knob body */
        br->SetColor(rgba(0x0D0F14));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad + 2.5f, rad + 2.5f), br);
        br->SetColor(rgba((m_dragParam == kw.paramId || m_hoverParam == kw.paramId) ? 0x293040 : 0x202530));
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rad - 2.0f, rad - 2.0f), br);

        /* Value arc (-135 deg .. +135 deg) */
        const float startAng = -0.75f * (float)M_PI - 0.5f * (float)M_PI;
        const float sweepAng = 1.50f * (float)M_PI;
        int segs = std::max(2, (int)(val * 28.0f));
        br->SetColor(rgba(kw.paramId == PARAM_MASTER_DRIVE ? 0xFF6B35 : 0xFF294A));
        for (int s = 0; s < segs; ++s) {
            float a0 = startAng + ((float)s       / 28.0f) * sweepAng;
            float a1 = startAng + ((float)(s + 1) / 28.0f) * sweepAng;
            if ((float)s / 28.0f > val) break;
            rt->DrawLine(
                D2D1::Point2F(cx + std::cos(a0) * rad, cy + std::sin(a0) * rad),
                D2D1::Point2F(cx + std::cos(a1) * rad, cy + std::sin(a1) * rad),
                br, 2.6f
            );
        }

        /* Pointer needle */
        float curAng = startAng + val * sweepAng;
        br->SetColor(rgba(0xF8FAFC));
        rt->DrawLine(
            D2D1::Point2F(cx + std::cos(curAng) * 6.0f,  cy + std::sin(curAng) * 6.0f),
            D2D1::Point2F(cx + std::cos(curAng) * 17.5f, cy + std::sin(curAng) * 17.5f),
            br, 2.1f
        );

        /* Label */
        br->SetColor(rgba(0xAAB3C6));
        drawWideText(rt, m_d2d->fontLabel, br, kw.shortLabel,
                     D2D1::RectF((float)kw.bounds.left - 3, cy + 22.0f, (float)kw.bounds.right + 3, cy + 38.0f));
    }

    /* Scale, Freeze, and Exciter Buttons */
    char tmpTxt[64];
    Kupfer_FormatParamDisplay(PARAM_SCALE_MODE, m_engine->getParamNormalized(PARAM_SCALE_MODE), tmpTxt, sizeof(tmpTxt));
    drawBtn(m_scaleBtnRect, tmpTxt, 0x202634, 0x4E5C7A, 0xDCE6FF);

    bool frozen = (m_engine->getParamNormalized(PARAM_GRAIN_FREEZE) >= 0.5f);
    drawBtn(m_freezeBtnRect, frozen ? "GRAIN: FROZEN" : "GRAIN: LIVE",
            frozen ? 0x124658 : 0x202634, frozen ? 0x38DCFF : 0x445068, 0xE6F8FF);

    Kupfer_FormatParamDisplay(PARAM_EXCITER_TYPE, m_engine->getParamNormalized(PARAM_EXCITER_TYPE), tmpTxt, sizeof(tmpTxt));
    drawBtn(m_exciterBtnRect, tmpTxt, 0x281F26, 0x8C3D52, 0xFFD9E2);

    /* ========================================================================
     * 5. Bottom 16 Individual Analog Channel Strips (CH 01 .. CH 16)
     * ======================================================================== */
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        D2D1_RECT_F cRc = toD2D(m_channelRects[ch]);
        br->SetColor(rgba(0x151820));
        rt->FillRoundedRectangle(D2D1::RoundedRect(cRc, 4.0f, 4.0f), br);
        br->SetColor(rgba(snap.chActiveGrain[ch] ? 0x38DCFF : 0x2B313F));
        rt->DrawRoundedRectangle(D2D1::RoundedRect(cRc, 4.0f, 4.0f), br, 1.0f);

        char hdr[16];
        snprintf(hdr, sizeof(hdr), "CH %02d", ch + 1);
        br->SetColor(rgba(0xD8DFEE));
        drawWideText(rt, m_d2d->fontTiny, br, hdr, D2D1::RectF(cRc.left, cRc.top + 2, cRc.right, cRc.top + 15));

        /* Live tuned Hz readout */
        char hzStr[24];
        float hz = snap.chCutoffHz[ch];
        if (hz >= 1000.0f) snprintf(hzStr, sizeof(hzStr), "%.1fk", hz * 0.001f);
        else               snprintf(hzStr, sizeof(hzStr), "%.0fHz", hz);
        br->SetColor(rgba(0xFF935C));
        drawWideText(rt, m_d2d->fontTiny, br, hzStr, D2D1::RectF(cRc.left, cRc.top + 15, cRc.right, cRc.top + 28));

        /* Tune offset mini-slider bar (x center) + In/Out peak meters */
        float tuneNorm = m_engine->getParamNormalized(PARAM_CH1_OFFSET + ch);
        float mixNorm  = m_engine->getParamNormalized(PARAM_CH1_LEVEL  + ch);
        float barTop   = cRc.top + 31.0f;
        float barBot   = cRc.bottom - 16.0f;
        float barH     = barBot - barTop;

        /* Input meter (left) & Output meter (right) */
        br->SetColor(rgba(0x0C0E12));
        rt->FillRectangle(D2D1::RectF(cRc.left + 7,  barTop, cRc.left + 15,  barBot), br);
        rt->FillRectangle(D2D1::RectF(cRc.right - 15, barTop, cRc.right - 7, barBot), br);

        float hIn  = std::clamp(snap.chPeakIn[ch],  0.0f, 1.0f) * barH;
        float hOut = std::clamp(snap.chPeakOut[ch], 0.0f, 1.0f) * barH;
        br->SetColor(rgba(0x4AD295));
        rt->FillRectangle(D2D1::RectF(cRc.left + 7, barBot - hIn, cRc.left + 15, barBot), br);
        br->SetColor(rgba(0xFF2B4C));
        rt->FillRectangle(D2D1::RectF(cRc.right - 15, barBot - hOut, cRc.right - 7, barBot), br);

        /* Center Tune Trim Fader */
        float cx = 0.5f * (cRc.left + cRc.right);
        br->SetColor(rgba(0x2A3040));
        rt->DrawLine(D2D1::Point2F(cx, barTop), D2D1::Point2F(cx, barBot), br, 2.0f);
        float thumbY = barBot - tuneNorm * barH;
        br->SetColor(rgba(0xF2F5FA));
        rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(cx - 10, thumbY - 3, cx + 10, thumbY + 3), 2, 2), br);

        /* Bottom slope + phase status */
        const char *stLbl = (mixNorm < 0.45f) ? "INV 180" : (std::fabs(mixNorm - 0.5f) < 0.04f ? "MUTE" : (snap.chSlope12dB[ch] ? "12dB" : "24dB"));
        br->SetColor(rgba((mixNorm < 0.45f) ? 0x30E4FF : 0x7E889E));
        drawWideText(rt, m_d2d->fontTiny, br, stLbl, D2D1::RectF(cRc.left, cRc.bottom - 14, cRc.right, cRc.bottom - 1));
    }

    /* ========================================================================
     * 6. Playable 2-Octave Chromatic Ribbon Keyboard (C3 .. B4, 24 notes)
     * ======================================================================== */
    D2D1_RECT_F kbRc = toD2D(m_keyboardRect);
    float keyW = (kbRc.right - kbRc.left) / 24.0f;
    static const bool s_isBlack[12] = { false, true, false, true, false, false, true, false, true, false, true, false };
    for (int k = 0; k < 24; ++k) {
        int midiNote = 48 + k;
        bool black   = s_isBlack[k % 12];
        bool down    = (m_activeMouseNote == midiNote);
        D2D1_RECT_F kRc = D2D1::RectF(kbRc.left + k * keyW + 1.0f, kbRc.top, kbRc.left + (k + 1) * keyW - 1.0f, kbRc.bottom);
        br->SetColor(rgba(down ? 0xFF2848 : (black ? 0x191D26 : 0x2E3544)));
        rt->FillRoundedRectangle(D2D1::RoundedRect(kRc, 2.5f, 2.5f), br);
    }

    if (rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        discardD2DResources();
    }
}

/* ============================================================================
 * Interactive Mouse & Keyboard Handlers
 * ============================================================================ */

void KupferEditorGui::setParamFromUi(int paramId, float normVal)
{
    if (!m_engine) return;
    normVal = std::clamp(normVal, 0.0f, 1.0f);
    m_engine->setParamNormalized(paramId, normVal);
    if (m_hostNotify) {
        m_hostNotify(paramId, normVal);
    }

    char valStr[64];
    Kupfer_FormatParamDisplay(paramId, normVal, valStr, sizeof(valStr));
    snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "%s  :  %s",
             Kupfer_GetParamName(paramId), valStr);
    m_bannerHoldTicks = 90;
    InvalidateRect(m_hwnd, NULL, FALSE);
}

void KupferEditorGui::onMouseDown(int x, int y, bool rightButton)
{
    if (!m_engine) return;

    /* 1. Preset selector */
    int presetCount = 0;
    const KupferPreset *presets = Kupfer_GetPresets(&presetCount);
    if (ptIn(m_presetPrevRect, x, y)) {
        m_currentPreset = (m_currentPreset + presetCount - 1) % presetCount;
        m_engine->loadPreset(m_currentPreset);
        snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "PRESET  //  %s", presets[m_currentPreset].name);
        m_bannerHoldTicks = 120;
        return;
    }
    if (ptIn(m_presetNextRect, x, y)) {
        m_currentPreset = (m_currentPreset + 1) % presetCount;
        m_engine->loadPreset(m_currentPreset);
        snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "PRESET  //  %s", presets[m_currentPreset].name);
        m_bannerHoldTicks = 120;
        return;
    }
    if (ptIn(m_presetNameRect, x, y)) {
        HMENU hMenu = CreatePopupMenu();
        for (int i = 0; i < presetCount; ++i) {
            AppendMenuA(hMenu, MF_STRING | (i == m_currentPreset ? MF_CHECKED : 0), 1000 + i, presets[i].name);
        }
        POINT pt = { m_presetNameRect.left, m_presetNameRect.bottom };
        ClientToScreen(m_hwnd, &pt);
        int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, m_hwnd, NULL);
        DestroyMenu(hMenu);
        if (cmd >= 1000 && cmd < 1000 + presetCount) {
            m_currentPreset = cmd - 1000;
            m_engine->loadPreset(m_currentPreset);
            snprintf(m_acrylicBanner, sizeof(m_acrylicBanner), "PRESET  //  %s", presets[m_currentPreset].name);
            m_bannerHoldTicks = 120;
        }
        return;
    }

    /* 2. Hardware / Lock / Scale / Freeze / Exciter Toggles */
    if (ptIn(m_hwBadgeRect, x, y)) {
        float next = (m_engine->getParamNormalized(PARAM_HARDWARE_MODE) >= 0.5f) ? 0.0f : 1.0f;
        setParamFromUi(PARAM_HARDWARE_MODE, next);
        return;
    }
    if (ptIn(m_lockBadgeRect, x, y)) {
        float next = (m_engine->getParamNormalized(PARAM_LOCK_FILTERS) >= 0.5f) ? 0.0f : 1.0f;
        setParamFromUi(PARAM_LOCK_FILTERS, next);
        return;
    }
    if (ptIn(m_freezeBtnRect, x, y)) {
        float next = (m_engine->getParamNormalized(PARAM_GRAIN_FREEZE) >= 0.5f) ? 0.0f : 1.0f;
        setParamFromUi(PARAM_GRAIN_FREEZE, next);
        return;
    }
    if (ptIn(m_scaleBtnRect, x, y)) {
        int cur = std::clamp((int)std::round(m_engine->getParamNormalized(PARAM_SCALE_MODE) * (SCALE_MODE_COUNT - 1)), 0, SCALE_MODE_COUNT - 1);
        int nxt = rightButton ? ((cur + SCALE_MODE_COUNT - 1) % SCALE_MODE_COUNT) : ((cur + 1) % SCALE_MODE_COUNT);
        setParamFromUi(PARAM_SCALE_MODE, (float)nxt / (float)(SCALE_MODE_COUNT - 1));
        return;
    }
    if (ptIn(m_exciterBtnRect, x, y)) {
        int cur = std::clamp((int)std::round(m_engine->getParamNormalized(PARAM_EXCITER_TYPE) * (EXCITER_TYPE_COUNT - 1)), 0, EXCITER_TYPE_COUNT - 1);
        int nxt = (cur + 1) % EXCITER_TYPE_COUNT;
        setParamFromUi(PARAM_EXCITER_TYPE, (float)nxt / (float)(EXCITER_TYPE_COUNT - 1));
        return;
    }

    /* 3. Engine Mode Tabs */
    for (int m = 0; m < ENGINE_MODE_COUNT; ++m) {
        if (ptIn(m_modeTabRects[m], x, y)) {
            setParamFromUi(PARAM_ENGINE_MODE, (float)m / (float)(ENGINE_MODE_COUNT - 1));
            return;
        }
    }

    /* 4. Interactive 20x18 Pin Matrix */
    if (ptIn(m_matrixGridRect, x, y)) {
        float cellW = (float)(m_matrixGridRect.right - m_matrixGridRect.left) / KUPFER_MATRIX_DSTS;
        float cellH = (float)(m_matrixGridRect.bottom - m_matrixGridRect.top) / KUPFER_MATRIX_SRCS;
        int dst = std::clamp((int)((x - m_matrixGridRect.left) / cellW), 0, KUPFER_MATRIX_DSTS - 1);
        int src = std::clamp((int)((y - m_matrixGridRect.top)  / cellH), 0, KUPFER_MATRIX_SRCS - 1);
        if (rightButton) {
            m_engine->setMatrixPin(src, dst, PIN_OFF);
        } else {
            m_engine->cycleMatrixPin(src, dst);
            /* Auto-switch to Free Pin Matrix mode when user edits arbitrary pins */
            setParamFromUi(PARAM_ENGINE_MODE, 1.0f);
        }
        InvalidateRect(m_hwnd, NULL, FALSE);
        return;
    }

    /* 5. Spectrum XY Pad Drag */
    if (ptIn(m_spectrumRect, x, y)) {
        m_draggingSpectrum = true;
        onMouseMove(x, y, 0);
        return;
    }

    /* 6. Rotary Knobs */
    for (const auto &kw : m_knobs) {
        if (ptIn(kw.bounds, x, y)) {
            m_dragParam    = kw.paramId;
            m_dragStartY   = y;
            m_dragStartVal = m_engine->getParamNormalized(kw.paramId);
            return;
        }
    }

    /* 7. 16 Individual Channel Strips (Left-drag = Tune Trim, Right-click = Cycle +100% / -100% Invert / Mute) */
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        if (ptIn(m_channelRects[ch], x, y)) {
            if (rightButton) {
                float cur = m_engine->getParamNormalized(PARAM_CH1_LEVEL + ch);
                float nxt = (cur > 0.75f) ? 0.0f : (cur < 0.25f ? 0.5f : 1.0f);
                setParamFromUi(PARAM_CH1_LEVEL + ch, nxt);
            } else {
                m_dragChannelTune = ch;
                onMouseMove(x, y, 0);
            }
            return;
        }
    }

    /* 8. Bottom Playable 2-Octave Keyboard */
    if (ptIn(m_keyboardRect, x, y)) {
        int key = std::clamp((int)((float)(x - m_keyboardRect.left) /
                  ((float)(m_keyboardRect.right - m_keyboardRect.left) / 24.0f)), 0, 23);
        m_activeMouseNote = 48 + key;
        m_engine->noteOn(m_activeMouseNote, 0.90f);
        InvalidateRect(m_hwnd, NULL, FALSE);
    }
}

void KupferEditorGui::onMouseMove(int x, int y, WPARAM flags)
{
    if (!m_engine) return;
    bool fine = ((flags & MK_SHIFT) != 0);

    if (m_dragParam >= 0) {
        float sens = fine ? 0.0012f : 0.0050f;
        float val  = m_dragStartVal + (float)(m_dragStartY - y) * sens;
        setParamFromUi(m_dragParam, val);
        return;
    }

    if (m_draggingSpectrum) {
        float nx = (float)(x - m_spectrumRect.left) / (float)(m_spectrumRect.right - m_spectrumRect.left);
        float ny = 1.0f - (float)(y - m_spectrumRect.top) / (float)(m_spectrumRect.bottom - m_spectrumRect.top);
        if (fine) {
            setParamFromUi(PARAM_SPREAD_INTERVAL, nx);
        } else {
            setParamFromUi(PARAM_MASTER_CUTOFF,    nx);
            setParamFromUi(PARAM_MASTER_RESONANCE, ny);
        }
        return;
    }

    if (m_dragChannelTune >= 0) {
        const RECT &rc = m_channelRects[m_dragChannelTune];
        float ny = 1.0f - (float)(y - (rc.top + 31)) / (float)((rc.bottom - 16) - (rc.top + 31));
        setParamFromUi(PARAM_CH1_OFFSET + m_dragChannelTune, ny);
        return;
    }

    if (m_activeMouseNote >= 0 && ptIn(m_keyboardRect, x, y)) {
        int key = std::clamp((int)((float)(x - m_keyboardRect.left) /
                  ((float)(m_keyboardRect.right - m_keyboardRect.left) / 24.0f)), 0, 23);
        int note = 48 + key;
        if (note != m_activeMouseNote) {
            m_engine->noteOff(m_activeMouseNote);
            m_activeMouseNote = note;
            m_engine->noteOn(m_activeMouseNote, 0.90f);
        }
        return;
    }

    /* Update hover highlight */
    int newHover = -1;
    for (const auto &kw : m_knobs) {
        if (ptIn(kw.bounds, x, y)) { newHover = kw.paramId; break; }
    }
    m_hoverParam = newHover;
}

void KupferEditorGui::onMouseUp()
{
    m_dragParam        = -1;
    m_draggingSpectrum = false;
    m_dragChannelTune  = -1;
    if (m_activeMouseNote >= 0 && m_engine) {
        m_engine->noteOff(m_activeMouseNote);
        m_activeMouseNote = -1;
    }
}

void KupferEditorGui::onDoubleClick(int x, int y)
{
    for (const auto &kw : m_knobs) {
        if (ptIn(kw.bounds, x, y)) {
            setParamFromUi(kw.paramId, kw.defaultNorm);
            return;
        }
    }
    for (int ch = 0; ch < KUPFER_NUM_FILTERS; ++ch) {
        if (ptIn(m_channelRects[ch], x, y)) {
            setParamFromUi(PARAM_CH1_OFFSET + ch, 0.5f);
            return;
        }
    }
}

void KupferEditorGui::onMouseWheel(int x, int y, int delta)
{
    float step = (delta > 0) ? 0.025f : -0.025f;
    for (const auto &kw : m_knobs) {
        if (ptIn(kw.bounds, x, y)) {
            setParamFromUi(kw.paramId, m_engine->getParamNormalized(kw.paramId) + step);
            return;
        }
    }
}

void KupferEditorGui::onKey(WPARAM vk, bool down)
{
    if (!m_engine) return;
    static const struct { WPARAM key; int note; } s_keymap[] = {
        { 'A', 60 }, { 'W', 61 }, { 'S', 62 }, { 'E', 63 }, { 'D', 64 },
        { 'F', 65 }, { 'T', 66 }, { 'G', 67 }, { 'Y', 68 }, { 'H', 69 },
        { 'U', 70 }, { 'J', 71 }, { 'K', 72 }, { 'O', 73 }, { 'L', 74 }, { 'P', 75 }
    };
    for (const auto &km : s_keymap) {
        if (km.key == vk) {
            if (down) m_engine->noteOn(km.note, 0.90f);
            else      m_engine->noteOff(km.note);
            return;
        }
    }
}
