#pragma once
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <limits>
#include <cstdio>
#include "Canvas.h"
#include <SDL.h>
#include <mutex>

#include <functional>
inline std::function<void(const float*, int)> g_AudioRecordHook = nullptr;

struct AudioVoice {
    float freq;
    float volume;
    int waveType;
};

struct AudioEngine {
    static inline std::mutex mtx;
    static inline std::vector<AudioVoice> activeVoices;
    static inline float phases[8] = {0};
    static inline float curVols[8] = {0};
    static inline float curFreqs[8] = {0};
    static inline SDL_AudioDeviceID dev = 0;

    static void ClearFrameVoices() {
        std::lock_guard<std::mutex> lock(mtx);
        activeVoices.clear();
    }

    static void PushVoice(float f, float vol, int wType) {
        std::lock_guard<std::mutex> lock(mtx);
        if (activeVoices.size() < 8) {
            activeVoices.push_back({std::clamp(f, 20.0f, 8000.0f), std::clamp(vol, 0.0f, 1.0f) * 0.22f, wType});
        }
    }

    static void Callback(void*, Uint8* stream, int len) {
        float* out = reinterpret_cast<float*>(stream);
        int samples = len / (int)sizeof(float);
        const float sr = 44100.0f;

        std::vector<AudioVoice> voicesCopy;
        {
            std::lock_guard<std::mutex> lock(mtx);
            voicesCopy = activeVoices;
        }

        for (int i = 0; i < samples; ++i) {
            float mix = 0.0f;
            for (size_t v = 0; v < 8; ++v) {
                float targetVol  = (v < voicesCopy.size()) ? voicesCopy[v].volume : 0.0f;
                float targetFreq = (v < voicesCopy.size()) ? voicesCopy[v].freq   : curFreqs[v];
                int wType        = (v < voicesCopy.size()) ? voicesCopy[v].waveType : 0;

                if (curFreqs[v] <= 1.0f) curFreqs[v] = targetFreq;

                // De-click (~3 мс) убирает щелчки при резком включении/выключении Gate и смене нот
                curVols[v]  += (targetVol - curVols[v]) * 0.008f;
                curFreqs[v] += (targetFreq - curFreqs[v]) * 0.02f;

                if (curVols[v] > 1e-5f) {
                    float ph = phases[v];
                    float s = 0.0f;
                    if (wType == 0) s = std::sin(ph * 6.2831853f);
                    else if (wType == 1) s = (ph < 0.5f) ? 1.0f : -1.0f;
                    else if (wType == 2) s = (ph < 0.5f) ? (ph * 4.0f - 1.0f) : (3.0f - ph * 4.0f);
                    else s = ph * 2.0f - 1.0f;

                    mix += s * curVols[v];
                    ph += curFreqs[v] / sr;
                    if (ph >= 1.0f) ph -= std::floor(ph);
                    phases[v] = ph;
                }
            }
            // Мягкий аналоговый лимитер предотвращает хрип при суммировании голосов
            out[i] = std::tanh(mix);
        }
        if (g_AudioRecordHook) {
            g_AudioRecordHook(out, samples);
        }
    }

    static void Init() {
        SDL_AudioSpec want{}, have{};
        want.freq = 44100;
        want.format = AUDIO_F32SYS;
        want.channels = 1;
        want.samples = 512;
        want.callback = Callback;
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev != 0) SDL_PauseAudioDevice(dev, 0);
    }

    static void Shutdown() {
        if (dev != 0) {
            SDL_CloseAudioDevice(dev);
            dev = 0;
        }
    }
};

using FloatList = std::vector<float>;
using StringList = std::vector<std::string>;

struct ThemePalette {
    uint32_t canvasBg;
    uint32_t gridDot;
    uint32_t nodeShadow;
    uint32_t nodeHeader;
    uint32_t nodeHeaderText;
    uint32_t nodeInBg;
    uint32_t nodeOutBg;
    uint32_t nodeBorder;
    uint32_t nodeText;
    uint32_t nodeSubText;
    uint32_t inputBoxBg;
    uint32_t uiPanelBg;
    uint32_t uiHoverBg;
    uint32_t uiBorder;
    uint32_t uiText;
};

inline ThemePalette GetTheme(bool isLight) {
    if (isLight) {
        return {
            0xFFE2E2DF,
            0xFFC8C8C4,
            0xFFBEBEBA,
            0xFF3E3D3A,
            0xFFFFFFFF,
            0xFFDBD8D0,
            0xFFCECBC2,
            0xFF9E9B93,
            0xFF222220,
            0xFF5C5A54,
            0xFFEBE9E4,
            0xFFF2F1ED,
            0xFFE0DFDA,
            0xFFB5B4AE,
            0xFF1F1F1D
        };
    }
    return {
        0xFF0A0B0D,
        0xFF282C34,
        0xFF050507,
        0xFF232730,
        0xFFFFFFFF,
        0xFF16191F,
        0xFF1E222A,
        0xFF323742,
        0xFFE2E8F0,
        0xFF94A3B8,
        0xFF0E1014,
        0xFF14161A,
        0xFF262A33,
        0xFF2E333D,
        0xFFFFFFFF
    };
}

struct Camera {
    float x = 0.0f;
    float y = 0.0f;
    float zoom = 1.0f;

    int ToScreenX(float wx) const { return (int)std::round(wx * zoom + x); }
    int ToScreenY(float wy) const { return (int)std::round(wy * zoom + y); }
    float ToWorldX(int sx) const { return (sx - x) / zoom; }
    float ToWorldY(int sy) const { return (sy - y) / zoom; }
};

enum class PinDataType { Number, Bool, Array, Point, Layer };

struct Pin {
    std::string name;
    PinDataType dataType = PinDataType::Number;
    FloatList data;
};

struct Link {
    int fromNode;
    int fromPin;
    int toNode;
    int toPin;
};

struct GeomItem {
    int kind;
    FloatList pts;
    uint32_t color;
    std::string label;
};

using GeomItemList = std::vector<GeomItem>;

inline std::string FormatNum(float v) {
    if (std::isinf(v)) return "INF";
    if (std::isnan(v)) return "NAN";
    char buf[32];
    if (std::abs(v) >= 1e9f) {
        std::snprintf(buf, sizeof(buf), "%.2e", v);
    } else if (std::abs(v - std::round(v)) < 1e-4f) {
        std::snprintf(buf, sizeof(buf), "%lld", (long long)std::round(v));
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f", v);
    }
    return buf;
}

struct ExprEval {
    const char* s = "";
    float a = 0, b = 0, c = 0, d = 0, t = 0, trig = 0;

    void Skip() { while (*s == ' ' || *s == '\t') ++s; }

    bool Match(const char* kw) {
        Skip();
        const char* p = s;
        while (*kw) {
            if (*p != *kw) return false;
            ++p; ++kw;
        }
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_') return false;
        s = p;
        return true;
    }

    float ParseExpr() {
        float v = ParseTerm();
        while (true) {
            Skip();
            if (*s == '+') { ++s; v += ParseTerm(); }
            else if (*s == '-') { ++s; v -= ParseTerm(); }
            else break;
        }
        return v;
    }

    float ParseTerm() {
        float v = ParseFactor();
        while (true) {
            Skip();
            if (*s == '*') { ++s; v *= ParseFactor(); }
            else if (*s == '/') { ++s; float den = ParseFactor(); v = (std::abs(den) > 1e-7f) ? (v / den) : 0.0f; }
            else if (*s == '%') { ++s; float den = ParseFactor(); v = (std::abs(den) > 1e-7f) ? std::fmod(v, den) : 0.0f; }
            else break;
        }
        return v;
    }

    float ParseFactor() {
        Skip();
        if (*s == '+') { ++s; return ParseFactor(); }
        if (*s == '-') { ++s; return -ParseFactor(); }
        if (*s == '(') {
            ++s;
            float v = ParseExpr();
            Skip();
            if (*s == ')') ++s;
            return v;
        }
        if ((*s >= '0' && *s <= '9') || *s == '.') {
            char* end = nullptr;
            float v = std::strtof(s, &end);
            if (end > s) { s = end; return v; }
        }
        if (Match("sin"))   { float x = ParseArg1(); return std::sin(x); }
        if (Match("cos"))   { float x = ParseArg1(); return std::cos(x); }
        if (Match("abs"))   { float x = ParseArg1(); return std::abs(x); }
        if (Match("sqrt"))  { float x = ParseArg1(); return x > 0.0f ? std::sqrt(x) : 0.0f; }
        if (Match("floor")) { float x = ParseArg1(); return std::floor(x); }
        if (Match("min"))   { auto [x, y] = ParseArg2(); return std::min(x, y); }
        if (Match("max"))   { auto [x, y] = ParseArg2(); return std::max(x, y); }
        if (Match("mod"))   { auto [x, y] = ParseArg2(); return std::abs(y) > 1e-7f ? std::fmod(x, y) : 0.0f; }
        if (Match("step"))  { auto [edge, x] = ParseArg2(); return x >= edge ? 1.0f : 0.0f; }
        if (Match("clamp")) { auto [x, lo, hi] = ParseArg3(); return std::clamp(x, lo, hi); }
        if (Match("mix"))   { auto [x, y, k] = ParseArg3(); return x + (y - x) * k; }
        if (Match("PI"))    return 3.14159265f;
        if (Match("TAU"))   return 6.28318530f;
        if (Match("trig"))  return trig;
        if (Match("a"))     return a;
        if (Match("b"))     return b;
        if (Match("c"))     return c;
        if (Match("d"))     return d;
        if (Match("t"))     return t;
        if (*s) ++s;
        return 0.0f;
    }

    float ParseArg1() {
        Skip(); if (*s == '(') ++s;
        float x = ParseExpr();
        Skip(); if (*s == ')') ++s;
        return x;
    }
    std::pair<float, float> ParseArg2() {
        Skip(); if (*s == '(') ++s;
        float x = ParseExpr(); Skip(); if (*s == ',') ++s;
        float y = ParseExpr(); Skip(); if (*s == ')') ++s;
        return {x, y};
    }
    std::tuple<float, float, float> ParseArg3() {
        Skip(); if (*s == '(') ++s;
        float x = ParseExpr(); Skip(); if (*s == ',') ++s;
        float y = ParseExpr(); Skip(); if (*s == ',') ++s;
        float z = ParseExpr(); Skip(); if (*s == ')') ++s;
        return {x, y, z};
    }
};

class BaseNode {
public:
    std::string title;
    float x, y, w, h;
    uint32_t accentColor;
    std::vector<Pin> inputs;
    std::vector<Pin> outputs;
    bool isSelected = false;
    float animAlpha = 0.0f;
    bool isDeleting = false;
    bool compactRowMode = false;

    bool hasBreakpoint = false;
    bool isBreakHit = false;
    float prevInputSig = 0.0f;

    BaseNode(const std::string& t, float x, float y, float w, float h, uint32_t accent = 0xFFD71921)
        : title(t), x(x), y(y), w(w), h(h), accentColor(accent) {}

    virtual ~BaseNode() = default;

    void AddInput(const std::string& name, PinDataType type = PinDataType::Number) {
        inputs.push_back({name, type, {}});
        UpdateAutoHeight();
    }

    void AddOutput(const std::string& name, PinDataType type = PinDataType::Number) {
        outputs.push_back({name, type, {}});
        UpdateAutoHeight();
    }

    void UpdateAutoHeight() {
        if (compactRowMode) {
            if (h < 64.0f) h = 64.0f;
            return;
        }
        size_t maxPins = std::max(inputs.size(), outputs.size());
        float minH = 32.0f + maxPins * 26.0f + 10.0f;
        if (h < minH) h = std::ceil(minH / 16.0f) * 16.0f;
    }

    static uint32_t GetPinColor(PinDataType t, bool isLight = false) {
        if (t == PinDataType::Bool)  return 0xFFD71921;
        if (t == PinDataType::Array) return 0xFF64748B;
        if (t == PinDataType::Point) return 0xFFD97706;
        if (t == PinDataType::Layer) return 0xFF059669;
        return isLight ? 0xFF3E3D3A : 0xFFE2E8F0;
    }

    void GetInputPos(int index, float& px, float& py) const {
        px = x;
        py = y + 44.0f + index * 26.0f;
    }

    void GetOutputPos(int index, float& px, float& py) const {
        px = x + w;
        py = y + 44.0f + index * 26.0f;
    }

    virtual void Process(float time) {}
    virtual bool OnMouseDown(float lx, float ly) { return false; }
    virtual void OnMouseDrag(float lx, float ly) {}
    virtual void OnMouseUp() {}
    virtual void OnTextInput(char ch) {}
    virtual void OnBackspace() {}
    virtual void OnFocusLost() {}

    virtual StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const { return {}; }
    virtual void OnSettingAction(int idx) {}
    virtual void ApplySettingValue(int idx, float newVal) {}

    virtual void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) {}

    virtual void Draw(Canvas& c, const Camera& cam, bool highlight, const ThemePalette& baseTh, bool isLight) {
        float a = std::clamp(animAlpha, 0.0f, 1.0f);
        if (a <= 0.01f) return;

        auto Blend = [&](uint32_t target, uint32_t bg) -> uint32_t {
            if (a >= 0.99f) return target;
            int r0 = (bg >> 16) & 0xFF, g0 = (bg >> 8) & 0xFF, b0 = bg & 0xFF;
            int r1 = (target >> 16) & 0xFF, g1 = (target >> 8) & 0xFF, b1 = target & 0xFF;
            int r = r0 + (int)((r1 - r0) * a);
            int g = g0 + (int)((g1 - g0) * a);
            int b = b0 + (int)((b1 - b0) * a);
            return 0xFF000000 | (r << 16) | (g << 8) | b;
        };

        ThemePalette th = baseTh;
        if (a < 0.99f) {
            th.nodeShadow     = Blend(baseTh.nodeShadow,     baseTh.canvasBg);
            th.nodeHeader     = Blend(baseTh.nodeHeader,     baseTh.canvasBg);
            th.nodeHeaderText = Blend(baseTh.nodeHeaderText, baseTh.nodeHeader);
            th.nodeInBg       = Blend(baseTh.nodeInBg,       baseTh.canvasBg);
            th.nodeOutBg      = Blend(baseTh.nodeOutBg,      baseTh.canvasBg);
            th.nodeBorder     = Blend(baseTh.nodeBorder,     baseTh.canvasBg);
            th.nodeText       = Blend(baseTh.nodeText,       baseTh.nodeInBg);
            th.nodeSubText    = Blend(baseTh.nodeSubText,    baseTh.nodeInBg);
            th.inputBoxBg     = Blend(baseTh.inputBoxBg,     baseTh.nodeInBg);
            th.uiText         = Blend(baseTh.uiText,         baseTh.nodeInBg);
        }

        float popScale = 0.92f + 0.08f * a;
        float effZoom = cam.zoom * popScale;
        float cxW = x + w * 0.5f;
        float cyW = y + h * 0.5f;

        int sw = (int)std::round(w * effZoom);
        int sh = (int)std::round(h * effZoom);
        int sx = cam.ToScreenX(cxW) - sw / 2;
        int sy = cam.ToScreenY(cyW) - sh / 2;
        int headH = (int)std::round(28.0f * effZoom);

        c.FillRect(sx + 3, sy + 3, sw, sh, th.nodeShadow);
        c.FillRect(sx, sy + headH, sw, sh - headH, th.nodeInBg);

        if (!outputs.empty() && !compactRowMode) {
            int outColW = std::min((int)std::round(68.0f * effZoom), sw / 2);
            c.FillRect(sx + sw - outColW, sy + headH, outColW, sh - headH, th.nodeOutBg);
            c.FillRect(sx + sw - outColW, sy + headH, 1, sh - headH, th.nodeBorder);
        }
        c.FillRect(sx, sy, sw, headH, th.nodeHeader);
        uint32_t borderCol = isBreakHit ? 0xFFD71921 : (highlight ? 0xFF3B82F6 : th.nodeBorder);
        c.DrawRect(sx, sy, sw, sh, borderCol);
        // Заголовок масштабируется вместе с нодом (effZoom) и обрезается по ширине рамки
        if (effZoom >= 0.35f) {
            int padX = (int)std::round(8.0f * effZoom);
            int padY = (int)std::round(8.0f * effZoom);
            int maxTitleW = sw - padX * 2 - (hasBreakpoint ? (int)std::round(14.0f * effZoom) : 0);
            std::string drawTitle = title;
            while (!drawTitle.empty() && c.MeasureTextWidthScaled(drawTitle, effZoom) > maxTitleW) {
                drawTitle.pop_back();
            }
            c.DrawTextScaled(sx + padX, sy + padY, drawTitle, th.nodeHeaderText, effZoom);
            if (hasBreakpoint) {
                int br = std::max(2, (int)std::round((isBreakHit ? 5.0f : 4.0f) * effZoom));
                c.FillCircle(sx + sw - (int)std::round(12.0f * effZoom), sy + headH / 2, br, 0xFFD71921);
            }
        }
        int tabW = std::max(3, (int)std::round(6.0f * effZoom));
        int tabH = std::max(5, (int)std::round(10.0f * effZoom));
        int textOffY = (int)std::round(6.0f * effZoom);
        for (int i = 0; i < (int)inputs.size(); ++i) {
            float wx, wy;
            GetInputPos(i, wx, wy);
            int px = sx;
            int py = sy + (int)std::round((wy - y) * effZoom);
            uint32_t pCol = Blend(GetPinColor(inputs.at(i).dataType, isLight), baseTh.canvasBg);
            c.FillRect(px - tabW, py - tabH / 2, tabW, tabH, pCol);
            if (effZoom >= 0.4f) {
                c.DrawTextScaled(px + (int)std::round(6.0f * effZoom), py - textOffY, inputs.at(i).name, th.nodeText, effZoom);
                if (!outputs.empty()) {
                    int outColW = std::min((int)std::round(68.0f * effZoom), sw / 2);
                    c.DrawTextScaled(sx + sw - outColW - (int)std::round(12.0f * effZoom), py - textOffY, ">", th.nodeSubText, effZoom);
                }
            }
        }
        for (int i = 0; i < (int)outputs.size(); ++i) {
            float wx, wy;
            GetOutputPos(i, wx, wy);
            int px = sx + sw;
            int py = sy + (int)std::round((wy - y) * effZoom);
            uint32_t pCol = Blend(GetPinColor(outputs.at(i).dataType, isLight), baseTh.canvasBg);
            c.FillRect(px, py - tabH / 2, tabW, tabH, pCol);
            if (effZoom >= 0.4f && !compactRowMode) {
                int tw = c.MeasureTextWidthScaled(outputs.at(i).name, effZoom);
                c.DrawTextScaled(px - (int)std::round(6.0f * effZoom) - tw, py - textOffY, outputs.at(i).name, th.nodeText, effZoom);
            }
        }
        int contentTop = compactRowMode
                             ? (sy + headH + (int)std::round(4.0f * effZoom))
                             : (sy + (int)std::round((36.0f + std::max(inputs.size(), outputs.size()) * 26.0f) * effZoom));
        int contentBottom = sy + sh - (int)std::round((compactRowMode ? 4.0f : 8.0f) * effZoom);
        int contentLeft = sx + (int)std::round(6.0f * effZoom);
        int contentRight = sx + sw - (int)std::round(6.0f * effZoom);
        if (contentBottom - contentTop > 6 && contentRight - contentLeft > 10) {
            DrawContent(c, contentLeft, contentTop, contentRight - contentLeft, contentBottom - contentTop, effZoom, th);
        }
    }
};
#include "ProbabilityNodes.h"
#include "ConstantNodes.h"
#include "LogicNodes.h"
#include "TimeMathNodes.h"
#include "GeometryNodes.h"
#include "VisualAudioNodes.h"
#include "AudioNodes.h"
#include "CustomExprNode.h"