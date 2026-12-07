#pragma once
#include <string>
#include <cmath>
#include <algorithm>
#include "Nodes.h"

class CustomExprNode : public BaseNode {
public:
    std::string expr = "sin(a * TAU + t) * b";
    bool isEditing = false;

    CustomExprNode(float x, float y) : BaseNode("Custom Expr", x, y, 256, 210) {
        AddInput("a", PinDataType::Number);
        AddInput("b", PinDataType::Number);
        AddInput("c", PinDataType::Number);
        AddInput("d", PinDataType::Number);
        AddInput("trig", PinDataType::Bool);
        AddOutput("out", PinDataType::Number);
    }

    void Process(float time) override {
        float va = inputs[0].data.empty() ? 0.0f : inputs[0].data.front();
        float vb = inputs[1].data.empty() ? 1.0f : inputs[1].data.front();
        float vc = inputs[2].data.empty() ? 0.0f : inputs[2].data.front();
        float vd = inputs[3].data.empty() ? 0.0f : inputs[3].data.front();
        float vt = (!inputs[4].data.empty() && inputs[4].data.front() > 0.5f) ? 1.0f : 0.0f;

        ExprEval ev{ expr.c_str(), va, vb, vc, vd, time, vt };
        float res = ev.ParseExpr();
        if (!std::isfinite(res)) res = 0.0f;
        outputs[0].data = { res };
    }

    bool OnMouseDown(float lx, float ly) override {
        if (ly >= 158.0f && ly <= 188.0f && lx >= 6.0f && lx <= w - 6.0f) {
            isEditing = true;
            return true;
        }
        isEditing = false;
        return false;
    }

    void OnFocusLost() override { isEditing = false; }

    void OnTextInput(char ch) override {
        if (!isEditing) return;
        if (ch >= 32 && ch <= 126 && expr.size() < 48) expr += ch;
    }

    void OnBackspace() override {
        if (isEditing && !expr.empty()) expr.pop_back();
    }

    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        if (zoom < 0.4f) return;
        int boxH = std::max(14, (int)std::round(24.0f * zoom));
        c.FillRect(sx, sy, sw, boxH, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, boxH, isEditing ? 0xFF3B82F6 : th.uiBorder);

        std::string disp = isEditing ? (expr + "_") : expr;
        int maxChars = std::max(4, (sw - 10) / std::max(1, (int)std::round(10.0f * zoom)));
        if ((int)disp.size() > maxChars) disp = disp.substr(disp.size() - maxChars);
        c.DrawTextScaled(sx + (int)std::round(5.0f * zoom), sy + (int)std::round(5.0f * zoom), disp, th.uiText, zoom);

        float val = outputs[0].data.empty() ? 0.0f : outputs[0].data.front();
        int resY = sy + boxH + (int)std::round(4.0f * zoom);
        if (resY + (int)std::round(10.0f * zoom) <= sy + sh) {
            c.DrawTextScaled(sx + (int)std::round(4.0f * zoom), resY, "= " + FormatNum(val), 0xFFD71921, zoom);
        }
    }
};