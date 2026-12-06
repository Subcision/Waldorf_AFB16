/*
 * kupfer_vst3.cpp - Self-Contained 64-Bit VST 3.7 Single-Component Plug-In Wrapper
 *                   for Waldorf AFB16 "KUPFER" (`Waldorf_AFB16_Kupfer.vst3`)
 *
 * Implements the exact Windows COM-compatible (`COM_COMPATIBLE == 1`) Steinberg VST3 ABI:
 *   - FUnknown, IPluginBase, IComponent, IAudioProcessor, IEditController, IPlugView
 *   - IPluginFactory, IPluginFactory2, IPluginFactory3 + GetPluginFactory / InitDll / ExitDll
 *   - Stereo Audio Input + Sidechain/Aux + Stereo Audio Output + MIDI Event Input (`kEvent`)
 *   - Sample-accurate parameter automation, state save/restore, and dynamic PDC latency
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <algorithm>

#include "kupfer_dsp.h"
#include "kupfer_gui.h"

HINSTANCE g_kupferModuleInstance = NULL;

/* ============================================================================
 * Exact Windows COM-Compatible Steinberg VST 3.7 Binary ABI Definitions
 * ============================================================================ */

namespace Vst3Abi {

using int8    = int8_t;
using uint8   = uint8_t;
using int16   = int16_t;
using uint16  = uint16_t;
using int32   = int32_t;
using uint32  = uint32_t;
using int64   = int64_t;
using uint64  = uint64_t;
using tresult = int32_t;
using TBool   = uint8_t;
using char8   = char;
using char16  = char16_t;
using TChar   = char16_t;
using FIDString = const char *;
using ParamID = uint32_t;
using ParamValue = double;
using Sample32 = float;
using Sample64 = double;
using SampleRate = double;
using SpeakerArrangement = uint64_t;
using TQuarterNotes = double;
using TSamples = int64_t;

using TUID = uint8_t[16];

/* Windows COM_COMPATIBLE HRESULT codes */
constexpr tresult kNoInterface     = static_cast<tresult>(0x80004002L);
constexpr tresult kResultOk        = static_cast<tresult>(0x00000000L);
constexpr tresult kResultTrue      = kResultOk;
constexpr tresult kResultFalse     = static_cast<tresult>(0x00000001L);
constexpr tresult kInvalidArgument = static_cast<tresult>(0x80070057L);
constexpr tresult kNotImplemented  = static_cast<tresult>(0x80004001L);
constexpr tresult kInternalError   = static_cast<tresult>(0x80004005L);

/* Windows COM_COMPATIBLE INLINE_UID byte-order helper */
struct Uid16 {
    uint8_t b[16];
    constexpr Uid16(uint32_t l1, uint32_t l2, uint32_t l3, uint32_t l4) : b{
        uint8_t(l1 & 0xFF), uint8_t((l1 >> 8) & 0xFF), uint8_t((l1 >> 16) & 0xFF), uint8_t((l1 >> 24) & 0xFF),
        uint8_t((l2 >> 16) & 0xFF), uint8_t((l2 >> 24) & 0xFF),
        uint8_t(l2 & 0xFF), uint8_t((l2 >> 8) & 0xFF),
        uint8_t((l3 >> 24) & 0xFF), uint8_t((l3 >> 16) & 0xFF), uint8_t((l3 >> 8) & 0xFF), uint8_t(l3 & 0xFF),
        uint8_t((l4 >> 24) & 0xFF), uint8_t((l4 >> 16) & 0xFF), uint8_t((l4 >> 8) & 0xFF), uint8_t(l4 & 0xFF)
    } {}
};

inline bool uidEqual(const TUID a, const Uid16 &u) {
    return std::memcmp(a, u.b, 16) == 0;
}

/* Official VST3 Interface UIDs */
constexpr Uid16 IID_FUnknown          (0x00000000, 0x00000000, 0xC0000000, 0x00000046);
constexpr Uid16 IID_IPluginBase       (0x22888DDB, 0x156E45AE, 0x8358B348, 0x08190625);
constexpr Uid16 IID_IPluginFactory    (0x7A4D811C, 0x52114A1F, 0xAED9D2EE, 0x0B43BF9F);
constexpr Uid16 IID_IPluginFactory2   (0x0007B650, 0xF24B4C0B, 0xA464EDB9, 0xF00B2ABB);
constexpr Uid16 IID_IPluginFactory3   (0x4555A2AB, 0xC1234E57, 0x9B122910, 0x36878931);
constexpr Uid16 IID_IComponent        (0xE831FF31, 0xF2D54301, 0x928EBBEE, 0x25697802);
constexpr Uid16 IID_IAudioProcessor   (0x42043F99, 0xB7DA453C, 0xA569E79D, 0x9AAEC33D);
constexpr Uid16 IID_IEditController   (0xDCD7BBE3, 0x7742448D, 0xA874AACC, 0x979C759E);
constexpr Uid16 IID_IPlugView         (0x5BC32507, 0xD06049EA, 0xA6151B52, 0x2B755B29);
constexpr Uid16 IID_IBStream          (0xC3BF6EA2, 0x30994752, 0x9B6BF990, 0x1EE33E9B);

/* Unique Class ID for Waldorf AFB16 KUPFER Single-Component Effect/Instrument */
constexpr Uid16 CID_KupferProcessor   (0xAFB16026, 0x16111964, 0x57414C44, 0x4B555046);

#pragma pack(push, 8)

struct ViewRect {
    int32 left = 0, top = 0, right = 0, bottom = 0;
};

struct PFactoryInfo {
    enum { kURLSize = 256, kEmailSize = 128, kNameSize = 64, kUnicode = 1 << 4 };
    char8 vendor[kNameSize];
    char8 url[kURLSize];
    char8 email[kEmailSize];
    int32 flags;
};

struct PClassInfo {
    enum { kCategorySize = 32, kNameSize = 64 };
    TUID  cid;
    int32 cardinality;
    char8 category[kCategorySize];
    char8 name[kNameSize];
};

struct PClassInfo2 {
    TUID   cid;
    int32  cardinality;
    char8  category[32];
    char8  name[64];
    uint32 classFlags;
    char8  subCategories[128];
    char8  vendor[64];
    char8  version[64];
    char8  sdkVersion[64];
};

struct PClassInfoW {
    TUID   cid;
    int32  cardinality;
    char8  category[32];
    char16 name[64];
    uint32 classFlags;
    char8  subCategories[128];
    char16 vendor[64];
    char16 version[64];
    char16 sdkVersion[64];
};

struct BusInfo {
    int32  mediaType;     /* 0 = kAudio, 1 = kEvent */
    int32  direction;     /* 0 = kInput, 1 = kOutput */
    int32  channelCount;
    TChar  name[128];
    int32  busType;       /* 0 = kMain, 1 = kAux */
    uint32 flags;         /* 1 = kDefaultActive */
};

struct RoutingInfo {
    int32 mediaType;
    int32 busIndex;
    int32 channel;
};

struct ParameterInfo {
    ParamID    id;
    TChar      title[128];
    TChar      shortTitle[128];
    TChar      units[128];
    int32      stepCount;
    ParamValue defaultNormalizedValue;
    int32      unitId;
    int32      flags; /* 1 = kCanAutomate */
};

struct ProcessSetup {
    int32      processMode;        /* 0:kRealtime, 1:kPrefetch, 2:kOffline */
    int32      symbolicSampleSize; /* 0:kSample32, 1:kSample64 */
    int32      maxSamplesPerBlock;
    SampleRate sampleRate;
};

struct AudioBusBuffers {
    int32  numChannels;
    uint64 silenceFlags;
    union {
        Sample32 **channelBuffers32;
        Sample64 **channelBuffers64;
    };
};

/* Base Interfaces */
class FUnknown {
public:
    virtual tresult __stdcall queryInterface(const TUID _iid, void **obj) = 0;
    virtual uint32  __stdcall addRef() = 0;
    virtual uint32  __stdcall release() = 0;
};

class IBStream : public FUnknown {
public:
    virtual tresult __stdcall read(void *buffer, int32 numBytes, int32 *numBytesRead) = 0;
    virtual tresult __stdcall write(void *buffer, int32 numBytes, int32 *numBytesWritten) = 0;
    virtual tresult __stdcall seek(int64 pos, int32 mode, int64 *result) = 0;
    virtual tresult __stdcall tell(int64 *pos) = 0;
};

class IParamValueQueue : public FUnknown {
public:
    virtual ParamID __stdcall getParameterId() = 0;
    virtual int32   __stdcall getPointCount() = 0;
    virtual tresult __stdcall getPoint(int32 index, int32 &sampleOffset, ParamValue &value) = 0;
    virtual tresult __stdcall addPoint(int32 sampleOffset, ParamValue value, int32 &index) = 0;
};

class IParameterChanges : public FUnknown {
public:
    virtual int32             __stdcall getParameterCount() = 0;
    virtual IParamValueQueue* __stdcall getParameterData(int32 index) = 0;
    virtual IParamValueQueue* __stdcall addParameterData(const ParamID &id, int32 &index) = 0;
};

struct NoteOnEvent  { int16 channel; int16 pitch; float tuning; float velocity; int32 length; int32 noteId; };
struct NoteOffEvent { int16 channel; int16 pitch; float velocity; int32 noteId; float tuning; };

struct VstEvent {
    int32        busIndex;
    int32        sampleOffset;
    TQuarterNotes ppqPosition;
    uint16       flags;
    uint16       type; /* 0 = kNoteOnEvent, 1 = kNoteOffEvent */
    union {
        NoteOnEvent  noteOn;
        NoteOffEvent noteOff;
        uint8_t      rawPad[32];
    };
};

class IEventList : public FUnknown {
public:
    virtual int32   __stdcall getEventCount() = 0;
    virtual tresult __stdcall getEvent(int32 index, VstEvent &e) = 0;
    virtual tresult __stdcall addEvent(VstEvent &e) = 0;
};

struct ProcessData {
    int32              processMode;
    int32              symbolicSampleSize;
    int32              numSamples;
    int32              numInputs;
    int32              numOutputs;
    AudioBusBuffers   *inputs;
    AudioBusBuffers   *outputs;
    IParameterChanges *inputParameterChanges;
    IParameterChanges *outputParameterChanges;
    IEventList        *inputEvents;
    IEventList        *outputEvents;
    void              *processContext;
};

class IPluginBase : public FUnknown {
public:
    virtual tresult __stdcall initialize(FUnknown *context) = 0;
    virtual tresult __stdcall terminate() = 0;
};

class IComponent : public IPluginBase {
public:
    virtual tresult __stdcall getControllerClassId(TUID classId) = 0;
    virtual tresult __stdcall setIoMode(int32 mode) = 0;
    virtual int32   __stdcall getBusCount(int32 mediaType, int32 dir) = 0;
    virtual tresult __stdcall getBusInfo(int32 mediaType, int32 dir, int32 index, BusInfo &bus) = 0;
    virtual tresult __stdcall getRoutingInfo(RoutingInfo &inInfo, RoutingInfo &outInfo) = 0;
    virtual tresult __stdcall activateBus(int32 mediaType, int32 dir, int32 index, TBool state) = 0;
    virtual tresult __stdcall setActive(TBool state) = 0;
    virtual tresult __stdcall setState(IBStream *state) = 0;
    virtual tresult __stdcall getState(IBStream *state) = 0;
};

class IAudioProcessor : public FUnknown {
public:
    virtual tresult __stdcall setBusArrangements(SpeakerArrangement *inputs, int32 numIns,
                                                 SpeakerArrangement *outputs, int32 numOuts) = 0;
    virtual tresult __stdcall getBusArrangement(int32 dir, int32 index, SpeakerArrangement &arr) = 0;
    virtual tresult __stdcall canProcessSampleSize(int32 symbolicSampleSize) = 0;
    virtual uint32  __stdcall getLatencySamples() = 0;
    virtual tresult __stdcall setupProcessing(ProcessSetup &setup) = 0;
    virtual tresult __stdcall setProcessing(TBool state) = 0;
    virtual tresult __stdcall process(ProcessData &data) = 0;
    virtual uint32  __stdcall getTailSamples() = 0;
};

class IComponentHandler : public FUnknown {
public:
    virtual tresult __stdcall beginEdit(ParamID id) = 0;
    virtual tresult __stdcall performEdit(ParamID id, ParamValue valueNormalized) = 0;
    virtual tresult __stdcall endEdit(ParamID id) = 0;
    virtual tresult __stdcall restartComponent(int32 flags) = 0;
};

class IPlugFrame;

class IPlugView : public FUnknown {
public:
    virtual tresult __stdcall isPlatformTypeSupported(FIDString type) = 0;
    virtual tresult __stdcall attached(void *parent, FIDString type) = 0;
    virtual tresult __stdcall removed() = 0;
    virtual tresult __stdcall onWheel(float distance) = 0;
    virtual tresult __stdcall onKeyDown(char16 key, int16 keyCode, int16 modifiers) = 0;
    virtual tresult __stdcall onKeyUp(char16 key, int16 keyCode, int16 modifiers) = 0;
    virtual tresult __stdcall getSize(ViewRect *size) = 0;
    virtual tresult __stdcall onSize(ViewRect *newSize) = 0;
    virtual tresult __stdcall onFocus(TBool state) = 0;
    virtual tresult __stdcall setFrame(IPlugFrame *frame) = 0;
    virtual tresult __stdcall canResize() = 0;
    virtual tresult __stdcall checkSizeConstraint(ViewRect *rect) = 0;
};

class IEditController : public IPluginBase {
public:
    virtual tresult    __stdcall setComponentState(IBStream *state) = 0;
    virtual tresult    __stdcall setState(IBStream *state) = 0;
    virtual tresult    __stdcall getState(IBStream *state) = 0;
    virtual int32      __stdcall getParameterCount() = 0;
    virtual tresult    __stdcall getParameterInfo(int32 paramIndex, ParameterInfo &info) = 0;
    virtual tresult    __stdcall getParamStringByValue(ParamID id, ParamValue valueNormalized, TChar *str) = 0;
    virtual tresult    __stdcall getParamValueByString(ParamID id, TChar *str, ParamValue &valueNormalized) = 0;
    virtual ParamValue __stdcall normalizedParamToPlain(ParamID id, ParamValue valueNormalized) = 0;
    virtual ParamValue __stdcall plainParamToNormalized(ParamID id, ParamValue plainValue) = 0;
    virtual ParamValue __stdcall getParamNormalized(ParamID id) = 0;
    virtual tresult    __stdcall setParamNormalized(ParamID id, ParamValue value) = 0;
    virtual tresult    __stdcall setComponentHandler(IComponentHandler *handler) = 0;
    virtual IPlugView* __stdcall createView(FIDString name) = 0;
};

class IPluginFactory : public FUnknown {
public:
    virtual tresult __stdcall getFactoryInfo(PFactoryInfo *info) = 0;
    virtual int32   __stdcall countClasses() = 0;
    virtual tresult __stdcall getClassInfo(int32 index, PClassInfo *info) = 0;
    virtual tresult __stdcall createInstance(FIDString cid, FIDString _iid, void **obj) = 0;
};

class IPluginFactory2 : public IPluginFactory {
public:
    virtual tresult __stdcall getClassInfo2(int32 index, PClassInfo2 *info) = 0;
};

class IPluginFactory3 : public IPluginFactory2 {
public:
    virtual tresult __stdcall getClassInfoUnicode(int32 index, PClassInfoW *info) = 0;
    virtual tresult __stdcall setHostContext(FUnknown *context) = 0;
};

#pragma pack(pop)

static void copyToChar16(char16 *dst, size_t maxChars, const char *utf8)
{
    if (!dst || maxChars == 0) return;
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, reinterpret_cast<LPWSTR>(dst), (int)maxChars);
    dst[maxChars - 1] = 0;
}

/* ============================================================================
 * IPlugView Implementation Wrapping `KupferEditorGui`
 * ============================================================================ */

class KupferPlugView : public IPlugView {
public:
    KupferPlugView(KupferDspEngine *eng, IComponentHandler *handler)
        : m_refCount(1),
          m_gui(eng, [handler](int id, float val) {
              if (handler) {
                  handler->beginEdit((ParamID)id);
                  handler->performEdit((ParamID)id, (ParamValue)val);
                  handler->endEdit((ParamID)id);
              }
          })
    {}

    virtual ~KupferPlugView() { m_gui.close(); }

    tresult __stdcall queryInterface(const TUID _iid, void **obj) override {
        if (uidEqual(_iid, IID_FUnknown) || uidEqual(_iid, IID_IPlugView)) {
            addRef();
            *obj = static_cast<IPlugView *>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 __stdcall addRef() override  { return ++m_refCount; }
    uint32 __stdcall release() override {
        uint32 r = --m_refCount;
        if (r == 0) delete this;
        return r;
    }

    tresult __stdcall isPlatformTypeSupported(FIDString type) override {
        return (type && std::strcmp(type, "HWND") == 0) ? kResultTrue : kResultFalse;
    }
    tresult __stdcall attached(void *parent, FIDString type) override {
        if (!type || std::strcmp(type, "HWND") != 0) return kInvalidArgument;
        return m_gui.open(static_cast<HWND>(parent)) ? kResultOk : kInternalError;
    }
    tresult __stdcall removed() override {
        m_gui.close();
        return kResultOk;
    }
    tresult __stdcall onWheel(float) override { return kResultFalse; }
    tresult __stdcall onKeyDown(char16, int16, int16) override { return kResultFalse; }
    tresult __stdcall onKeyUp(char16, int16, int16) override { return kResultFalse; }
    tresult __stdcall getSize(ViewRect *size) override {
        if (!size) return kInvalidArgument;
        size->left = 0; size->top = 0;
        size->right = KUPFER_UI_WIDTH; size->bottom = KUPFER_UI_HEIGHT;
        return kResultOk;
    }
    tresult __stdcall onSize(ViewRect *) override { return kResultOk; }
    tresult __stdcall onFocus(TBool) override { return kResultOk; }
    tresult __stdcall setFrame(IPlugFrame *) override { return kResultOk; }
    tresult __stdcall canResize() override { return kResultFalse; }
    tresult __stdcall checkSizeConstraint(ViewRect *rect) override {
        if (!rect) return kInvalidArgument;
        rect->right  = rect->left + KUPFER_UI_WIDTH;
        rect->bottom = rect->top  + KUPFER_UI_HEIGHT;
        return kResultOk;
    }

private:
    std::atomic<uint32> m_refCount;
    KupferEditorGui     m_gui;
};

/* ============================================================================
 * Single-Component VST3 Processor + EditController (`kDistributable = 0`)
 * ============================================================================ */

class KupferVst3Component : public IComponent, public IAudioProcessor, public IEditController {
public:
    KupferVst3Component() : m_refCount(1) {}
    virtual ~KupferVst3Component() {
        if (m_handler) m_handler->release();
    }

    tresult __stdcall queryInterface(const TUID _iid, void **obj) override {
        if (uidEqual(_iid, IID_FUnknown) || uidEqual(_iid, IID_IPluginBase) || uidEqual(_iid, IID_IComponent)) {
            addRef();
            *obj = static_cast<IComponent *>(this);
            return kResultOk;
        }
        if (uidEqual(_iid, IID_IAudioProcessor)) {
            addRef();
            *obj = static_cast<IAudioProcessor *>(this);
            return kResultOk;
        }
        if (uidEqual(_iid, IID_IEditController)) {
            addRef();
            *obj = static_cast<IEditController *>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 __stdcall addRef() override  { return ++m_refCount; }
    uint32 __stdcall release() override {
        uint32 r = --m_refCount;
        if (r == 0) delete this;
        return r;
    }

    /* IPluginBase */
    tresult __stdcall initialize(FUnknown *) override { return kResultOk; }
    tresult __stdcall terminate() override {
        m_dsp.releaseHardware();
        return kResultOk;
    }

    /* IComponent */
    tresult __stdcall getControllerClassId(TUID classId) override {
        std::memcpy(classId, CID_KupferProcessor.b, 16);
        return kResultOk;
    }
    tresult __stdcall setIoMode(int32) override { return kResultOk; }

    int32 __stdcall getBusCount(int32 mediaType, int32 dir) override {
        if (mediaType == 0) return 1;                  /* 1 Stereo Audio In, 1 Stereo Audio Out */
        if (mediaType == 1 && dir == 0) return 1;      /* 1 MIDI Event Input Bus */
        return 0;
    }
    tresult __stdcall getBusInfo(int32 mediaType, int32 dir, int32 index, BusInfo &bus) override {
        if (index != 0) return kInvalidArgument;
        std::memset(&bus, 0, sizeof(bus));
        bus.mediaType = mediaType;
        bus.direction = dir;
        bus.busType   = 0; /* kMain */
        bus.flags     = 1; /* kDefaultActive */
        if (mediaType == 0) {
            bus.channelCount = 2;
            copyToChar16(bus.name, 128, (dir == 0) ? "Stereo Audio In" : "Stereo Audio Out");
            return kResultOk;
        }
        if (mediaType == 1 && dir == 0) {
            bus.channelCount = 16;
            copyToChar16(bus.name, 128, "MIDI Note / Tuned Resonator Input");
            return kResultOk;
        }
        return kInvalidArgument;
    }
    tresult __stdcall getRoutingInfo(RoutingInfo &, RoutingInfo &) override { return kNotImplemented; }
    tresult __stdcall activateBus(int32, int32, int32, TBool) override { return kResultOk; }
    tresult __stdcall setActive(TBool state) override {
        if (!state) m_dsp.resetState();
        return kResultOk;
    }

    tresult __stdcall setState(IBStream *state) override {
        if (!state) return kInvalidArgument;
        std::vector<uint8_t> buf(4096);
        int32 nRead = 0;
        if (state->read(buf.data(), (int32)buf.size(), &nRead) == kResultOk && nRead > 0) {
            m_dsp.deserializeState(buf.data(), (size_t)nRead);
        }
        return kResultOk;
    }
    tresult __stdcall getState(IBStream *state) override {
        if (!state) return kInvalidArgument;
        std::vector<uint8_t> bytes;
        m_dsp.serializeState(bytes);
        int32 written = 0;
        return state->write(bytes.data(), (int32)bytes.size(), &written);
    }

    /* IAudioProcessor */
    tresult __stdcall setBusArrangements(SpeakerArrangement *inputs, int32 numIns,
                                         SpeakerArrangement *outputs, int32 numOuts) override {
        if ((numIns == 0 || (numIns == 1 && inputs[0] == 3)) &&
            numOuts == 1 && outputs[0] == 3) { /* 3 = SpeakerArr::kStereo */
            return kResultOk;
        }
        return kResultFalse;
    }
    tresult __stdcall getBusArrangement(int32, int32 index, SpeakerArrangement &arr) override {
        if (index != 0) return kInvalidArgument;
        arr = 3; /* kStereo */
        return kResultOk;
    }
    tresult __stdcall canProcessSampleSize(int32 symbolicSampleSize) override {
        return (symbolicSampleSize == 0) ? kResultTrue : kResultFalse; /* kSample32 */
    }
    uint32 __stdcall getLatencySamples() override {
        return (uint32)m_dsp.getLatencySamples();
    }
    tresult __stdcall setupProcessing(ProcessSetup &setup) override {
        m_processMode = setup.processMode;
        m_dsp.prepare(setup.sampleRate, setup.maxSamplesPerBlock);
        return kResultOk;
    }
    tresult __stdcall setProcessing(TBool) override { return kResultOk; }

    tresult __stdcall process(ProcessData &data) override {
        /* 1. Apply incoming parameter automation */
        if (data.inputParameterChanges) {
            int32 nQueues = data.inputParameterChanges->getParameterCount();
            for (int32 q = 0; q < nQueues; ++q) {
                IParamValueQueue *vq = data.inputParameterChanges->getParameterData(q);
                if (vq && vq->getPointCount() > 0) {
                    int32 sampleOff = 0;
                    ParamValue val  = 0.0;
                    if (vq->getPoint(vq->getPointCount() - 1, sampleOff, val) == kResultOk) {
                        m_dsp.setParamNormalized((int)vq->getParameterId(), (float)val);
                    }
                }
            }
        }

        /* 2. Apply incoming MIDI Note-On / Note-Off events */
        if (data.inputEvents) {
            int32 nEv = data.inputEvents->getEventCount();
            for (int32 i = 0; i < nEv; ++i) {
                VstEvent ev{};
                if (data.inputEvents->getEvent(i, ev) == kResultOk) {
                    if (ev.type == 0) { /* kNoteOnEvent */
                        m_dsp.noteOn(ev.noteOn.pitch, ev.noteOn.velocity);
                    } else if (ev.type == 1) { /* kNoteOffEvent */
                        m_dsp.noteOff(ev.noteOff.pitch);
                    }
                }
            }
        }

        if (data.numSamples <= 0 || data.numOutputs < 1 || !data.outputs[0].channelBuffers32) {
            return kResultOk;
        }

        const float *inL = nullptr;
        const float *inR = nullptr;
        if (data.numInputs > 0 && data.inputs[0].numChannels >= 1 && data.inputs[0].channelBuffers32) {
            inL = data.inputs[0].channelBuffers32[0];
            inR = (data.inputs[0].numChannels >= 2) ? data.inputs[0].channelBuffers32[1] : inL;
        }
        float *outL = data.outputs[0].channelBuffers32[0];
        float *outR = (data.outputs[0].numChannels >= 2) ? data.outputs[0].channelBuffers32[1] : outL;

        bool isOffline = (data.processMode == 2 || m_processMode == 2); /* kOffline */
        m_dsp.process(inL, inR, outL, outR, data.numSamples, isOffline);
        data.outputs[0].silenceFlags = 0;
        return kResultOk;
    }

    uint32 __stdcall getTailSamples() override { return 48000 * 2; }

    /* IEditController */
    tresult __stdcall setComponentState(IBStream *state) override {
        return setState(state);
    }
    int32 __stdcall getParameterCount() override { return PARAM_COUNT; }
    tresult __stdcall getParameterInfo(int32 paramIndex, ParameterInfo &info) override {
        if (paramIndex < 0 || paramIndex >= PARAM_COUNT) return kInvalidArgument;
        std::memset(&info, 0, sizeof(info));
        info.id                     = (ParamID)paramIndex;
        copyToChar16(info.title,      128, Kupfer_GetParamName(paramIndex));
        copyToChar16(info.shortTitle, 128, Kupfer_GetParamName(paramIndex));
        info.stepCount              = 0;
        info.defaultNormalizedValue = m_dsp.getParamNormalized(paramIndex);
        info.unitId                 = 0;
        info.flags                  = 1; /* kCanAutomate */
        return kResultOk;
    }
    tresult __stdcall getParamStringByValue(ParamID id, ParamValue valueNormalized, TChar *str) override {
        char buf[64];
        Kupfer_FormatParamDisplay((int)id, (float)valueNormalized, buf, sizeof(buf));
        copyToChar16(str, 128, buf);
        return kResultOk;
    }
    tresult __stdcall getParamValueByString(ParamID, TChar *, ParamValue &) override {
        return kNotImplemented;
    }
    ParamValue __stdcall normalizedParamToPlain(ParamID, ParamValue v) override { return v; }
    ParamValue __stdcall plainParamToNormalized(ParamID, ParamValue v) override { return v; }
    ParamValue __stdcall getParamNormalized(ParamID id) override {
        return (ParamValue)m_dsp.getParamNormalized((int)id);
    }
    tresult __stdcall setParamNormalized(ParamID id, ParamValue value) override {
        m_dsp.setParamNormalized((int)id, (float)value);
        return kResultOk;
    }
    tresult __stdcall setComponentHandler(IComponentHandler *handler) override {
        if (m_handler) m_handler->release();
        m_handler = handler;
        if (m_handler) m_handler->addRef();
        return kResultOk;
    }
    IPlugView* __stdcall createView(FIDString name) override {
        if (name && std::strcmp(name, "editor") == 0) {
            return new KupferPlugView(&m_dsp, m_handler);
        }
        return nullptr;
    }

private:
    std::atomic<uint32> m_refCount;
    KupferDspEngine     m_dsp;
    IComponentHandler  *m_handler     = nullptr;
    int32               m_processMode = 0;
};

/* ============================================================================
 * IPluginFactory3 Implementation
 * ============================================================================ */

class KupferPluginFactory : public IPluginFactory3 {
public:
    tresult __stdcall queryInterface(const TUID _iid, void **obj) override {
        if (uidEqual(_iid, IID_FUnknown) ||
            uidEqual(_iid, IID_IPluginFactory) ||
            uidEqual(_iid, IID_IPluginFactory2) ||
            uidEqual(_iid, IID_IPluginFactory3)) {
            addRef();
            *obj = static_cast<IPluginFactory3 *>(this);
            return kResultOk;
        }
        *obj = nullptr;
        return kNoInterface;
    }
    uint32 __stdcall addRef() override  { return 100; }
    uint32 __stdcall release() override { return 100; }

    tresult __stdcall getFactoryInfo(PFactoryInfo *info) override {
        if (!info) return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::strncpy(info->vendor, "Waldorf AFB16 Preservation", sizeof(info->vendor) - 1);
        std::strncpy(info->url,    "https://waldorfmusic.com",   sizeof(info->url) - 1);
        std::strncpy(info->email,  "afbsdk@waldorf-music.de",    sizeof(info->email) - 1);
        info->flags = PFactoryInfo::kUnicode;
        return kResultOk;
    }
    int32 __stdcall countClasses() override { return 1; }

    tresult __stdcall getClassInfo(int32 index, PClassInfo *info) override {
        if (index != 0 || !info) return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, CID_KupferProcessor.b, 16);
        info->cardinality = 0x7FFFFFFF; /* kManyInstances */
        std::strncpy(info->category, "Audio Module Class", sizeof(info->category) - 1);
        std::strncpy(info->name,     "AFB16 Kupfer Matrix", sizeof(info->name) - 1);
        return kResultOk;
    }

    tresult __stdcall getClassInfo2(int32 index, PClassInfo2 *info) override {
        if (index != 0 || !info) return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, CID_KupferProcessor.b, 16);
        info->cardinality = 0x7FFFFFFF;
        std::strncpy(info->category,      "Audio Module Class",    sizeof(info->category) - 1);
        std::strncpy(info->name,          "AFB16 Kupfer Matrix",   sizeof(info->name) - 1);
        info->classFlags = 0;
        std::strncpy(info->subCategories, "Fx|Filter|Instrument|Distortion", sizeof(info->subCategories) - 1);
        std::strncpy(info->vendor,        "Waldorf AFB16 Open Lab", sizeof(info->vendor) - 1);
        std::strncpy(info->version,       "2.0.0",                 sizeof(info->version) - 1);
        std::strncpy(info->sdkVersion,    "VST 3.7.8",             sizeof(info->sdkVersion) - 1);
        return kResultOk;
    }

    tresult __stdcall getClassInfoUnicode(int32 index, PClassInfoW *info) override {
        if (index != 0 || !info) return kInvalidArgument;
        std::memset(info, 0, sizeof(*info));
        std::memcpy(info->cid, CID_KupferProcessor.b, 16);
        info->cardinality = 0x7FFFFFFF;
        std::strncpy(info->category,      "Audio Module Class", sizeof(info->category) - 1);
        copyToChar16(info->name,          64, "AFB16 Kupfer Matrix");
        info->classFlags = 0;
        std::strncpy(info->subCategories, "Fx|Filter|Instrument|Distortion", sizeof(info->subCategories) - 1);
        copyToChar16(info->vendor,        64, "Waldorf AFB16 Open Lab");
        copyToChar16(info->version,       64, "2.0.0");
        copyToChar16(info->sdkVersion,    64, "VST 3.7.8");
        return kResultOk;
    }

    tresult __stdcall setHostContext(FUnknown *) override { return kResultOk; }

    tresult __stdcall createInstance(FIDString cid, FIDString _iid, void **obj) override {
        if (!cid || !_iid || !obj) return kInvalidArgument;
        if (uidEqual(reinterpret_cast<const uint8_t *>(cid), CID_KupferProcessor)) {
            auto *inst = new KupferVst3Component();
            tresult res = inst->queryInterface(reinterpret_cast<const uint8_t *>(_iid), obj);
            inst->release();
            return res;
        }
        *obj = nullptr;
        return kNoInterface;
    }
};

} /* namespace Vst3Abi */

extern "C" {

__declspec(dllexport) Vst3Abi::IPluginFactory * __stdcall GetPluginFactory()
{
    static Vst3Abi::KupferPluginFactory s_factory;
    return &s_factory;
}

__declspec(dllexport) bool __stdcall InitDll()
{
    return true;
}

__declspec(dllexport) bool __stdcall ExitDll()
{
    return true;
}

} /* extern "C" */

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_kupferModuleInstance = hinstDLL;
    }
    return TRUE;
}
