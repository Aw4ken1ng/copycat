#pragma once
#include <cmath>
#include <random>
#include <algorithm>
#include <vector>
#include "Nodes.h"

inline double CalcFactorialSafe(int n) {
    if (n < 0 || n > 34) return 0.0;
    double res = 1.0;
    for (int i = 2; i <= n; ++i) res *= (double)i;
    return res;
}

inline double CalcPermuteSafe(int n, int r) {
    if (n < 0 || r < 0 || r > n) return 0.0;
    double res = 1.0;
    for (int i = 0; i < r; ++i) {
        res *= (double)(n - i);
        if (res > 3.4e38) return 0.0;
    }
    return res;
}

inline double CalcCombineSafe(int n, int r) {
    if (n < 0 || r < 0 || r > n) return 0.0;
    if (r > n - r) r = n - r;
    double res = 1.0;
    for (int i = 1; i <= r; ++i) {
        res = res * (double)(n - i + 1) / (double)i;
        if (res > 3.4e38) return 0.0;
    }
    return res;
}

class FactorialNode : public BaseNode {
public:
    float lastRes = 1.0f;
    FactorialNode(float x, float y) : BaseNode("n! Factorial", x, y, 160, 96) {
        inputs.push_back({"n", PinDataType::Number, {}});
        outputs.push_back({"res", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void Process(float) override {
        int n = inputs.at(0).data.empty() ? 0 : (int)std::round(inputs.at(0).data.front());
        lastRes = (float)CalcFactorialSafe(n);
        outputs.at(0).data = { lastRes };
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = "= " + FormatNum(lastRes);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class PermuteNode : public BaseNode {
public:
    float lastRes = 1.0f;
    PermuteNode(float x, float y) : BaseNode("nPr Permute", x, y, 160, 112) {
        inputs.push_back({"n", PinDataType::Number, {}});
        inputs.push_back({"r", PinDataType::Number, {}});
        outputs.push_back({"res", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void Process(float) override {
        int n = inputs.at(0).data.empty() ? 0 : (int)std::round(inputs.at(0).data.front());
        int r = inputs.at(1).data.empty() ? 0 : (int)std::round(inputs.at(1).data.front());
        lastRes = (float)CalcPermuteSafe(n, r);
        outputs.at(0).data = { lastRes };
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = "A = " + FormatNum(lastRes);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class CombineNode : public BaseNode {
public:
    float lastRes = 1.0f;
    CombineNode(float x, float y) : BaseNode("nCr Combine", x, y, 160, 112) {
        inputs.push_back({"n", PinDataType::Number, {}});
        inputs.push_back({"r", PinDataType::Number, {}});
        outputs.push_back({"res", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void Process(float) override {
        int n = inputs.at(0).data.empty() ? 0 : (int)std::round(inputs.at(0).data.front());
        int r = inputs.at(1).data.empty() ? 0 : (int)std::round(inputs.at(1).data.front());
        lastRes = (float)CalcCombineSafe(n, r);
        outputs.at(0).data = { lastRes };
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = "C = " + FormatNum(lastRes);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class ProbabilityNode : public BaseNode {
public:
    float lastProb = 0.0f;
    ProbabilityNode(float x, float y) : BaseNode("P(A) Prob", x, y, 176, 112) {
        inputs.push_back({"fav", PinDataType::Number, {}});
        inputs.push_back({"total", PinDataType::Number, {}});
        outputs.push_back({"p", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void Process(float) override {
        float fav = inputs.at(0).data.empty() ? 0.0f : inputs.at(0).data.front();
        float tot = inputs.at(1).data.empty() ? 0.0f : inputs.at(1).data.front();
        lastProb = (std::abs(tot) > 1e-6f) ? std::clamp(fav / tot, 0.0f, 1.0f) : 0.0f;
        outputs.at(0).data = { lastProb };
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = "P = " + FormatNum(lastProb);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class RandomNode : public BaseNode {
public:
    float minVal = 1.0f;
    float maxVal = 6.0f;
    bool intMode = true;
    bool prevTrig = false;
    float currentVal = 1.0f;

    RandomNode(float x, float y) : BaseNode("Random", x, y, 168, 128) {
        inputs.push_back({"trig", PinDataType::Bool, {}});
        inputs.push_back({"min", PinDataType::Number, {}});
        inputs.push_back({"max", PinDataType::Number, {}});
        outputs.push_back({"val", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void Roll() {
        static std::mt19937 rng(std::random_device{}());
        float lo = std::min(minVal, maxVal);
        float hi = std::max(minVal, maxVal);
        if (intMode) {
            std::uniform_int_distribution<int> dist((int)std::round(lo), (int)std::round(hi));
            currentVal = (float)dist(rng);
        } else {
            std::uniform_real_distribution<float> dist(lo, hi);
            currentVal = dist(rng);
        }
    }
    void Process(float) override {
        if (!inputs.at(1).data.empty()) minVal = inputs.at(1).data.front();
        if (!inputs.at(2).data.empty()) maxVal = inputs.at(2).data.front();
        if (inputs.at(0).data.empty()) Roll();
        else {
            bool trig = (inputs.at(0).data.front() > 0.5f);
            if (trig && !prevTrig) Roll();
            prevTrig = trig;
        }
        outputs.at(0).data = { currentVal };
    }
    StringList GetSettingsMenu(int editIdx, const std::string& editBuf) const override {
        return {
            "Min: " + (editIdx == 0 ? editBuf + "_" : FormatNum(minVal)),
            "Max: " + (editIdx == 1 ? editBuf + "_" : FormatNum(maxVal)),
            std::string("Mode: ") + (intMode ? "Int" : "Float")
        };
    }
    void OnSettingAction(int idx) override {
        if (idx == 2) { intMode = !intMode; Roll(); }
    }
    void ApplySettingValue(int idx, float val) override {
        if (idx == 0) minVal = val;
        if (idx == 1) maxVal = val;
        Roll();
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = FormatNum(currentVal);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};

class StatsNode : public BaseNode {
public:
    double sum = 0.0;
    float minV = 0.0f;
    float maxV = 0.0f;
    float meanV = 0.0f;
    int count = 0;

    StatsNode(float x, float y) : BaseNode("Stats", x, y, 176, 152) {
        inputs.push_back({"in", PinDataType::Number, {}});
        outputs.push_back({"mean", PinDataType::Number, {}});
        outputs.push_back({"min", PinDataType::Number, {}});
        outputs.push_back({"max", PinDataType::Number, {}});
        outputs.push_back({"sum", PinDataType::Number, {}});
        UpdateAutoHeight();
    }
    void ResetStats() {
        sum = 0.0; minV = 0.0f; maxV = 0.0f; meanV = 0.0f; count = 0;
    }
    void Process(float) override {
        const auto& d = inputs.at(0).data;
        if (!d.empty()) {
            if (d.size() > 1) {
                double s = 0.0;
                float lo = d.front(), hi = d.front();
                for (float v : d) {
                    s += (double)v;
                    lo = std::min(lo, v);
                    hi = std::max(hi, v);
                }
                sum = s; minV = lo; maxV = hi;
                meanV = (float)(s / (double)d.size());
                count = (int)d.size();
            } else {
                float v = d.front();
                if (count == 0) { minV = v; maxV = v; }
                else { minV = std::min(minV, v); maxV = std::max(maxV, v); }
                sum += (double)v;
                count++;
                meanV = (float)(sum / (double)count);
            }
        }
        outputs.at(0).data = { meanV };
        outputs.at(1).data = { minV };
        outputs.at(2).data = { maxV };
        outputs.at(3).data = { (float)sum };
    }
    StringList GetSettingsMenu(int, const std::string&) const override {
        return { "Reset Sample" };
    }
    void OnSettingAction(int idx) override {
        if (idx == 0) ResetStats();
    }
    void DrawContent(Canvas& c, int x, int y, int w, int h, float zoom, const ThemePalette& th) override {
        if (zoom < 0.35f) return;
        std::string txt = "N=" + std::to_string(count) + " AVG=" + FormatNum(meanV);
        int tw = c.MeasureTextWidthScaled(txt, zoom);
        int textH = (int)std::round(14.0f * zoom);
        c.DrawTextScaled(x + (w - tw) / 2, y + (h - textH) / 2, txt, th.uiText, zoom);
    }
};