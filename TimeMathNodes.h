#pragma once
#include "Nodes.h"

enum class MathOp { Add, Sub, Mul, Div };
class MathNode : public BaseNode {
public:
    MathOp op;
    MathNode(float x, float y, MathOp operation)
        : BaseNode(operation == MathOp::Add ? "+ Add" :
                       (operation == MathOp::Sub ? "- Sub" :
                            (operation == MathOp::Mul ? "* Mul" : "/ Div")),
                   x, y, 176.0f, 112.0f), op(operation) {
        AddInput("a", PinDataType::Number);
        AddInput("b", PinDataType::Number);
        AddOutput("out", PinDataType::Number);
    }
    void Process(float) override {
        float a = inputs.at(0).data.empty() ? 0.0f : inputs.at(0).data.front();
        float b = inputs.at(1).data.empty() ? 0.0f : inputs.at(1).data.front();
        float res = 0.0f;
        if (op == MathOp::Add) res = a + b;
        else if (op == MathOp::Sub) res = a - b;
        else if (op == MathOp::Mul) res = a * b;
        else if (op == MathOp::Div) res = (std::abs(b) > 1e-6f) ? (a / b) : 0.0f;
        outputs.front().data = { res };
    }
};

class TrigNode : public BaseNode {
public:
    bool isCos = false;
    TrigNode(float x, float y, bool cosMode = false)
        : BaseNode(cosMode ? "Cos" : "Sin", x, y, 176.0f, 80.0f), isCos(cosMode) {
        AddInput("rad", PinDataType::Number);
        AddOutput("out", PinDataType::Number);
    }
    void Process(float) override {
        float v = inputs.at(0).data.empty() ? 0.0f : inputs.at(0).data.front();
        outputs.front().data = { isCos ? std::cos(v) : std::sin(v) };
    }
};

class InspectorNode : public BaseNode {
public:
    InspectorNode(float x, float y) : BaseNode("Inspector", x, y, 208.0f, 112.0f) {
        AddInput("in", PinDataType::Number);
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string valStr = "---";
            if (!inputs.front().data.empty()) {
                valStr = FormatNum(inputs.front().data.front());
            }
            float bigZoom = zoom * 1.6f;
            int tw = c.MeasureTextWidthScaled(valStr, bigZoom);
            int textH = (int)std::round(14.0f * bigZoom);
            c.DrawTextScaled(sx + (sw - tw) / 2, sy + (sh - textH) / 2, valStr, th.nodeText, bigZoom);
        }
    }
};

class WaveGenNode : public BaseNode {
public:
    int waveType = 0;
    WaveGenNode(float x, float y) : BaseNode("Wave Gen", x, y, 192.0f, 80.0f) {
        AddInput("freq", PinDataType::Number);
        AddOutput("wave", PinDataType::Array);
    }
    StringList GetSettingsMenu(int, const std::string&) const override {
        const char* names[] = { "Type: Sine", "Type: Square", "Type: Triangle", "Type: Saw" };
        return { names[waveType % 4] };
    }
    void OnSettingAction(int idx) override {
        if (idx == 0) waveType = (waveType + 1) % 4;
    }
    void Process(float time) override {
        float freq = inputs.front().data.empty() ? 2.0f : inputs.front().data.front();
        FloatList samples(64);
        for (int i = 0; i < 64; ++i) {
            float t = (float)i / 64.0f;
            float phase = (t * freq + time * 0.5f);
            float frac = phase - std::floor(phase);
            if (waveType == 0) samples.at(i) = std::sin(phase * 6.283185f) * 50.0f;
            else if (waveType == 1) samples.at(i) = (frac < 0.5f) ? 50.0f : -50.0f;
            else if (waveType == 2) samples.at(i) = (frac < 0.5f ? (frac * 4.0f - 1.0f) : (3.0f - frac * 4.0f)) * 50.0f;
            else samples.at(i) = (frac * 2.0f - 1.0f) * 50.0f;
        }
        outputs.front().data = std::move(samples);
    }
};

class BaseChartNode : public BaseNode {
public:
    FloatList history;
    bool onChangeOnly = false;
    BaseChartNode(const std::string& title, float x, float y)
        : BaseNode(title, x, y, 256.0f, 176.0f) {
        AddInput("in", PinDataType::Array);
    }
    StringList GetSettingsMenu(int, const std::string&) const override {
        return { onChangeOnly ? "Mode: On Change" : "Mode: Stream", "Clear History" };
    }
    void OnSettingAction(int idx) override {
        if (idx == 0) onChangeOnly = !onChangeOnly;
        if (idx == 1) history.clear();
    }
    void Process(float) override {
        const auto& inData = inputs.front().data;
        if (inData.size() == 1) {
            float val = inData.front();
            if (!onChangeOnly || history.empty() || std::abs(history.back() - val) > 1e-4f) {
                history.push_back(val);
                if (history.size() > 32) history.erase(history.begin());
            }
        } else if (!inData.empty()) {
            history = inData;
        }
    }
    const FloatList& GetPlotData() const { return history; }
};

class LineChartNode : public BaseChartNode {
public:
    LineChartNode(float x, float y) : BaseChartNode("Line Chart", x, y) {}
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        const auto& data = GetPlotData();
        if (data.size() < 2) return;
        float minV = *std::min_element(data.begin(), data.end());
        float maxV = *std::max_element(data.begin(), data.end());
        if (std::abs(maxV - minV) < 1e-4f) { minV -= 1.0f; maxV += 1.0f; }
        int thick = std::max(1, (int)std::round(2.0f * zoom));
        for (size_t i = 0; i + 1 < data.size(); ++i) {
            int x0 = sx + 4 + (int)((float)i / (data.size() - 1) * (sw - 8));
            int x1 = sx + 4 + (int)((float)(i + 1) / (data.size() - 1) * (sw - 8));
            int y0 = sy + sh - 6 - (int)((data.at(i) - minV) / (maxV - minV) * (sh - 12));
            int y1 = sy + sh - 6 - (int)((data.at(i + 1) - minV) / (maxV - minV) * (sh - 12));
            c.DrawLine(x0, y0, x1, y1, th.nodeText, thick);
            if (i + 2 == data.size()) {
                c.FillCircle(x1, y1, std::max(2, (int)(3 * zoom)), 0xFFD71921);
            }
        }
    }
};

class BarChartNode : public BaseChartNode {
public:
    BarChartNode(float x, float y) : BaseChartNode("Bar Chart", x, y) {}
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        const auto& data = GetPlotData();
        if (data.empty()) return;
        float minV = std::min(0.0f, *std::min_element(data.begin(), data.end()));
        float maxV = std::max(1.0f, *std::max_element(data.begin(), data.end()));
        int barW = std::max(2, (sw - 8) / (int)data.size() - 1);
        for (size_t i = 0; i < data.size(); ++i) {
            int bx = sx + 4 + (int)((float)i / data.size() * (sw - 8));
            int bh = (int)((data.at(i) - minV) / (maxV - minV) * (sh - 10));
            uint32_t barCol = (i + 1 == data.size()) ? 0xFFD71921 : th.nodeText;
            c.FillRect(bx, sy + sh - 4 - bh, barW, bh, barCol);
        }
    }
};