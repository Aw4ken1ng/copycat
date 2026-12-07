#pragma once
#include "Nodes.h"

class IfNode : public BaseNode {
public:
    IfNode(float x, float y) : BaseNode("? If", x, y, 192.0f, 128.0f) {
        AddInput("cond", PinDataType::Bool);
        AddInput("true", PinDataType::Number);
        AddInput("false", PinDataType::Number);
        AddOutput("out", PinDataType::Number);
    }
    void Process(float) override {
        bool cond = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        float tVal = inputs.at(1).data.empty() ? 1.0f : inputs.at(1).data.front();
        float fVal = inputs.at(2).data.empty() ? 0.0f : inputs.at(2).data.front();
        outputs.front().data = { cond ? tVal : fVal };
    }
};

class CompareNode : public BaseNode {
public:
    int mode = 0;
    CompareNode(float x, float y, int cmpMode)
        : BaseNode(cmpMode == 0 ? "> Greater" : (cmpMode == 1 ? "< Less" : "= Equal"), x, y, 192.0f, 112.0f), mode(cmpMode) {
        AddInput("a", PinDataType::Number);
        AddInput("b", PinDataType::Number);
        AddOutput("res", PinDataType::Bool);
    }
    void Process(float) override {
        float a = inputs.at(0).data.empty() ? 0.0f : inputs.at(0).data.front();
        float b = inputs.at(1).data.empty() ? 0.0f : inputs.at(1).data.front();
        bool res = false;
        if (mode == 0) res = (a > b);
        else if (mode == 1) res = (a < b);
        else res = (std::abs(a - b) < 1e-4f);
        outputs.front().data = { res ? 1.0f : 0.0f };
    }
};

enum class GateType { And, Or, Xor };
class LogicGateNode : public BaseNode {
public:
    GateType gate;
    LogicGateNode(float x, float y, GateType g)
        : BaseNode(g == GateType::And ? "& And" : (g == GateType::Or ? "Or" : "Xor"), x, y, 176.0f, 112.0f), gate(g) {
        AddInput("a", PinDataType::Bool);
        AddInput("b", PinDataType::Bool);
        AddOutput("out", PinDataType::Bool);
    }
    void Process(float) override {
        bool a = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        bool b = (!inputs.at(1).data.empty() && inputs.at(1).data.front() > 0.5f);
        bool res = false;
        if (gate == GateType::And) res = a && b;
        else if (gate == GateType::Or) res = a || b;
        else res = (a != b);
        outputs.front().data = { res ? 1.0f : 0.0f };
    }
};

class NotNode : public BaseNode {
public:
    NotNode(float x, float y) : BaseNode("! Not", x, y, 176.0f, 80.0f) {
        AddInput("in", PinDataType::Bool);
        AddOutput("out", PinDataType::Bool);
    }
    void Process(float) override {
        bool inVal = (!inputs.front().data.empty() && inputs.front().data.front() > 0.5f);
        outputs.front().data = { inVal ? 0.0f : 1.0f };
    }
};

class SRLatchNode : public BaseNode {
public:
    bool state = false;
    SRLatchNode(float x, float y) : BaseNode("SR Latch", x, y, 192.0f, 112.0f) {
        AddInput("set", PinDataType::Bool);
        AddInput("reset", PinDataType::Bool);
        AddOutput("q", PinDataType::Bool);
    }
    void Process(float) override {
        bool s = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        bool r = (!inputs.at(1).data.empty() && inputs.at(1).data.front() > 0.5f);
        if (r) state = false;
        else if (s) state = true;
        outputs.front().data = { state ? 1.0f : 0.0f };
    }
};

class PulseNode : public BaseNode {
public:
    bool prevState = false;
    PulseNode(float x, float y) : BaseNode("Pulse", x, y, 176.0f, 80.0f) {
        AddInput("in", PinDataType::Bool);
        AddOutput("pulse", PinDataType::Bool);
    }
    void Process(float) override {
        bool cur = (!inputs.front().data.empty() && inputs.front().data.front() > 0.5f);
        bool fired = (cur && !prevState);
        prevState = cur;
        outputs.front().data = { fired ? 1.0f : 0.0f };
    }
};

class TimerNode : public BaseNode {
public:
    float delaySec = 1.0f;
    float elapsed = 0.0f;
    float lastTime = 0.0f;
    TimerNode(float x, float y) : BaseNode("Timer", x, y, 208.0f, 112.0f) {
        AddInput("run", PinDataType::Bool);
        AddOutput("done", PinDataType::Bool);
    }
    StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const override {
        return { "Delay (s): " + (editingIdx == 0 ? (editBuf + "_") : FormatNum(delaySec)) };
    }
    void ApplySettingValue(int idx, float newVal) override {
        if (idx == 0) delaySec = std::max(0.05f, newVal);
    }
    void Process(float time) override {
        float dt = (lastTime > 0.0f) ? (time - lastTime) : 0.0f;
        lastTime = time;
        bool run = (!inputs.front().data.empty() && inputs.front().data.front() > 0.5f);
        if (run) elapsed = std::min(delaySec, elapsed + dt);
        else elapsed = 0.0f;
        outputs.front().data = { (run && elapsed >= delaySec) ? 1.0f : 0.0f };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy + sh - 6, sw, 4, th.nodeBorder);
        float p = (delaySec > 0.0f) ? std::clamp(elapsed / delaySec, 0.0f, 1.0f) : 0.0f;
        c.FillRect(sx, sy + sh - 6, (int)(sw * p), 4, 0xFFD71921);
        if (zoom >= 0.35f) {
            c.DrawTextScaled(sx, sy + (int)std::round(2.0f * zoom), FormatNum(elapsed) + " / " + FormatNum(delaySec) + "S", th.nodeSubText, zoom);
        }
    }
};

class ClockNode : public BaseNode {
public:
    float periodSec = 1.0f;
    ClockNode(float x, float y) : BaseNode("Clock", x, y, 176.0f, 80.0f) {
        AddOutput("clk", PinDataType::Bool);
    }
    StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const override {
        return { "Period (s): " + (editingIdx == 0 ? (editBuf + "_") : FormatNum(periodSec)) };
    }
    void ApplySettingValue(int idx, float newVal) override {
        if (idx == 0) periodSec = std::max(0.05f, newVal);
    }
    void Process(float time) override {
        float phase = std::fmod(time, periodSec) / periodSec;
        outputs.front().data = { (phase < 0.5f) ? 1.0f : 0.0f };
    }
};

class CounterNode : public BaseNode {
public:
    float count = 0.0f;
    float step = 1.0f;
    bool prevUp = false;
    bool prevDown = false;
    bool prevReset = false;
    CounterNode(float x, float y) : BaseNode("Counter", x, y, 208.0f, 160.0f) {
        AddInput("up", PinDataType::Bool);
        AddInput("down", PinDataType::Bool);
        AddInput("reset", PinDataType::Bool);
        AddOutput("val", PinDataType::Number);
    }
    StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const override {
        return { "Step: " + (editingIdx == 0 ? (editBuf + "_") : FormatNum(step)) };
    }
    void ApplySettingValue(int idx, float newVal) override {
        if (idx == 0) step = newVal;
    }
    void Process(float) override {
        bool up = (!inputs.at(0).data.empty() && inputs.at(0).data.front() > 0.5f);
        bool down = (!inputs.at(1).data.empty() && inputs.at(1).data.front() > 0.5f);
        bool reset = (!inputs.at(2).data.empty() && inputs.at(2).data.front() > 0.5f);
        if (reset && !prevReset) count = 0.0f;
        else {
            if (up && !prevUp) count += step;
            if (down && !prevDown) count -= step;
        }
        prevUp = up; prevDown = down; prevReset = reset;
        outputs.front().data = { count };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string valStr = FormatNum(count);
            float bigZoom = zoom * 1.6f;
            int tw = c.MeasureTextWidthScaled(valStr, bigZoom);
            int textH = (int)std::round(14.0f * bigZoom);
            c.DrawTextScaled(sx + (sw - tw) / 2, sy + (sh - textH) / 2, valStr, th.nodeText, bigZoom);
        }
    }
};