/*
 * kupfer_gui.h - 60 FPS Direct2D + DirectWrite Hardware-Inspired Interactive UI
 *                for Waldorf AFB16 "KUPFER" (VST3 IPlugView, VST2 effEditOpen & Standalone)
 */

#ifndef KUPFER_GUI_H
#define KUPFER_GUI_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <functional>
#include "kupfer_dsp.h"

#define KUPFER_UI_WIDTH   1180
#define KUPFER_UI_HEIGHT   740

class KupferEditorGui {
public:
    using ParamChangeCallback = std::function<void(int paramId, float normVal)>;

    explicit KupferEditorGui(KupferDspEngine *engine, ParamChangeCallback hostNotify = nullptr);
    ~KupferEditorGui();

    bool open(HWND parentHwnd);
    void close();
    HWND getHwnd() const { return m_hwnd; }

    /* Message handling */
    static LRESULT CALLBACK WndProcStatic(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

private:
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    bool    ensureD2DResources();
    void    discardD2DResources();
    void    render();

    /* Mouse & Keyboard interaction */
    void onMouseDown(int x, int y, bool rightButton);
    void onMouseMove(int x, int y, WPARAM flags);
    void onMouseUp();
    void onDoubleClick(int x, int y);
    void onMouseWheel(int x, int y, int delta);
    void onKey(WPARAM vk, bool down);

    void setParamFromUi(int paramId, float normVal);

    struct KnobWidget {
        int         paramId;
        RECT        bounds;
        const char *shortLabel;
        float       defaultNorm;
    };

    void buildLayout();

    KupferDspEngine    *m_engine       = nullptr;
    ParamChangeCallback m_hostNotify;
    HWND                m_hwnd         = NULL;
    UINT_PTR            m_timerId      = 0;

    /* Opaque Direct2D / DirectWrite COM pointers (defined in kupfer_gui.cpp) */
    struct D2DContext;
    D2DContext         *m_d2d          = nullptr;

    /* Layout & Interaction State */
    std::vector<KnobWidget> m_knobs;
    RECT   m_presetPrevRect{};
    RECT   m_presetNameRect{};
    RECT   m_presetNextRect{};
    RECT   m_hwBadgeRect{};
    RECT   m_lockBadgeRect{};
    RECT   m_freezeBtnRect{};
    RECT   m_scaleBtnRect{};
    RECT   m_exciterBtnRect{};
    RECT   m_modeTabRects[ENGINE_MODE_COUNT]{};
    RECT   m_spectrumRect{};
    RECT   m_matrixGridRect{};
    RECT   m_channelRects[KUPFER_NUM_FILTERS]{};
    RECT   m_keyboardRect{};

    int    m_currentPreset     = 0;
    int    m_hoverParam        = -1;
    int    m_dragParam         = -1;
    bool   m_draggingSpectrum  = false;
    int    m_dragChannelTune   = -1;
    int    m_dragStartY        = 0;
    float  m_dragStartVal      = 0.0f;
    int    m_activeMouseNote   = -1;
    char   m_acrylicBanner[128]{};
    int    m_bannerHoldTicks   = 0;
};

#endif /* KUPFER_GUI_H */
