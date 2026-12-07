#pragma once
#include "Nodes.h"

class NumberInputNode : public BaseNode {
public:
    float value = 0.0f;
    std::string editBuf = "0";
    bool isEditing = false;

    NumberInputNode(float x, float y, float initial = 0.0f)
        : BaseNode("Number", x, y, 160.0f, 64.0f, 0xFFFFFFFF), value(initial) {
        compactRowMode = true;
        editBuf = FormatNum(initial);
        AddOutput("", PinDataType::Number);
    }

    bool OnMouseDown(float, float ly) override {
        if (ly >= 28.0f) { isEditing = true; editBuf.clear(); return true; }
        return false;
    }
    void OnTextInput(char ch) override {
        if (isEditing && ((ch >= '0' && ch <= '9') || ch == '.' || (ch == '-' && editBuf.empty()))) {
            if (editBuf.size() < 10) editBuf += ch;
        }
    }
    void OnBackspace() override {
        if (isEditing && !editBuf.empty()) editBuf.pop_back();
    }
    void OnFocusLost() override {
        if (isEditing) {
            isEditing = false;
            if (!editBuf.empty() && editBuf != "-" && editBuf != ".") {
                try { value = std::stof(editBuf); } catch (...) {}
            }
            editBuf = FormatNum(value);
        }
    }
    void Process(float) override {
        outputs.front().data = { value };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, isEditing ? 0xFF3B82F6 : th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string disp = isEditing ? (editBuf + "_") : FormatNum(value);
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (int)std::round(6.0f * zoom), sy + (sh - textH) / 2, disp, th.nodeText, zoom);
            c.DrawTextScaled(sx + sw - (int)std::round(14.0f * zoom), sy + (sh - textH) / 2, ">", th.nodeSubText, zoom);
        }
    }
};

class SliderNode : public BaseNode {
public:
    float value = 5.0f;
    float minVal = 0.0f;
    float maxVal = 20.0f;
    float step = 0.1f;
    bool isDragging = false;
    SliderNode(float x, float y, float initial = 5.0f)
        : BaseNode("Number Slider", x, y, 288.0f, 64.0f, 0xFFFFFFFF), value(initial) {
        compactRowMode = true;
        AddOutput("", PinDataType::Number);
    }
    StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const override {
        return {
            "Min: "  + (editingIdx == 0 ? (editBuf + "_") : FormatNum(minVal)),
            "Max: "  + (editingIdx == 1 ? (editBuf + "_") : FormatNum(maxVal)),
            "Step: " + (editingIdx == 2 ? (editBuf + "_") : FormatNum(step))
        };
    }
    void ApplySettingValue(int idx, float newVal) override {
        if (idx == 0) minVal = newVal;
        if (idx == 1) maxVal = newVal;
        if (idx == 2) step = std::max(0.001f, std::abs(newVal));
        if (maxVal <= minVal) maxVal = minVal + 1.0f;
        value = std::clamp(value, minVal, maxVal);
    }
    void UpdateSliderFromLocalX(float lx) {
        float trackStart = 88.0f;
        float trackWidth = std::max(20.0f, w - 108.0f);
        float t = std::clamp((lx - trackStart) / trackWidth, 0.0f, 1.0f);
        float raw = minVal + t * (maxVal - minVal);
        if (step > 0.0f) raw = std::round((raw - minVal) / step) * step + minVal;
        value = std::clamp(raw, minVal, maxVal);
    }
    bool OnMouseDown(float lx, float ly) override {
        if (ly >= 28.0f && lx >= 80.0f) { isDragging = true; UpdateSliderFromLocalX(lx); return true; }
        return false;
    }
    void OnMouseDrag(float lx, float) override {
        if (isDragging) UpdateSliderFromLocalX(lx);
    }
    void OnMouseUp() override { isDragging = false; }
    void Process(float) override {
        outputs.front().data = { value };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        int valBoxW = std::min((int)std::round(74.0f * zoom), sw / 3);
        c.FillRect(sx, sy, valBoxW, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, valBoxW, sh, th.nodeBorder);
        if (zoom >= 0.35f) {
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (int)std::round(6.0f * zoom), sy + (sh - textH) / 2, FormatNum(value), th.nodeText, zoom);
            c.DrawTextScaled(sx + sw - (int)std::round(12.0f * zoom), sy + (sh - textH) / 2, ">", th.nodeSubText, zoom);
        }
        int trackX = sx + valBoxW + (int)std::round(8.0f * zoom);
        int trackW = sw - valBoxW - (int)std::round(26.0f * zoom);
        int trackY = sy + sh / 2 - 2;
        if (trackW > 12) {
            c.FillRect(trackX, trackY, trackW, 4, th.nodeBorder);
            float t = (maxVal > minVal) ? std::clamp((value - minVal) / (maxVal - minVal), 0.0f, 1.0f) : 0.0f;
            int fillW = (int)std::round(t * trackW);
            c.FillRect(trackX, trackY, fillW, 4, 0xFF3B82F6);
            int thumbW = std::max(6, (int)std::round(8.0f * zoom));
            int thumbH = std::max(12, (int)std::round(16.0f * zoom));
            c.FillRect(trackX + fillW - thumbW / 2, sy + (sh - thumbH) / 2, thumbW, thumbH, th.uiText);
            c.DrawRect(trackX + fillW - thumbW / 2, sy + (sh - thumbH) / 2, thumbW, thumbH, th.nodeHeader);
        }
    }
};

class BoolNode : public BaseNode {
public:
    bool state = false;
    BoolNode(float x, float y) : BaseNode("T/F Bool", x, y, 160.0f, 64.0f, 0xFFD71921) {
        compactRowMode = true;
        AddOutput("", PinDataType::Bool);
    }
    bool OnMouseDown(float, float ly) override {
        if (ly >= 28.0f) { state = !state; return true; }
        return false;
    }
    void Process(float) override {
        outputs.front().data = { state ? 1.0f : 0.0f };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        uint32_t bg = state ? 0xFFD71921 : th.inputBoxBg;
        c.FillRect(sx, sy, sw, sh, bg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string label = state ? "TRUE" : "FALSE";
            int tw = c.MeasureTextWidthScaled(label, zoom);
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (sw - tw) / 2, sy + (sh - textH) / 2, label, state ? 0xFFFFFFFF : th.nodeText, zoom);
        }
    }
};

class ButtonNode : public BaseNode {
public:
    bool isPressed = false;
    bool latchMode = false;
    ButtonNode(float x, float y) : BaseNode("Button", x, y, 160.0f, 64.0f, 0xFFD71921) {
        compactRowMode = true;
        AddOutput("", PinDataType::Bool);
    }
    StringList GetSettingsMenu(int, const std::string&) const override {
        return { latchMode ? "Mode: Latch" : "Mode: Hold" };
    }
    void OnSettingAction(int idx) override {
        if (idx == 0) {
            latchMode = !latchMode;
            if (!latchMode) isPressed = false;
        }
    }
    bool OnMouseDown(float, float ly) override {
        if (ly >= 28.0f) {
            if (latchMode) isPressed = !isPressed;
            else isPressed = true;
            return true;
        }
        return false;
    }
    void OnMouseUp() override {
        if (!latchMode) isPressed = false;
    }
    void Process(float) override {
        outputs.front().data = { isPressed ? 1.0f : 0.0f };
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        uint32_t bg = isPressed ? 0xFFD71921 : th.inputBoxBg;
        c.FillRect(sx, sy, sw, sh, bg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string label = isPressed ? (latchMode ? "LATCHED" : "PUSHED") : (latchMode ? "LATCH" : "HOLD");
            int tw = c.MeasureTextWidthScaled(label, zoom);
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (sw - tw) / 2, sy + (sh - textH) / 2, label, isPressed ? 0xFFFFFFFF : th.nodeText, zoom);
        }
    }
};

class CommentNode : public BaseNode {
public:
    std::string text = "NOTE";
    bool isEditing = false;
    CommentNode(float x, float y) : BaseNode("Comment", x, y, 224.0f, 64.0f, 0xFF64748B) {
        compactRowMode = true;
    }
    bool OnMouseDown(float, float ly) override {
        if (ly >= 28.0f) { isEditing = true; return true; }
        return false;
    }
    void OnTextInput(char ch) override {
        if (isEditing && text.size() < 28 && ch >= 32 && ch <= 126) text += ch;
    }
    void OnBackspace() override {
        if (isEditing && !text.empty()) text.pop_back();
    }
    void OnFocusLost() override { isEditing = false; }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        if (zoom >= 0.35f) {
            std::string disp = isEditing ? (text + "_") : text;
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (int)std::round(4.0f * zoom), sy + (sh - textH) / 2, disp, th.nodeText, zoom);
        }
    }
};