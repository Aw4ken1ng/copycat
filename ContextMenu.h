#pragma once
#include <string>
#include <vector>
#include "Canvas.h"
#include "Nodes.h"

struct MenuCategory {
    std::string name;
    StringList items;
};

struct ContextMenu {
    bool isOpen = false;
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

    void Close() {
        isOpen = false;
        settingsSubOpen = false;
        editingSettingIdx = -1;
        settingEditBuffer.clear();
        targetNodeIdx = -1;
        targetLinkIdx = -1;
    }

    std::vector<MenuCategory> GetCategories() const {
        return {
            { "Constants",   { "Number", "Number Slider", "T/F Bool", "Button", "Comment" } },
            { "Logic",       { "? If", "> Greater", "< Less", "= Equal" } },
            { "Gates",       { "& And", "Or", "Xor", "! Not", "SR Latch" } },
            { "Time",        { "Pulse", "Timer", "Clock", "Counter" } },
            { "Mathematics", { "+ Add", "- Sub", "* Mul", "/ Div", "Sin", "Cos" } },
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

    void UpdateHover(int mx, int my, const BaseNode* targetNode) {
        if (!isOpen) return;

        if (targetNodeIdx == -1 && targetLinkIdx == -1) {
            auto cats = GetCategories();
            int totalH = (int)cats.size() * itemHeight;
            if (mx >= screenX && mx < screenX + width &&
                my >= screenY && my < screenY + totalH) {
                activeCategory = (my - screenY) / itemHeight;
            }
        } else if (targetNode && editingSettingIdx == -1) {
            auto actions = GetNodeActions(targetNode);
            int totalH = (int)actions.size() * itemHeight;
            if (mx >= screenX && mx < screenX + width &&
                my >= screenY && my < screenY + totalH) {
                int hovered = (my - screenY) / itemHeight;
                settingsSubOpen = (actions.at(hovered) == "Settings");
            }
        }
    }

    void Draw(Canvas& c, int mx, int my, const BaseNode* targetNode, const ThemePalette& th) const {
        if (!isOpen) return;

        if (targetLinkIdx != -1) {
            int totalH = itemHeight;
            bool hovered = (mx >= screenX && mx < screenX + width && my >= screenY && my < screenY + totalH);
            c.FillRect(screenX + 4, screenY + 4, width, totalH, th.nodeShadow);
            c.FillRect(screenX, screenY, width, totalH, th.uiPanelBg);
            if (hovered) c.FillRect(screenX + 2, screenY + 2, width - 4, itemHeight - 4, 0xFFD71921);
            c.DrawText(screenX + 12, screenY + 9, "Delete Wire", hovered ? 0xFFFFFFFF : th.uiText, 1);
            c.DrawRect(screenX, screenY, width, totalH, th.uiBorder);
            return;
        }

        if (targetNodeIdx != -1 && targetNode) {
            auto actions = GetNodeActions(targetNode);
            int totalH = (int)actions.size() * itemHeight;
            int hovered = -1;
            if (mx >= screenX && mx < screenX + width && my >= screenY && my < screenY + totalH) {
                hovered = (my - screenY) / itemHeight;
            }

            c.FillRect(screenX + 4, screenY + 4, width, totalH, th.nodeShadow);
            c.FillRect(screenX, screenY, width, totalH, th.uiPanelBg);

            for (int i = 0; i < (int)actions.size(); ++i) {
                int iy = screenY + i * itemHeight;
                bool isSettings = (actions.at(i) == "Settings");
                bool isDel = (actions.at(i) == "Delete");
                bool isAct = (i == hovered || (isSettings && settingsSubOpen));
                if (isAct) {
                    c.FillRect(screenX + 2, iy + 2, width - 4, itemHeight - 4, isDel ? 0xFFD71921 : th.uiHoverBg);
                }
                c.DrawText(screenX + 12, iy + 9, actions.at(i), (isAct && isDel) ? 0xFFFFFFFF : th.uiText, 1);
                if (isSettings) c.DrawText(screenX + width - 22, iy + 9, ">", th.nodeSubText, 1);
            }
            c.DrawRect(screenX, screenY, width, totalH, th.uiBorder);

            if (settingsSubOpen) {
                auto setItems = targetNode->GetSettingsMenu(editingSettingIdx, settingEditBuffer);
                int subX = screenX + width + 2;
                int subY = screenY;
                int subH = (int)setItems.size() * itemHeight;

                int subHover = -1;
                if (mx >= subX && mx < subX + subWidth && my >= subY && my < subY + subH) {
                    subHover = (my - subY) / itemHeight;
                }

                c.FillRect(subX + 4, subY + 4, subWidth, subH, th.nodeShadow);
                c.FillRect(subX, subY, subWidth, subH, th.uiPanelBg);

                for (int j = 0; j < (int)setItems.size(); ++j) {
                    int jy = subY + j * itemHeight;
                    if (j == editingSettingIdx || j == subHover) {
                        c.FillRect(subX + 2, jy + 2, subWidth - 4, itemHeight - 4, th.uiHoverBg);
                    }
                    c.DrawText(subX + 12, jy + 9, setItems.at(j), th.uiText, 1);
                }
                c.DrawRect(subX, subY, subWidth, subH, th.uiBorder);
            }
            return;
        }

        auto cats = GetCategories();
        int totalH = (int)cats.size() * itemHeight;

        c.FillRect(screenX + 4, screenY + 4, width, totalH, th.nodeShadow);
        c.FillRect(screenX, screenY, width, totalH, th.uiPanelBg);

        for (int i = 0; i < (int)cats.size(); ++i) {
            int iy = screenY + i * itemHeight;
            if (i == activeCategory) c.FillRect(screenX + 2, iy + 2, width - 4, itemHeight - 4, th.uiHoverBg);
            c.DrawText(screenX + 12, iy + 9, cats.at(i).name, th.uiText, 1);
            c.DrawText(screenX + width - 22, iy + 9, ">", th.nodeSubText, 1);
        }
        c.DrawRect(screenX, screenY, width, totalH, th.uiBorder);

        if (activeCategory >= 0 && activeCategory < (int)cats.size()) {
            const auto& subItems = cats.at(activeCategory).items;
            int subX = screenX + width + 2;
            int subY = screenY + activeCategory * itemHeight;
            int subH = (int)subItems.size() * itemHeight;

            int subHover = -1;
            if (mx >= subX && mx < subX + subWidth && my >= subY && my < subY + subH) {
                subHover = (my - subY) / itemHeight;
            }

            c.FillRect(subX + 4, subY + 4, subWidth, subH, th.nodeShadow);
            c.FillRect(subX, subY, subWidth, subH, th.uiPanelBg);

            for (int j = 0; j < (int)subItems.size(); ++j) {
                int jy = subY + j * itemHeight;
                if (j == subHover) c.FillRect(subX + 2, jy + 2, subWidth - 4, itemHeight - 4, th.uiHoverBg);
                c.DrawText(subX + 12, jy + 9, subItems.at(j), th.uiText, 1);
            }
            c.DrawRect(subX, subY, subWidth, subH, th.uiBorder);
        }
    }
};