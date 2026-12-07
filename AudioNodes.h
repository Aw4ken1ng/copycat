#pragma once
#include <cmath>
#include <vector>
#include <string>
#include <algorithm>
#include <random>
#include "Nodes.h"

class StepSeq8Node : public BaseNode {
public:
    int steps[8] = { 1, 0, 5, 3, 0, 8, 5, 0 };    int currentStep = 0;
    bool prevClk = false;
    bool gateHigh = false;

    StepSeq8Node(float x, float y) : BaseNode("Step Seq 8", x, y, 224, 136) {
        inputs.push_back({"clk", PinDataType::Bool, {}});
        inputs.push_back({"rst", PinDataType::Bool, {}});
        outputs.push_back({"note", PinDataType::Number, {}});
        outputs.push_back({"gate", PinDataType::Bool, {}});
        outputs.push_back({"step", PinDataType::Number, {}});
        UpdateAutoHeight();
    }

    void Process(float) override {
        bool rst = (!inputs.at(1).data.empty() && inputs.at(1).data.front() > 0.5f);
        if (rst) currentStep = 0;

        bool clk = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        if (clk && !prevClk) {
            currentStep = (currentStep + 1) % 8;
        }
        prevClk = clk;

        int val = steps[currentStep];
        gateHigh = (val > 0) && (inputs.at(0).data.empty() ? true : clk);

        outputs.at(0).data = { (float)val };
        outputs.at(1).data = { gateHigh ? 1.0f : 0.0f };
        outputs.at(2).data = { (float)(currentStep + 1) };
    }

    bool OnMouseDown(float lx, float ly) override {
        if (ly >= 54.0f && ly <= h - 10.0f && lx >= 12.0f && lx <= w - 12.0f) {
            int idx = std::clamp((int)((lx - 12.0f) / ((w - 24.0f) / 8.0f)), 0, 7);
            steps[idx] = (steps[idx] + 1) % 9;
            return true;
        }
        return false;
    }

    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        int padX = (int)(12 * zoom);
        int areaW = w - padX * 2;
        int areaH = h - (int)(26 * zoom);
        int barW = std::max(3, areaW / 8 - 3);

        for (int i = 0; i < 8; ++i) {
            int bx = x + padX + i * (areaW / 8);
            int val = steps[i];
            int bh = std::max(3, (int)((val / 8.0f) * areaH));
            int by = y + areaH - bh + (int)(16 * zoom);

            bool isCur = (i == currentStep);
            uint32_t col = isCur ? 0xFFD71921 : (val > 0 ? th.uiText : th.uiBorder);
            c.FillRect(bx, by, barW, bh, col);
        }
    }
};

class ScaleNode : public BaseNode {
public:
    int scaleMode = 0;
    int baseOctave = 4;
    float outMidi = 60.0f;

    ScaleNode(float x, float y) : BaseNode("Scale", x, y, 176, 112) {
        inputs.push_back({"step", PinDataType::Number, {}});
        inputs.push_back({"oct", PinDataType::Number, {}});
        outputs.push_back({"note", PinDataType::Number, {}});
        UpdateAutoHeight();
    }

    void Process(float) override {
        int st = inputs.at(0).data.empty() ? 1 : (int)std::round(inputs.at(0).data.front());
        if (!inputs.at(1).data.empty()) baseOctave = std::clamp((int)std::round(inputs.at(1).data.front()), 1, 7);

        if (st <= 0) {
            outputs.at(0).data = { 0.0f };
            return;
        }

        static const int pentatonic[5] = { 0, 3, 5, 7, 10 };
        static const int minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
        static const int glyphTech[5] = { 0, 1, 5, 7, 10 };

        int idx = st - 1;
        int semi = 0;
        if (scaleMode == 0) semi = (idx / 5) * 12 + pentatonic[idx % 5];
        else if (scaleMode == 1) semi = (idx / 7) * 12 + minor[idx % 7];
        else semi = (idx / 5) * 12 + glyphTech[idx % 5];

        outMidi = (float)((baseOctave - 4) * 12 + semi + 1);
        outputs.at(0).data = { outMidi };
    }

    StringList GetSettingsMenu(int editIdx, const std::string& editBuf) const override {
        const char* names[3] = { "Pentatonic", "Minor", "Glyph Tech" };
        return {
            std::string("Mode: ") + names[scaleMode],
            "Octave: " + (editIdx == 1 ? editBuf + "_" : std::to_string(baseOctave))
        };
    }

    void OnSettingAction(int idx) override {
        if (idx == 0) scaleMode = (scaleMode + 1) % 3;
    }

    void ApplySettingValue(int idx, float val) override {
        if (idx == 1) baseOctave = std::clamp((int)std::round(val), 1, 7);
    }

    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        const char* names[3] = { "PENT", "MIN", "GLYPH" };
        std::string txt = std::string(names[scaleMode]) + " OCT " + std::to_string(baseOctave);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class ADSRNode : public BaseNode {
public:
    float attack = 0.005f;
    float decay = 0.11f;
    float sustain = 0.0f;
    float release = 0.08f;

    float env = 0.0f;
    int stage = 0;
    bool prevGate = false;
    float prevTime = 0.0f;

    ADSRNode(float x, float y) : BaseNode("ADSR", x, y, 168, 104) {
        inputs.push_back({"gate", PinDataType::Bool, {}});
        outputs.push_back({"env", PinDataType::Number, {}});
        UpdateAutoHeight();
    }

    void Process(float simTime) override {
        float dt = std::clamp(simTime - prevTime, 0.0f, 0.05f);
        prevTime = simTime;

        bool gate = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        if (gate && !prevGate) stage = 1;
        else if (!gate && prevGate) stage = 4;
        prevGate = gate;

        if (stage == 1) {
            env += dt / std::max(0.002f, attack);
            if (env >= 1.0f) { env = 1.0f; stage = 2; }
        } else if (stage == 2) {
            env -= (1.0f - sustain) * (dt / std::max(0.005f, decay));
            if (env <= sustain) { env = sustain; stage = 3; }
        } else if (stage == 3) {
            env = sustain;
        } else if (stage == 4) {
            env -= dt / std::max(0.005f, release);
            if (env <= 0.0f) { env = 0.0f; stage = 0; }
        }

        outputs.at(0).data = { env };
    }

    StringList GetSettingsMenu(int editIdx, const std::string& editBuf) const override {
        return {
            "Attack: "  + (editIdx == 0 ? editBuf + "_" : FormatNum(attack)),
            "Decay: "   + (editIdx == 1 ? editBuf + "_" : FormatNum(decay)),
            "Sustain: " + (editIdx == 2 ? editBuf + "_" : FormatNum(sustain)),
            "Release: " + (editIdx == 3 ? editBuf + "_" : FormatNum(release))
        };
    }

    void ApplySettingValue(int idx, float val) override {
        val = std::clamp(val, 0.0f, 5.0f);
        if (idx == 0) attack = val;
        if (idx == 1) decay = val;
        if (idx == 2) sustain = std::clamp(val, 0.0f, 1.0f);
        if (idx == 3) release = val;
    }

    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        int pad = (int)(12 * zoom);
        int bw = w - pad * 2;
        int bh = h - (int)(16 * zoom);
        int fillW = (int)(bw * std::clamp(env, 0.0f, 1.0f));
        c.DrawRect(x + pad, y + (int)(8 * zoom), bw, bh, th.uiBorder);
        if (fillW > 0) c.FillRect(x + pad, y + (int)(8 * zoom), fillW, bh, 0xFFD71921);
    }
};

class GlyphPercNode : public BaseNode {
public:
    int percType = 0;
    float volume = 0.35f;

    float baseFreq = 120.0f;
    float pitchSweep = 260.0f;
    float decaySec = 0.14f;
    int waveType = 0;

    float trigTimer = 99.0f;
    bool prevTrig = false;
    float prevTime = 0.0f;

    GlyphPercNode(float x, float y) : BaseNode("Glyph Perc", x, y, 184, 152) {
        inputs.push_back({"trig", PinDataType::Bool, {}});
        inputs.push_back({"freq", PinDataType::Number, {}});
        inputs.push_back({"sweep", PinDataType::Number, {}});
        inputs.push_back({"decay", PinDataType::Number, {}});
        UpdateAutoHeight();
    }

    void ApplyPresetDefaults() {
        if (percType == 0) { baseFreq = 48.0f;   pitchSweep = 135.0f; decaySec = 0.16f; waveType = 0; }
        if (percType == 1) { baseFreq = 1450.0f; pitchSweep = 0.0f;   decaySec = 0.035f; waveType = 1; }
        if (percType == 2) { baseFreq = 4200.0f; pitchSweep = 2800.0f; decaySec = 0.045f; waveType = 1; }
        if (percType == 3) { baseFreq = 1760.0f; pitchSweep = 600.0f; decaySec = 0.07f; waveType = 0; }
    }

    void Process(float simTime) override {
        float dt = std::clamp(simTime - prevTime, 0.0f, 0.05f);
        prevTime = simTime;

        bool trig = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        if (trig && !prevTrig) trigTimer = 0.0f;
        prevTrig = trig;

        trigTimer += dt;

        float f0 = inputs.at(1).data.empty() ? baseFreq : std::max(20.0f, inputs.at(1).data.front());
        float sw = inputs.at(2).data.empty() ? pitchSweep : inputs.at(2).data.front();
        float dc = inputs.at(3).data.empty() ? decaySec : std::clamp(inputs.at(3).data.front(), 0.01f, 2.0f);

        if (trigTimer >= dc) return;

        float normT = trigTimer / std::max(0.005f, dc);
        float env = std::exp(-normT * 4.5f);

        if (percType == 2) {
            float pseudoNoise = f0 + std::sin(trigTimer * 9973.0f) * sw;
            AudioEngine::PushVoice(std::max(40.0f, pseudoNoise), volume * 0.7f * env, 1);
        } else {
            float freq = f0 + sw * std::exp(-normT * 7.5f);
            AudioEngine::PushVoice(std::max(20.0f, freq), volume * env, waveType);
        }
    }

    StringList GetSettingsMenu(int editIdx, const std::string& editBuf) const override {
        const char* names[5] = { "Kick", "Click", "Hi-Hat", "Blip", "Custom" };
        return {
            std::string("Sound: ") + names[percType],
            "Vol: "   + (editIdx == 1 ? editBuf + "_" : FormatNum(volume)),
            "Freq: "  + (editIdx == 2 ? editBuf + "" : FormatNum(baseFreq)),
            "Sweep: " + (editIdx == 3 ? editBuf + "" : FormatNum(pitchSweep)),
            "Decay: " + (editIdx == 4 ? editBuf + "_" : FormatNum(decaySec)),
            std::string("Wave: ") + (waveType == 0 ? "Sine" : "Square")
        };
    }
    void OnSettingAction(int idx) override {
        if (idx == 0) {
            percType = (percType + 1) % 5;
            ApplyPresetDefaults();
            trigTimer = 0.0f;
        } else if (idx == 5) {
            percType = 4;
            waveType = (waveType + 1) % 2;
            trigTimer = 0.0f;
        }
    }
    void ApplySettingValue(int idx, float val) override {
        if (idx == 1) {
            volume = std::clamp(val, 0.0f, 1.0f);
        } else if (idx == 2) {
            percType = 4;
            baseFreq = std::clamp(val, 20.0f, 12000.0f);
        } else if (idx == 3) {
            percType = 4;
            pitchSweep = std::clamp(val, -4000.0f, 8000.0f);
        } else if (idx == 4) {
            percType = 4;
            decaySec = std::clamp(val, 0.01f, 2.0f);
        }
        trigTimer = 0.0f;
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        const char* names[5] = { "KICK", "CLICK", "HI-HAT", "BLIP", "CUSTOM" };
        bool flash = (trigTimer < std::min(0.08f, decaySec));
        int textH = (int)std::round(14.0f * zoom);
        c.FillCircle(x + (int)(18 * zoom), y + h / 2, std::max(2, (int)(5 * zoom)), flash ? 0xFFD71921 : th.uiBorder);
        c.DrawTextScaled(x + (int)(32 * zoom), y + (h - textH) / 2, names[percType], th.uiText, zoom);
    }
};