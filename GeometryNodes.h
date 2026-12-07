#pragma once
#include "Nodes.h"

struct FormulaEval {
    const std::string& expr;
    size_t pos = 0;
    float xVal = 0.0f, aVal = 1.0f, bVal = 0.0f;
    void SkipSpaces() {
        while (pos < expr.size() && expr.at(pos) == ' ') pos++;
    }
    float ParseExpr() {
        float v = ParseTerm();
        while (true) {
            SkipSpaces();
            if (pos < expr.size() && expr.at(pos) == '+') { pos++; v += ParseTerm(); }
            else if (pos < expr.size() && expr.at(pos) == '-') { pos++; v -= ParseTerm(); }
            else break;
        }
        return v;
    }
    float ParseTerm() {
        float v = ParsePower();
        while (true) {
            SkipSpaces();
            if (pos < expr.size() && expr.at(pos) == '*') { pos++; v *= ParsePower(); }
            else if (pos < expr.size() && expr.at(pos) == '/') {
                pos++;
                float d = ParsePower();
                v = (std::abs(d) > 1e-6f) ? (v / d) : NAN;
            } else break;
        }
        return v;
    }
    float ParsePower() {
        float base = ParseFactor();
        SkipSpaces();
        if (pos < expr.size() && expr.at(pos) == '^') {
            pos++;
            float exp = ParsePower();
            return std::pow(base, exp);
        }
        return base;
    }
    float ParseFactor() {
        SkipSpaces();
        if (pos >= expr.size()) return 0.0f;
        char c = expr.at(pos);
        if (c == '+') { pos++; return ParseFactor(); }
        if (c == '-') { pos++; return -ParseFactor(); }
        if (c == '(') {
            pos++;
            float v = ParseExpr();
            SkipSpaces();
            if (pos < expr.size() && expr.at(pos) == ')') pos++;
            return v;
        }
        if ((c >= '0' && c <= '9') || c == '.') {
            size_t start = pos;
            while (pos < expr.size() && ((expr.at(pos) >= '0' && expr.at(pos) <= '9') || expr.at(pos) == '.')) pos++;
            try { return std::stof(expr.substr(start, pos - start)); } catch (...) { return 0.0f; }
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            size_t start = pos;
            while (pos < expr.size() && ((expr.at(pos) >= 'a' && expr.at(pos) <= 'z') || (expr.at(pos) >= 'A' && expr.at(pos) <= 'Z'))) pos++;
            std::string id = expr.substr(start, pos - start);
            if (id == "x" || id == "X") return xVal;
            if (id == "a" || id == "A") return aVal;
            if (id == "b" || id == "B") return bVal;
            if (id == "pi" || id == "PI") return 3.14159265f;
            SkipSpaces();
            if (pos < expr.size() && expr.at(pos) == '(') {
                pos++;
                float arg = ParseExpr();
                SkipSpaces();
                if (pos < expr.size() && expr.at(pos) == ')') pos++;
                if (id == "sin") return std::sin(arg);
                if (id == "cos") return std::cos(arg);
                if (id == "tan") return std::tan(arg);
                if (id == "abs") return std::abs(arg);
                if (id == "sqrt") return (arg >= 0.0f) ? std::sqrt(arg) : NAN;
            }
        }
        return 0.0f;
    }
};

inline FloatList PackGeomItems(const GeomItemList& items) {
    FloatList buf;
    for (const auto& it : items) {
        buf.push_back((float)it.kind);
        buf.push_back((float)it.color);
        buf.push_back((float)it.pts.size());
        for (float p : it.pts) buf.push_back(p);
    }
    return buf;
}

inline GeomItemList UnpackGeomItems(const FloatList& buf) {
    GeomItemList items;
    size_t i = 0;
    while (i + 2 < buf.size()) {
        int kind = (int)buf.at(i);
        uint32_t col = (uint32_t)buf.at(i + 1);
        size_t cnt = (size_t)buf.at(i + 2);
        i += 3;
        if (i + cnt > buf.size()) break;
        GeomItem it{kind, {}, col, ""};
        for (size_t k = 0; k < cnt; ++k) it.pts.push_back(buf.at(i + k));
        i += cnt;
        items.push_back(std::move(it));
    }
    return items;
}

class PointNode : public BaseNode {
public:
    PointNode(float x, float y) : BaseNode("Point.ByCoords", x, y, 224.0f, 112.0f) {
        AddInput("x", PinDataType::Number);
        AddInput("y", PinDataType::Number);
        AddOutput("Point", PinDataType::Point);
        AddOutput("Layer", PinDataType::Layer);
    }
    void Process(float) override {
        float px = inputs.at(0).data.empty() ? 0.0f : inputs.at(0).data.front();
        float py = inputs.at(1).data.empty() ? 0.0f : inputs.at(1).data.front();
        outputs.at(0).data = { px, py };
        outputs.at(1).data = PackGeomItems({ {0, {px, py}, 0xFFD97706, ""} });
    }
};

class DistanceNode : public BaseNode {
public:
    DistanceNode(float x, float y) : BaseNode("DistanceTo", x, y, 224.0f, 112.0f) {
        AddInput("ptA", PinDataType::Point);
        AddInput("ptB", PinDataType::Point);
        AddOutput("dist", PinDataType::Number);
    }
    void Process(float) override {
        float x0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(0) : 0.0f;
        float y0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(1) : 0.0f;
        float x1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(0) : 0.0f;
        float y1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(1) : 0.0f;
        outputs.front().data = { std::hypot(x1 - x0, y1 - y0) };
    }
};

class CircleNode : public BaseNode {
public:
    CircleNode(float x, float y) : BaseNode("Circle.Radius", x, y, 224.0f, 112.0f) {
        AddInput("center", PinDataType::Point);
        AddInput("radius", PinDataType::Number);
        AddOutput("Circle", PinDataType::Layer);
    }
    void Process(float) override {
        float cx = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(0) : 0.0f;
        float cy = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(1) : 0.0f;
        float r  = inputs.at(1).data.empty() ? 2.0f : std::abs(inputs.at(1).data.front());
        FloatList pts;
        const int segs = 96;
        for (int i = 0; i <= segs; ++i) {
            float ang = (float)i / segs * 6.2831853f;
            pts.push_back(cx + r * std::cos(ang));
            pts.push_back(cy + r * std::sin(ang));
        }
        outputs.front().data = PackGeomItems({ {3, pts, 0xFF059669, ""} });
    }
};

class SegmentNode : public BaseNode {
public:
    SegmentNode(float x, float y) : BaseNode("Segment", x, y, 192.0f, 112.0f) {
        AddInput("A", PinDataType::Point);
        AddInput("B", PinDataType::Point);
        AddOutput("Layer", PinDataType::Layer);
    }
    void Process(float) override {
        float x0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(0) : 0.0f;
        float y0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(1) : 0.0f;
        float x1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(0) : 1.0f;
        float y1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(1) : 1.0f;
        outputs.front().data = PackGeomItems({ {1, {x0, y0, x1, y1}, 0xFF3B82F6, ""} });
    }
};

class VectorNode : public BaseNode {
public:
    VectorNode(float x, float y) : BaseNode("Vector", x, y, 192.0f, 112.0f) {
        AddInput("from", PinDataType::Point);
        AddInput("to", PinDataType::Point);
        AddOutput("Layer", PinDataType::Layer);
    }
    void Process(float) override {
        float x0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(0) : 0.0f;
        float y0 = inputs.at(0).data.size() >= 2 ? inputs.at(0).data.at(1) : 0.0f;
        float x1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(0) : 2.0f;
        float y1 = inputs.at(1).data.size() >= 2 ? inputs.at(1).data.at(1) : 2.0f;
        outputs.front().data = PackGeomItems({ {2, {x0, y0, x1, y1}, 0xFFD71921, ""} });
    }
};
class FuncNode : public BaseNode {
public:
    std::string formula = "a*sin(x)+b";
    bool isEditing = false;
    FuncNode(float x, float y) : BaseNode("Func f(x)", x, y, 256.0f, 128.0f) {
        AddInput("a", PinDataType::Number);
        AddInput("b", PinDataType::Number);
        AddOutput("Layer", PinDataType::Layer);
    }
    bool OnMouseDown(float, float ly) override {
        if (ly >= 80.0f) { isEditing = true; return true; }
        return false;
    }
    void OnTextInput(char ch) override {
        if (isEditing && formula.size() < 24 && ch >= 32 && ch <= 126) formula += ch;
    }
    void OnBackspace() override {
        if (isEditing && !formula.empty()) formula.pop_back();
    }
    void OnFocusLost() override { isEditing = false; }
    void Process(float) override {
        float a = inputs.at(0).data.empty() ? 1.0f : inputs.at(0).data.front();
        float b = inputs.at(1).data.empty() ? 0.0f : inputs.at(1).data.front();
        FloatList pts;
        const int samples = 240;
        float xMin = -10.0f, xMax = 10.0f;
        for (int i = 0; i <= samples; ++i) {
            float xv = xMin + (xMax - xMin) * ((float)i / samples);
            FormulaEval ev{formula, 0, xv, a, b};
            float yv = ev.ParseExpr();
            pts.push_back(xv);
            pts.push_back(yv);
        }
        outputs.front().data = PackGeomItems({ {3, pts, 0xFF059669, ""} });
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, isEditing ? 0xFF3B82F6 : th.nodeBorder);
        if (zoom >= 0.35f) {
            std::string disp = isEditing ? (formula + "_") : formula;
            int textH = (int)std::round(14.0f * zoom);
            c.DrawTextScaled(sx + (int)std::round(6.0f * zoom), sy + (sh - textH) / 2, disp, th.nodeText, zoom);
        }
    }
};
class MergeLayerNode : public BaseNode {
public:
    MergeLayerNode(float x, float y) : BaseNode("Merge", x, y, 176.0f, 112.0f) {
        AddInput("L1", PinDataType::Layer);
        AddInput("L2", PinDataType::Layer);
        AddOutput("out", PinDataType::Layer);
    }
    void Process(float) override {
        FloatList merged = inputs.at(0).data;
        const auto& l2 = inputs.at(1).data;
        merged.insert(merged.end(), l2.begin(), l2.end());
        outputs.front().data = std::move(merged);
    }
};
class Plotter2DNode : public BaseNode {
public:
    float range = 10.0f;
    Plotter2DNode(float x, float y) : BaseNode("2D Plotter", x, y, 320.0f, 288.0f) {
        AddInput("scene", PinDataType::Layer);
    }
    StringList GetSettingsMenu(int editingIdx, const std::string& editBuf) const override {
        return { "Range: " + (editingIdx == 0 ? (editBuf + "_") : FormatNum(range)) };
    }
    void ApplySettingValue(int idx, float newVal) override {
        if (idx == 0) range = std::clamp(std::abs(newVal), 1.0f, 100.0f);
    }
    void DrawContent(Canvas& c, int sx, int sy, int sw, int sh, float zoom, const ThemePalette& th) override {
        c.FillRect(sx, sy, sw, sh, th.inputBoxBg);
        c.DrawRect(sx, sy, sw, sh, th.nodeBorder);
        int cx = sx + sw / 2;
        int cy = sy + sh / 2;
        float scaleX = (sw - 16) / (2.0f * range);
        float scaleY = (sh - 16) / (2.0f * range);
        auto ToPlotX = [&](float wx) { return cx + (int)std::round(wx * scaleX); };
        auto ToPlotY = [&](float wy) { return cy - (int)std::round(wy * scaleY); };
        float step = (range <= 10.0f) ? 1.0f : ((range <= 25.0f) ? 5.0f : 10.0f);
        for (float v = step; v <= range; v += step) {
            int px1 = ToPlotX(v), px2 = ToPlotX(-v);
            int py1 = ToPlotY(v), py2 = ToPlotY(-v);
            if (px1 < sx + sw - 2) c.FillRect(px1, cy - 2, 1, 5, th.nodeSubText);
            if (px2 > sx + 2)      c.FillRect(px2, cy - 2, 1, 5, th.nodeSubText);
            if (py1 > sy + 2)      c.FillRect(cx - 2, py1, 5, 1, th.nodeSubText);
            if (py2 < sy + sh - 2) c.FillRect(cx - 2, py2, 5, 1, th.nodeSubText);
        }
        c.FillRect(sx + 2, cy, sw - 4, 1, th.nodeSubText);
        c.FillRect(cx, sy + 2, 1, sh - 4, th.nodeSubText);
        if (zoom >= 0.4f) {
            c.DrawTextScaled(sx + sw - (int)std::round(28.0f * zoom), cy + (int)std::round(5.0f * zoom), FormatNum(range), th.nodeSubText, zoom);
            c.DrawTextScaled(cx + (int)std::round(5.0f * zoom), sy + (int)std::round(4.0f * zoom), FormatNum(range), th.nodeSubText, zoom);
        }
        auto items = UnpackGeomItems(inputs.front().data);
        int thick = std::max(1, (int)std::round(2.0f * zoom));
        auto InsideBox = [&](int px, int py) {
            return px >= sx + 2 && px <= sx + sw - 3 && py >= sy + 2 && py <= sy + sh - 3;
        };
        for (const auto& it : items) {
            if (it.kind == 0 && it.pts.size() >= 2) {
                int px = ToPlotX(it.pts.at(0));
                int py = ToPlotY(it.pts.at(1));
                if (InsideBox(px, py)) c.FillCircle(px, py, std::max(3, (int)(4 * zoom)), it.color);
            } else if (it.kind == 1 && it.pts.size() >= 4) {
                int x0 = std::clamp(ToPlotX(it.pts.at(0)), sx + 2, sx + sw - 3);
                int y0 = std::clamp(ToPlotY(it.pts.at(1)), sy + 2, sy + sh - 3);
                int x1 = std::clamp(ToPlotX(it.pts.at(2)), sx + 2, sx + sw - 3);
                int y1 = std::clamp(ToPlotY(it.pts.at(3)), sy + 2, sy + sh - 3);
                c.DrawLine(x0, y0, x1, y1, it.color, thick);
            } else if (it.kind == 2 && it.pts.size() >= 4) {
                int x0 = std::clamp(ToPlotX(it.pts.at(0)), sx + 2, sx + sw - 3);
                int y0 = std::clamp(ToPlotY(it.pts.at(1)), sy + 2, sy + sh - 3);
                int x1 = std::clamp(ToPlotX(it.pts.at(2)), sx + 2, sx + sw - 3);
                int y1 = std::clamp(ToPlotY(it.pts.at(3)), sy + 2, sy + sh - 3);
                c.DrawArrow(x0, y0, x1, y1, it.color, thick);
            } else if (it.kind == 3 && it.pts.size() >= 4) {
                for (size_t k = 0; k + 3 < it.pts.size(); k += 2) {
                    float wx0 = it.pts.at(k),     wy0 = it.pts.at(k + 1);
                    float wx1 = it.pts.at(k + 2), wy1 = it.pts.at(k + 3);
                    if (!std::isfinite(wy0) || !std::isfinite(wy1)) continue;
                    int x0 = ToPlotX(wx0), y0 = ToPlotY(wy0);
                    int x1 = ToPlotX(wx1), y1 = ToPlotY(wy1);
                    if (InsideBox(x0, y0) && InsideBox(x1, y1)) c.DrawLine(x0, y0, x1, y1, it.color, thick);
                }
            }
        }
    }
};