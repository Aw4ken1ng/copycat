#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"

struct MenuCategory {
    std::string name;
    StringList items;
};

inline void SpawnNodeByCategory(NodeList& nodes, int cat, int sub, float sx, float sy) {
    if (cat == 0 && sub == 0) nodes.emplace_back(new NumberInputNode(sx, sy));
    if (cat == 0 && sub == 1) nodes.emplace_back(new SliderNode(sx, sy));
    if (cat == 0 && sub == 2) nodes.emplace_back(new BoolNode(sx, sy));
    if (cat == 0 && sub == 3) nodes.emplace_back(new ButtonNode(sx, sy));
    if (cat == 0 && sub == 4) nodes.emplace_back(new CommentNode(sx, sy));
    if (cat == 1 && sub == 0) nodes.emplace_back(new IfNode(sx, sy));
    if (cat == 1 && sub == 1) nodes.emplace_back(new CompareNode(sx, sy, 0));
    if (cat == 1 && sub == 2) nodes.emplace_back(new CompareNode(sx, sy, 1));
    if (cat == 1 && sub == 3) nodes.emplace_back(new CompareNode(sx, sy, 2));
    if (cat == 2 && sub == 0) nodes.emplace_back(new LogicGateNode(sx, sy, GateType::And));
    if (cat == 2 && sub == 1) nodes.emplace_back(new LogicGateNode(sx, sy, GateType::Or));
    if (cat == 2 && sub == 2) nodes.emplace_back(new LogicGateNode(sx, sy, GateType::Xor));
    if (cat == 2 && sub == 3) nodes.emplace_back(new NotNode(sx, sy));
    if (cat == 2 && sub == 4) nodes.emplace_back(new SRLatchNode(sx, sy));
    if (cat == 3 && sub == 0) nodes.emplace_back(new PulseNode(sx, sy));
    if (cat == 3 && sub == 1) nodes.emplace_back(new TimerNode(sx, sy));
    if (cat == 3 && sub == 2) nodes.emplace_back(new ClockNode(sx, sy));
    if (cat == 3 && sub == 3) nodes.emplace_back(new CounterNode(sx, sy));
    if (cat == 4 && sub == 0) nodes.emplace_back(new MathNode(sx, sy, MathOp::Add));
    if (cat == 4 && sub == 1) nodes.emplace_back(new MathNode(sx, sy, MathOp::Sub));
    if (cat == 4 && sub == 2) nodes.emplace_back(new MathNode(sx, sy, MathOp::Mul));
    if (cat == 4 && sub == 3) nodes.emplace_back(new MathNode(sx, sy, MathOp::Div));
    if (cat == 4 && sub == 4) nodes.emplace_back(new TrigNode(sx, sy, false));
    if (cat == 4 && sub == 5) nodes.emplace_back(new TrigNode(sx, sy, true));
    if (cat == 4 && sub == 6) nodes.emplace_back(new CustomExprNode(sx, sy));
    if (cat == 5 && sub == 0) nodes.emplace_back(new PointNode(sx, sy));
    if (cat == 5 && sub == 1) nodes.emplace_back(new DistanceNode(sx, sy));
    if (cat == 5 && sub == 2) nodes.emplace_back(new CircleNode(sx, sy));
    if (cat == 5 && sub == 3) nodes.emplace_back(new SegmentNode(sx, sy));
    if (cat == 5 && sub == 4) nodes.emplace_back(new VectorNode(sx, sy));
    if (cat == 5 && sub == 5) nodes.emplace_back(new FuncNode(sx, sy));
    if (cat == 5 && sub == 6) nodes.emplace_back(new MergeLayerNode(sx, sy));
    if (cat == 5 && sub == 7) nodes.emplace_back(new Plotter2DNode(sx, sy));
    if (cat == 6 && sub == 0) nodes.emplace_back(new InspectorNode(sx, sy));
    if (cat == 6 && sub == 1) nodes.emplace_back(new WaveGenNode(sx, sy));
    if (cat == 6 && sub == 2) nodes.emplace_back(new LineChartNode(sx, sy));
    if (cat == 6 && sub == 3) nodes.emplace_back(new BarChartNode(sx, sy));
    if (cat == 7 && sub == 0) nodes.emplace_back(new NoteFreqNode(sx, sy));
    if (cat == 7 && sub == 1) nodes.emplace_back(new SpeakerNode(sx, sy));
    if (cat == 7 && sub == 2) nodes.emplace_back(new StepSeq8Node(sx, sy));
    if (cat == 7 && sub == 3) nodes.emplace_back(new ScaleNode(sx, sy));
    if (cat == 7 && sub == 4) nodes.emplace_back(new ADSRNode(sx, sy));
    if (cat == 7 && sub == 5) nodes.emplace_back(new GlyphPercNode(sx, sy));
    if (cat == 8 && sub == 0) nodes.emplace_back(new FactorialNode(sx, sy));
    if (cat == 8 && sub == 1) nodes.emplace_back(new PermuteNode(sx, sy));
    if (cat == 8 && sub == 2) nodes.emplace_back(new CombineNode(sx, sy));
    if (cat == 8 && sub == 3) nodes.emplace_back(new ProbabilityNode(sx, sy));
    if (cat == 8 && sub == 4) nodes.emplace_back(new RandomNode(sx, sy));
    if (cat == 8 && sub == 5) nodes.emplace_back(new StatsNode(sx, sy));
}

struct ContextMenu {
    bool isOpen = false;
    bool isClosing = false;
    float animAlpha = 0.0f;
    float subAnimAlpha = 0.0f;
    int prevSubKey = -1;

    int screenX = 0, screenY = 0;
    float spawnWorldX = 0.0f, spawnWorldY = 0.0f;
    int targetNodeIdx = -1;
    int targetLinkIdx = -1;
    int activeCategory = -1;
    bool settingsSubOpen = false;

    int editingSettingIdx = -1;
    std::string settingEditBuffer;

    const int width = 230;
    const int subWidth = 220;
    const int itemHeight = 34;

    bool IsInteractive() const {
        return isOpen && !isClosing;
    }

    int GetClampedX(int winW) const {
        return std::clamp(screenX, 8, std::max(8, winW - width - 8));
    }

    int GetClampedY(int winH, int itemCount) const {
        int estH = std::max(1, itemCount) * itemHeight;
        return std::clamp(screenY, 48, std::max(48, winH - estH - 32));
    }

    int GetSubX(int winW) const {
        int cx = GetClampedX(winW);
        bool openLeft = (cx + width + subWidth + 12 > winW);
        int raw = openLeft ? (cx - subWidth - 2) : (cx + width + 2);
        return std::clamp(raw, 8, std::max(8, winW - subWidth - 8));
    }

    int GetSubY(int winH, int mainCount, int rowOffset, int subCount) const {
        int cy = GetClampedY(winH, mainCount) + rowOffset * itemHeight;
        int subH = std::max(1, subCount) * itemHeight;
        return std::clamp(cy, 48, std::max(48, winH - subH - 32));
    }

    void Open(int sx, int sy, float wx, float wy) {
        isOpen = true;
        isClosing = false;
        animAlpha = 0.0f;
        subAnimAlpha = 0.0f;
        prevSubKey = -1;
        screenX = sx;
        screenY = sy;
        spawnWorldX = wx;
        spawnWorldY = wy;
        targetNodeIdx = -1;
        targetLinkIdx = -1;
        activeCategory = -1;
        settingsSubOpen = false;
        editingSettingIdx = -1;
        settingEditBuffer.clear();
    }

    void Close() {
        if (!isOpen) return;
        isClosing = true;
        editingSettingIdx = -1;
        settingEditBuffer.clear();
    }

    void Update(float dt) {
        if (!isOpen) return;

        if (!isClosing) {
            animAlpha = std::min(1.0f, animAlpha + dt * 9.0f);
        } else {
            animAlpha = std::max(0.0f, animAlpha - dt * 10.0f);
            if (animAlpha <= 0.001f) {
                isOpen = false;
                isClosing = false;
                settingsSubOpen = false;
                targetNodeIdx = -1;
                targetLinkIdx = -1;
                activeCategory = -1;
                return;
            }
        }

        int curSubKey = -1;
        if (targetNodeIdx == -1 && targetLinkIdx == -1 && activeCategory >= 0) {
            curSubKey = activeCategory;
        } else if (targetNodeIdx != -1 && settingsSubOpen) {
            curSubKey = 100;
        }

        if (curSubKey != prevSubKey) {
            prevSubKey = curSubKey;
            subAnimAlpha = 0.0f;
        }
        if (curSubKey != -1) {
            subAnimAlpha = std::min(1.0f, subAnimAlpha + dt * 9.5f);
        }
    }

    static float EaseOutCubic(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        float u = 1.0f - t;
        return 1.0f - u * u * u;
    }

    static uint32_t BlendColor(uint32_t target, uint32_t bg, float alpha) {
        alpha = std::clamp(alpha, 0.0f, 1.0f);
        if (alpha >= 0.99f) return target;
        int r0 = (bg >> 16) & 0xFF, g0 = (bg >> 8) & 0xFF, b0 = bg & 0xFF;
        int r1 = (target >> 16) & 0xFF, g1 = (target >> 8) & 0xFF, b1 = target & 0xFF;
        int r = r0 + (int)((r1 - r0) * alpha);
        int g = g0 + (int)((g1 - g0) * alpha);
        int b = b0 + (int)((b1 - b0) * alpha);
        return 0xFF000000 | (r << 16) | (g << 8) | b;
    }

    std::vector<MenuCategory> GetCategories() const {
        return {
            { "Constants",   { "Number", "Number Slider", "T/F Bool", "Button", "Comment" } },
            { "Logic",       { "? If", "> Greater", "< Less", "= Equal" } },
            { "Gates",       { "& And", "Or", "Xor", "! Not", "SR Latch" } },
            { "Time",        { "Pulse", "Timer", "Clock", "Counter" } },
            { "Mathematics", { "+ Add", "- Sub", "* Mul", "/ Div", "Sin", "Cos", "Custom Expr" } },
            { "Geometry",    { "Point.ByCoords", "DistanceTo", "Circle.Radius", "Segment", "Vector", "Func f(x)", "Merge", "2D Plotter" } },
            { "Visual",      { "Inspector", "Wave Gen", "Line Chart", "Bar Chart" } },
            { "Audio",       { "Note -> Freq", "Speaker", "Step Seq 8", "Scale", "ADSR", "Glyph Perc" } },
            { "Probability", { "n! Factorial", "nPr Permute", "nCr Combine", "P(A) Prob", "Random", "Stats" } }
        };
    }

    StringList GetNodeActions(const BaseNode* targetNode) const {
        StringList actions;
        if (targetNode && !targetNode->GetSettingsMenu(-1, "").empty()) {
            actions.push_back("Settings");
        }
        actions.push_back((targetNode && targetNode->hasBreakpoint) ? "Remove Break" : "Breakpoint");
        actions.push_back("Delete");
        return actions;
    }

    void UpdateHover(int winW, int winH, int mx, int my, const BaseNode* targetNode) {
        if (!IsInteractive()) return;
        int cx = GetClampedX(winW);

        if (targetNodeIdx == -1 && targetLinkIdx == -1) {
            auto cats = GetCategories();
            int cy = GetClampedY(winH, (int)cats.size());
            int totalH = (int)cats.size() * itemHeight;
            if (mx >= cx && mx < cx + width && my >= cy && my < cy + totalH) {
                activeCategory = (my - cy) / itemHeight;
            }
        } else if (targetNode && editingSettingIdx == -1) {
            auto actions = GetNodeActions(targetNode);
            int cy = GetClampedY(winH, (int)actions.size());
            int totalH = (int)actions.size() * itemHeight;
                if (mx >= cx && mx < cx + width && my >= cy && my < cy + totalH) {
                int hovered = (my - cy) / itemHeight;
                settingsSubOpen = (actions.at(hovered) == "Settings");
            }
        }
    }
    void Draw(Canvas& c, int winW, int winH, int mx, int my, const BaseNode* targetNode, const ThemePalette& baseTh) const {
        if (!isOpen || animAlpha <= 0.001f) return;
        float a = EaseOutCubic(animAlpha);
        int slideY = (int)std::round((1.0f - a) * -8.0f);
        int cx = GetClampedX(winW);
        ThemePalette th = baseTh;
        th.nodeShadow  = BlendColor(baseTh.nodeShadow,  baseTh.canvasBg, a);
        th.uiPanelBg   = BlendColor(baseTh.uiPanelBg,   baseTh.canvasBg, a);
        th.uiHoverBg   = BlendColor(baseTh.uiHoverBg,   baseTh.canvasBg, a);
        th.uiBorder    = BlendColor(baseTh.uiBorder,    baseTh.canvasBg, a);
        th.uiText      = BlendColor(baseTh.uiText,      th.uiPanelBg,    a);
        th.nodeSubText = BlendColor(baseTh.nodeSubText, th.uiPanelBg,    a);
        uint32_t redCol = BlendColor(0xFFD71921, th.uiPanelBg, a);
        uint32_t whiteOnRed = BlendColor(0xFFFFFFFF, 0xFFD71921, a);
        if (targetLinkIdx != -1) {
            int cy = GetClampedY(winH, 1);
            int baseY = cy + slideY;
            int totalH = itemHeight;
            bool hovered = IsInteractive() && (mx >= cx && mx < cx + width && my >= cy && my < cy + totalH);
            c.FillRect(cx + 4, baseY + 4, width, totalH, th.nodeShadow);
            c.FillRect(cx, baseY, width, totalH, th.uiPanelBg);
            if (hovered) c.FillRect(cx + 2, baseY + 2, width - 4, itemHeight - 4, redCol);
            c.DrawText(cx + 12, baseY + 9, "Delete Wire", hovered ? whiteOnRed : th.uiText, 1);
            c.DrawRect(cx, baseY, width, totalH, th.uiBorder);
            return;
        }
        if (targetNodeIdx != -1 && targetNode) {
            auto actions = GetNodeActions(targetNode);
            int cy = GetClampedY(winH, (int)actions.size());
            int baseY = cy + slideY;
            int totalH = (int)actions.size() * itemHeight;
            int hovered = -1;
            if (IsInteractive() && mx >= cx && mx < cx + width && my >= cy && my < cy + totalH) {
                hovered = (my - cy) / itemHeight;
            }
            c.FillRect(cx + 4, baseY + 4, width, totalH, th.nodeShadow);
            c.FillRect(cx, baseY, width, totalH, th.uiPanelBg);
            for (int i = 0; i < (int)actions.size(); ++i) {
                int iy = baseY + i * itemHeight;
                bool isSettings = (actions.at(i) == "Settings");
                bool isDel = (actions.at(i) == "Delete");
                bool isAct = (i == hovered || (isSettings && settingsSubOpen));
                if (isAct) c.FillRect(cx + 2, iy + 2, width - 4, itemHeight - 4, isDel ? redCol : th.uiHoverBg);
                c.DrawText(cx + 12, iy + 9, actions.at(i), (isAct && isDel) ? whiteOnRed : th.uiText, 1);
                if (isSettings) c.DrawText(cx + width - 22, iy + 9, ">", th.nodeSubText, 1);
            }
            c.DrawRect(cx, baseY, width, totalH, th.uiBorder);
            if (settingsSubOpen && subAnimAlpha > 0.001f) {
                float sa = a * EaseOutCubic(subAnimAlpha);
                bool openLeft = (cx + width + subWidth + 12 > winW);
                int subSlideX = (int)std::round((1.0f - EaseOutCubic(subAnimAlpha)) * (openLeft ? 10.0f : -10.0f));
                auto setItems = targetNode->GetSettingsMenu(editingSettingIdx, settingEditBuffer);
                int rawSubX = GetSubX(winW);
                int rawSubY = GetSubY(winH, (int)actions.size(), 0, (int)setItems.size());
                int subX = rawSubX + subSlideX;
                int subY = rawSubY + slideY;
                int subH = (int)setItems.size() * itemHeight;
                int subHover = -1;
                if (IsInteractive() && mx >= rawSubX && mx < rawSubX + subWidth &&
                    my >= rawSubY && my < rawSubY + subH) {
                    subHover = (my - rawSubY) / itemHeight;
                }
                uint32_t sShadow = BlendColor(baseTh.nodeShadow, baseTh.canvasBg, sa);
                uint32_t sBg     = BlendColor(baseTh.uiPanelBg,  baseTh.canvasBg, sa);
                uint32_t sHover  = BlendColor(baseTh.uiHoverBg,  baseTh.canvasBg, sa);
                uint32_t sBorder = BlendColor(baseTh.uiBorder,   baseTh.canvasBg, sa);
                uint32_t sText   = BlendColor(baseTh.uiText,     sBg,             sa);
                c.FillRect(subX + 4, subY + 4, subWidth, subH, sShadow);
                c.FillRect(subX, subY, subWidth, subH, sBg);
                for (int j = 0; j < (int)setItems.size(); ++j) {
                    int jy = subY + j * itemHeight;
                    if (j == editingSettingIdx || j == subHover) c.FillRect(subX + 2, jy + 2, subWidth - 4, itemHeight - 4, sHover);
                    c.DrawText(subX + 12, jy + 9, setItems.at(j), sText, 1);
                }
                c.DrawRect(subX, subY, subWidth, subH, sBorder);
            }
            return;
        }
        auto cats = GetCategories();
        int cy = GetClampedY(winH, (int)cats.size());
        int baseY = cy + slideY;
        int totalH = (int)cats.size() * itemHeight;
        c.FillRect(cx + 4, baseY + 4, width, totalH, th.nodeShadow);
        c.FillRect(cx, baseY, width, totalH, th.uiPanelBg);
        for (int i = 0; i < (int)cats.size(); ++i) {
            int iy = baseY + i * itemHeight;
            if (i == activeCategory) c.FillRect(cx + 2, iy + 2, width - 4, itemHeight - 4, th.uiHoverBg);
            c.DrawText(cx + 12, iy + 9, cats.at(i).name, th.uiText, 1);
            c.DrawText(cx + width - 22, iy + 9, ">", th.nodeSubText, 1);
        }
        c.DrawRect(cx, baseY, width, totalH, th.uiBorder);
        if (activeCategory >= 0 && activeCategory < (int)cats.size() && subAnimAlpha > 0.001f) {
            float sa = a * EaseOutCubic(subAnimAlpha);
            bool openLeft = (cx + width + subWidth + 12 > winW);
            int subSlideX = (int)std::round((1.0f - EaseOutCubic(subAnimAlpha)) * (openLeft ? 10.0f : -10.0f));
            const auto& subItems = cats.at(activeCategory).items;
            int rawSubX = GetSubX(winW);
            int rawSubY = GetSubY(winH, (int)cats.size(), activeCategory, (int)subItems.size());
            int subX = rawSubX + subSlideX;
            int subY = rawSubY + slideY;
            int subH = (int)subItems.size() * itemHeight;
            int subHover = -1;
            if (IsInteractive() && mx >= rawSubX && mx < rawSubX + subWidth &&
                my >= rawSubY && my < rawSubY + subH) {
                subHover = (my - rawSubY) / itemHeight;
            }
            uint32_t sShadow = BlendColor(baseTh.nodeShadow, baseTh.canvasBg, sa);
            uint32_t sBg     = BlendColor(baseTh.uiPanelBg,  baseTh.canvasBg, sa);
            uint32_t sHover  = BlendColor(baseTh.uiHoverBg,  baseTh.canvasBg, sa);
            uint32_t sBorder = BlendColor(baseTh.uiBorder,   baseTh.canvasBg, sa);
            uint32_t sText   = BlendColor(baseTh.uiText,     sBg,             sa);
            c.FillRect(subX + 4, subY + 4, subWidth, subH, sShadow);
            c.FillRect(subX, subY, subWidth, subH, sBg);
            for (int j = 0; j < (int)subItems.size(); ++j) {
                int jy = subY + j * itemHeight;
                if (j == subHover) c.FillRect(subX + 2, jy + 2, subWidth - 4, itemHeight - 4, sHover);
                c.DrawText(subX + 12, jy + 9, subItems.at(j), sText, 1);
            }
            c.DrawRect(subX, subY, subWidth, subH, sBorder);
        }
    }
};