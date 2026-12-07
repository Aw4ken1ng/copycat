#pragma once
#include "Nodes.h"

class NoteFreqNode : public BaseNode {
public:
    float lastFreq = 261.63f;
    int lastNote = 0;

    NoteFreqNode(float x, float y) : BaseNode("Note -> Freq", x, y, 192.0f, 112.0f) {
        AddInput("note", PinDataType::Number);
        AddOutput("freq", PinDataType::Number);
    }

    void Process(float) override {
        float n = inputs.front().data.empty() ? 0.0f : inputs.front().data.front();
        lastNote = (int)std::round(n);
        lastFreq = 440.0f * std::pow(2.0f, (n - 9.0f) / 12.0f);
        outputs.front().data = { lastFreq };
    }

    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        int idx = ((lastNote % 12) + 12) % 12;
        int oct = 4 + (int)std::floor((float)lastNote / 12.0f);
        std::string txt = std::string(names[idx]) + std::to_string(oct) + " / " + FormatNum(lastFreq) + "HZ";
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(sx + (int)std::round(4.0f * zoom), sy + (sh - textH) / 2, txt, th.nodeText, zoom);
    }
};

class SpeakerNode : public BaseNode {
public:
    int waveType = 0; // 0: Sine, 1: Square, 2: Triangle, 3: Saw
    bool isPlaying = false;
    float curFreq = 440.0f;
    float animPhase = 0.0f;

    SpeakerNode(float x, float y) : BaseNode("Speaker", x, y, 224.0f, 160.0f) {
        AddInput("freq", PinDataType::Number);
        AddInput("gate", PinDataType::Bool);
        AddInput("vol", PinDataType::Number);
    }

    StringList GetSettingsMenu(int, const std::string&) const override {
        const char* names[] = { "Wave: Sine", "Wave: Square", "Wave: Triangle", "Wave: Saw" };
        return { names[waveType % 4] };
    }

    void OnSettingAction(int idx) override {
        if (idx == 0) waveType = (waveType + 1) % 4;
    }

    void Process(float time) override {
        curFreq = inputs.at(0).data.empty() ? 440.0f : inputs.at(0).data.front();
        bool gate = (!inputs.at(1).data.empty() && inputs.at(1).data.front() > 0.5f);
        float vol = inputs.at(2).data.empty() ? 0.5f : inputs.at(2).data.front();

        isPlaying = gate && (vol > 0.01f);
        animPhase = time * 8.0f;

        if (isPlaying) {
            AudioEngine::PushVoice(curFreq, vol, waveType);
        }
    }

    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, isPlaying ? 0xFFD71921 : th.nodeBorder);

        int midY = sy + sh / 2;
        if (!isPlaying) {
            c.FillRect(sx + 4, midY, sw - 8, 1, th.nodeSubText);
            return;
        }

        int thick = std::max(1, (int)std::round(2.0f * zoom));
        float cycles = std::clamp(curFreq / 180.0f, 1.5f, 8.0f);
        int amp = (sh - 12) / 2;

        auto SampleWave = [&](float ph) -> float {
            float frac = ph - std::floor(ph);
            if (waveType == 0) return std::sin(frac * 6.2831853f);
            if (waveType == 1) return (frac < 0.5f) ? 1.0f : -1.0f;
            if (waveType == 2) return (frac < 0.5f) ? (frac * 4.0f - 1.0f) : (3.0f - frac * 4.0f);
            return frac * 2.0f - 1.0f;
        };

        int prevX = sx + 4;
        int prevY = midY - (int)(SampleWave(animPhase) * amp);
        for (int i = 1; i <= 48; ++i) {
            float t = (float)i / 48.0f;
            int px = sx + 4 + (int)(t * (sw - 8));
            int py = midY - (int)(SampleWave(t * cycles + animPhase) * amp);
            c.DrawLine(prevX, prevY, px, py, 0xFFD71921, thick);
            prevX = px;
            prevY = py;
        }
    }
};