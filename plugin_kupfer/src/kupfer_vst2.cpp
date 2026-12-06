/*
 * kupfer_vst2.cpp - Clean-Room 64-Bit VST 2.4 Plug-In Wrapper (`Waldorf_AFB16_Kupfer_VST2.dll`)
 *
 * Exports both `VSTPluginMain` and `main` using clean-room open-compatible VST2 ABI structs.
 * Supports:
 *   - Stereo In / Stereo Out (`processReplacing`)
 *   - Embedded 60 FPS Direct2D GUI (`effEditGetRect`, `effEditOpen`, `effEditClose`)
 *   - Real-time MIDI Note-On / Note-Off / Pitch-Bend (`effProcessEvents`)
 *   - 16 Built-in Factory Programs + Binary Chunk State Save/Load (`effGetChunk` / `effSetChunk`)
 *   - Offline render detection (`audioMasterGetCurrentProcessLevel == 4` -> `AFBSetBlocking(1)`)
 */

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <cstring>
#include <cstdio>
#include <algorithm>

#include "kupfer_dsp.h"
#include "kupfer_gui.h"

HINSTANCE g_kupferModuleInstance = NULL;

/* Clean-room VST 2.4 ABI constants & structs */
using VstIntPtr = intptr_t;
using VstInt32  = int32_t;

struct Vst2Effect;
using HostCallbackProc   = VstIntPtr (__cdecl *)(Vst2Effect *fx, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt);
using DispatcherProc     = VstIntPtr (__cdecl *)(Vst2Effect *fx, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt);
using ProcessProc        = void      (__cdecl *)(Vst2Effect *fx, float **inputs, float **outputs, VstInt32 sampleFrames);
using SetParameterProc   = void      (__cdecl *)(Vst2Effect *fx, VstInt32 index, float parameter);
using GetParameterProc   = float     (__cdecl *)(Vst2Effect *fx, VstInt32 index);

struct Vst2Rect { int16_t top, left, bottom, right; };

struct Vst2MidiEvent {
    VstInt32 type;          /* 1 = MidiType */
    VstInt32 byteSize;
    VstInt32 deltaFrames;
    VstInt32 flags;
    VstInt32 noteLength;
    VstInt32 noteOffset;
    char     midiData[4];
    char     detune;
    char     noteOffVelocity;
    char     reserved1;
    char     reserved2;
};

struct Vst2Events {
    VstInt32       numEvents;
    VstIntPtr      reserved;
    Vst2MidiEvent *events[2];
};

struct Vst2Effect {
    VstInt32         magic;             /* 'VstP' = 0x56737450 */
    DispatcherProc   dispatcher;
    ProcessProc      processDeprecated;
    SetParameterProc setParameter;
    GetParameterProc getParameter;
    VstInt32         numPrograms;
    VstInt32         numParams;
    VstInt32         numInputs;
    VstInt32         numOutputs;
    VstInt32         flags;
    VstIntPtr        resvd1;
    VstIntPtr        resvd2;
    VstInt32         initialDelay;
    VstInt32         realQualities;
    VstInt32         offQualities;
    float            ioRatio;
    void            *object;
    void            *user;
    VstInt32         uniqueID;          /* 'AK16' */
    VstInt32         version;
    ProcessProc      processReplacing;
    ProcessProc      processDoubleReplacing;
    char             future[56];
};

enum Vst2Opcodes {
    opOpen              = 0,
    opClose             = 1,
    opSetProgram        = 2,
    opGetProgram        = 3,
    opSetProgramName    = 4,
    opGetProgramName    = 5,
    opGetParamLabel     = 6,
    opGetParamDisplay   = 7,
    opGetParamName      = 8,
    opSetSampleRate     = 10,
    opSetBlockSize      = 11,
    opMainsChanged      = 12,
    opEditGetRect       = 13,
    opEditOpen          = 14,
    opEditClose         = 15,
    opGetChunk          = 23,
    opSetChunk          = 24,
    opProcessEvents     = 25,
    opCanBeAutomated    = 26,
    opGetProgramNameIx  = 29,
    opGetEffectName     = 45,
    opGetVendorString   = 47,
    opGetProductString  = 48,
    opGetVendorVersion  = 49,
    opCanDo             = 51,
    opGetVstVersion     = 58
};

struct KupferVst2Instance {
    Vst2Effect          aeffect{};
    HostCallbackProc    hostCb = nullptr;
    KupferDspEngine     dsp;
    KupferEditorGui    *gui    = nullptr;
    Vst2Rect            rect   = { 0, 0, KUPFER_UI_HEIGHT, KUPFER_UI_WIDTH };
    int                 curProgram = 0;
    std::vector<uint8_t> chunkBuf;

    explicit KupferVst2Instance(HostCallbackProc cb) : hostCb(cb) {
        gui = new KupferEditorGui(&dsp, [this](int id, float val) {
            if (hostCb) hostCb(&aeffect, 0 /* audioMasterAutomate */, id, 0, nullptr, val);
        });
    }
    ~KupferVst2Instance() {
        delete gui;
    }
};

static VstIntPtr __cdecl kupfer_dispatcher(
    Vst2Effect *fx, VstInt32 opcode, VstInt32 index, VstIntPtr value, void *ptr, float opt)
{
    auto *inst = static_cast<KupferVst2Instance *>(fx->object);
    if (!inst) return 0;

    switch (opcode) {
        case opClose:
            inst->gui->close();
            inst->dsp.releaseHardware();
            delete inst;
            return 1;

        case opSetProgram:
            inst->curProgram = std::clamp((int)value, 0, 15);
            inst->dsp.loadPreset(inst->curProgram);
            return 1;

        case opGetProgram:
            return inst->curProgram;

        case opGetProgramName:
            if (ptr) {
                int cnt = 0;
                const KupferPreset *pr = Kupfer_GetPresets(&cnt);
                std::strncpy((char *)ptr, pr[inst->curProgram % cnt].name, 23);
                ((char *)ptr)[23] = '\0';
            }
            return 1;

        case opGetProgramNameIx:
            if (ptr && index >= 0 && index < 16) {
                const KupferPreset *pr = Kupfer_GetPresets(nullptr);
                std::strncpy((char *)ptr, pr[index].name, 23);
                ((char *)ptr)[23] = '\0';
                return 1;
            }
            return 0;

        case opGetParamName:
            if (ptr) {
                std::strncpy((char *)ptr, Kupfer_GetParamName(index), 23);
                ((char *)ptr)[23] = '\0';
            }
            return 1;

        case opGetParamDisplay:
            if (ptr) {
                Kupfer_FormatParamDisplay(index, inst->dsp.getParamNormalized(index), (char *)ptr, 24);
            }
            return 1;

        case opGetParamLabel:
            if (ptr) ((char *)ptr)[0] = '\0';
            return 1;

        case opSetSampleRate:
            inst->dsp.prepare((double)opt, 1024);
            return 1;

        case opSetBlockSize:
            inst->dsp.prepare(48000.0, (int)value);
            return 1;

        case opMainsChanged:
            if (!value) inst->dsp.resetState();
            return 1;

        case opEditGetRect:
            if (ptr) *(Vst2Rect **)ptr = &inst->rect;
            return 1;

        case opEditOpen:
            return inst->gui->open((HWND)ptr) ? 1 : 0;

        case opEditClose:
            inst->gui->close();
            return 1;

        case opGetChunk:
            if (ptr) {
                inst->dsp.serializeState(inst->chunkBuf);
                *(void **)ptr = inst->chunkBuf.data();
                return (VstIntPtr)inst->chunkBuf.size();
            }
            return 0;

        case opSetChunk:
            if (ptr && value > 0) {
                return inst->dsp.deserializeState((const uint8_t *)ptr, (size_t)value) ? 1 : 0;
            }
            return 0;

        case opProcessEvents: {
            auto *evs = static_cast<const Vst2Events *>(ptr);
            if (evs) {
                for (int i = 0; i < evs->numEvents; ++i) {
                    const Vst2MidiEvent *me = evs->events[i];
                    if (me && me->type == 1) {
                        uint8_t st = (uint8_t)me->midiData[0] & 0xF0;
                        uint8_t d1 = (uint8_t)me->midiData[1] & 0x7F;
                        uint8_t d2 = (uint8_t)me->midiData[2] & 0x7F;
                        if (st == 0x90 && d2 > 0) {
                            inst->dsp.noteOn(d1, (float)d2 / 127.0f);
                        } else if (st == 0x80 || (st == 0x90 && d2 == 0)) {
                            inst->dsp.noteOff(d1);
                        } else if (st == 0xE0) {
                            int bend = ((int)d2 << 7) | (int)d1;
                            inst->dsp.setPitchBend(((float)(bend - 8192) / 8192.0f) * 2.0f);
                        }
                    }
                }
            }
            return 1;
        }

        case opCanBeAutomated:
            return 1;

        case opGetEffectName:
        case opGetProductString:
            if (ptr) std::strcpy((char *)ptr, "AFB16 Kupfer Matrix");
            return 1;

        case opGetVendorString:
            if (ptr) std::strcpy((char *)ptr, "Waldorf AFB16 Open Lab");
            return 1;

        case opGetVendorVersion:
            return 2000;

        case opCanDo:
            if (ptr && (std::strcmp((const char *)ptr, "receiveVstEvents") == 0 ||
                        std::strcmp((const char *)ptr, "receiveVstMidiEvent") == 0)) {
                return 1;
            }
            return 0;

        case opGetVstVersion:
            return 2400;

        default:
            break;
    }
    return 0;
}

static void __cdecl kupfer_process_replacing(
    Vst2Effect *fx, float **inputs, float **outputs, VstInt32 sampleFrames)
{
    auto *inst = static_cast<KupferVst2Instance *>(fx->object);
    if (!inst || !outputs) return;

    bool isOffline = false;
    if (inst->hostCb) {
        /* audioMasterGetCurrentProcessLevel == 23; return 4 == kVstProcessLevelOffline (exact Waldorf VST check!) */
        VstIntPtr lvl = inst->hostCb(fx, 23, 0, 0, nullptr, 0.0f);
        isOffline = (lvl == 4);
    }

    const float *inL = (inputs && inputs[0]) ? inputs[0] : nullptr;
    const float *inR = (inputs && inputs[1]) ? inputs[1] : inL;
    inst->dsp.process(inL, inR, outputs[0], outputs[1], sampleFrames, isOffline);
    fx->initialDelay = inst->dsp.getLatencySamples();
}

static void __cdecl kupfer_set_param(Vst2Effect *fx, VstInt32 index, float parameter)
{
    auto *inst = static_cast<KupferVst2Instance *>(fx->object);
    if (inst) inst->dsp.setParamNormalized(index, parameter);
}

static float __cdecl kupfer_get_param(Vst2Effect *fx, VstInt32 index)
{
    auto *inst = static_cast<KupferVst2Instance *>(fx->object);
    return inst ? inst->dsp.getParamNormalized(index) : 0.0f;
}

extern "C" {

__declspec(dllexport) Vst2Effect * __cdecl VSTPluginMain(HostCallbackProc audioMaster)
{
    if (!audioMaster) return nullptr;
    auto *inst = new KupferVst2Instance(audioMaster);
    Vst2Effect &e = inst->aeffect;
    std::memset(&e, 0, sizeof(e));
    e.magic            = 0x56737450; /* 'VstP' */
    e.dispatcher       = kupfer_dispatcher;
    e.setParameter     = kupfer_set_param;
    e.getParameter     = kupfer_get_param;
    e.numPrograms      = 16;
    e.numParams        = PARAM_COUNT;
    e.numInputs        = 2;
    e.numOutputs       = 2;
    /* effFlagsHasEditor (1) | effFlagsCanReplacing (16) | effFlagsProgramChunks (32) */
    e.flags            = (1 << 0) | (1 << 4) | (1 << 5);
    e.ioRatio          = 1.0f;
    e.object           = inst;
    e.uniqueID         = 0x414B3136; /* 'AK16' */
    e.version          = 2000;
    e.processReplacing = kupfer_process_replacing;
    return &e;
}

__declspec(dllexport) Vst2Effect * __cdecl main_plugin(HostCallbackProc audioMaster)
{
    return VSTPluginMain(audioMaster);
}

} /* extern "C" */

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID)
{
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_kupferModuleInstance = hinstDLL;
    }
    return TRUE;
}
