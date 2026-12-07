#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cmath>
#include "Canvas.h"
#include "Nodes.h"

struct QuickSearchItem {
    std::string name;
    std::string category;
    int catIdx;
    int subIdx;
};

class QuickNodePalette {
public:
    bool isOpen = false;
    std::string query;
    int selectedIdx = 0;
    float spawnWorldX = 0.0f;
    float spawnWorldY = 0.0f;

    static std::vector<QuickSearchItem> GetAllItems() {
        return {
            { "Number",         "Constants",   0, 0 },
            { "Number Slider",  "Constants",   0, 1 },
            { "T/F Bool",       "Constants",   0, 2 },
            { "Button",         "Constants",   0, 3 },
            { "Comment",        "Constants",   0, 4 },
            { "? If",           "Logic",       1, 0 },
            { "> Greater",      "Logic",       1, 1 },
            { "< Less",         "Logic",       1, 2 },
            { "= Equal",        "Logic",       1, 3 },
            { "& And",          "Gates",       2, 0 },
            { "Or",             "Gates",       2, 1 },
            { "Xor",            "Gates",       2, 2 },
            { "! Not",          "Gates",       2, 3 },
            { "SR Latch",       "Gates",       2, 4 },
            { "Pulse",          "Time",        3, 0 },
            { "Timer",          "Time",        3, 1 },
            { "Clock",          "Time",        3, 2 },
            { "Counter",        "Time",        3, 3 },
            { "+ Add",          "Mathematics", 4, 0 },
            { "- Sub",          "Mathematics", 4, 1 },
            { "* Mul",          "Mathematics", 4, 2 },
            { "/ Div",          "Mathematics", 4, 3 },
            { "Sin",            "Mathematics", 4, 4 },
            { "Cos",            "Mathematics", 4, 5 },
            { "Point.ByCoords", "Geometry",    5, 0 },
            { "DistanceTo",     "Geometry",    5, 1 },
            { "Circle.Radius",  "Geometry",    5, 2 },
            { "Segment",        "Geometry",    5, 3 },
            { "Vector",         "Geometry",    5, 4 },
            { "Func f(x)",      "Geometry",    5, 5 },
            { "Merge",          "Geometry",    5, 6 },
            { "2D Plotter",     "Geometry",    5, 7 },
            { "Inspector",      "Visual",      6, 0 },
            { "Wave Gen",       "Visual",      6, 1 },
            { "Line Chart",     "Visual",      6, 2 },
            { "Bar Chart",      "Visual",      6, 3 },
            { "Note -> Freq",   "Audio",       7, 0 },
            { "Speaker",        "Audio",       7, 1 },
            { "n! Factorial",   "Probability", 8, 0 },
            { "nPr Permute",    "Probability", 8, 1 },
            { "nCr Combine",    "Probability", 8, 2 },
            { "P(A) Prob",      "Probability", 8, 3 },
            { "Random",         "Probability", 8, 4 },
            { "Stats",          "Probability", 8, 5 },
            { "Step Seq 8",     "Audio",       7, 2 },
            { "Scale",          "Audio",       7, 3 },
            { "ADSR",           "Audio",       7, 4 },
            { "Glyph Perc",     "Audio",       7, 5 },
        };
    }

    static std::string ToLower(const std::string& s) {
        std::string res = s;
        for (char& ch : res) ch = (char)std::tolower((unsigned char)ch);
        return res;
    }

    std::vector<QuickSearchItem> GetFiltered() const {
        auto all = GetAllItems();
        if (query.empty()) return all;
        std::string q = ToLower(query);
        std::vector<QuickSearchItem> out;
        for (const auto& it : all) {
            if (ToLower(it.name).find(q) != std::string::npos ||
                ToLower(it.category).find(q) != std::string::npos) {
                out.push_back(it);
            }
        }
        return out;
    }

    void Open(float wx, float wy) {
        isOpen = true;
        query.clear();
        selectedIdx = 0;
        spawnWorldX = wx;
        spawnWorldY = wy;
    }

    void Close() {
        isOpen = false;
        query.clear();
        selectedIdx = 0;
    }

    void OnTextInput(char ch) {
        if (!isOpen) return;
        if (ch >= 32 && ch <= 126 && query.size() < 24) {
            query += ch;
            selectedIdx = 0;
        }
    }

    bool OnKeyDown(SDL_Keycode key, QuickSearchItem& outChosen) {
        if (!isOpen) return false;
        auto items = GetFiltered();
        if (key == SDLK_ESCAPE) {
            Close();
            return false;
        }
        if (key == SDLK_BACKSPACE) {
            if (!query.empty()) { query.pop_back(); selectedIdx = 0; }
            return false;
        }
        if (key == SDLK_DOWN) {
            if (!items.empty()) selectedIdx = (selectedIdx + 1) % (int)items.size();
            return false;
        }
        if (key == SDLK_UP) {
            if (!items.empty()) selectedIdx = (selectedIdx - 1 + (int)items.size()) % (int)items.size();
            return false;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (!items.empty()) {
                int idx = std::clamp(selectedIdx, 0, (int)items.size() - 1);
                outChosen = items.at(idx);
                Close();
                return true;
            }
            Close();
        }
        return false;
    }

    bool OnMouseDown(int mx, int my, int screenW, int screenH, QuickSearchItem& outChosen) {
        if (!isOpen) return false;
        int boxW = 380;
        int rowH = 30;
        auto items = GetFiltered();
        int maxVis = std::min(8, (int)items.size());
        int totalH = 42 + maxVis * rowH + (items.empty() ? 30 : 0);
        int boxX = (screenW - boxW) / 2;
        int boxY = std::max(70, screenH / 5);

        if (mx < boxX || mx > boxX + boxW || my < boxY || my > boxY + totalH) {
            Close();
            return false;
        }
        if (my >= boxY + 42 && !items.empty()) {
            int row = (my - (boxY + 42)) / rowH;
            if (row >= 0 && row < maxVis) {
                outChosen = items.at(row);
                Close();
                return true;
            }
        }
        return false;
    }

    void Draw(Canvas& c, int screenW, int screenH, int mouseX, int mouseY, const ThemePalette& th) const {
        if (!isOpen) return;

        int boxW = 380;
        int rowH = 30;
        auto items = GetFiltered();
        int maxVis = std::min(8, (int)items.size());
        int totalH = 42 + maxVis * rowH + (items.empty() ? 30 : 0);
        int boxX = (screenW - boxW) / 2;
        int boxY = std::max(70, screenH / 5);

        c.FillRect(boxX + 6, boxY + 6, boxW, totalH, th.nodeShadow);
        c.FillRect(boxX, boxY, boxW, totalH, th.uiPanelBg);

        // Поле ввода поиска
        c.FillRect(boxX + 8, boxY + 8, boxW - 16, 26, th.inputBoxBg);
        c.DrawRect(boxX + 8, boxY + 8, boxW - 16, 26, 0xFF3B82F6);
        c.FillCircle(boxX + 20, boxY + 21, 4, 0xFF3B82F6);
        if (query.empty()) {
            c.DrawText(boxX + 32, boxY + 14, "Search node...", th.nodeSubText, 1);
        } else {
            c.DrawText(boxX + 32, boxY + 14, query + "_", th.uiText, 1);
        }

        if (items.empty()) {
            c.DrawText(boxX + 16, boxY + 48, "No matching nodes", th.nodeSubText, 1);
        } else {
            int sel = std::clamp(selectedIdx, 0, maxVis - 1);
            for (int i = 0; i < maxVis; ++i) {
                int ry = boxY + 42 + i * rowH;
                bool hov = (mouseX >= boxX && mouseX <= boxX + boxW && mouseY >= ry && mouseY < ry + rowH);
                if (i == sel || hov) {
                    c.FillRect(boxX + 4, ry + 2, boxW - 8, rowH - 4, th.uiHoverBg);
                }
                c.DrawText(boxX + 14, ry + 9, items.at(i).name, th.uiText, 1);

                std::string catTag = items.at(i).category;
                int cw = c.MeasureTextWidth(catTag, 1);
                c.DrawText(boxX + boxW - 14 - cw, ry + 9, catTag, th.nodeSubText, 1);
            }
        }

        c.DrawRect(boxX, boxY, boxW, totalH, th.uiBorder);
    }
};

inline void DrawIdeStatusBar(Canvas& c, int screenW, int screenH,
                             const std::string& activeProject,
                             bool isPaused, bool hasBreakHit,
                             int nodeCount, int linkCount,
                             float worldMouseX, float worldMouseY, float zoom,
                             const ThemePalette& th) {
    int barH = 24;
    int barY = screenH - barH;

    c.FillRect(0, barY, screenW, barH, th.uiPanelBg);
    c.FillRect(0, barY, screenW, 1, th.uiBorder);

    // 1. Статус симуляции и имя файла слева
    uint32_t dotCol = hasBreakHit ? 0xFFD71921 : (isPaused ? 0xFFF59E0B : 0xFF10B981);
    std::string stateTxt = hasBreakHit ? "BREAK" : (isPaused ? "PAUSED" : "RUNNING");
    c.FillCircle(14, barY + 12, 4, dotCol);
    c.DrawText(24, barY + 6, stateTxt, th.uiText, 1);

    std::string projTxt = "|  " + activeProject + ".ccat";
    c.DrawText(92, barY + 6, projTxt, th.nodeSubText, 1);

    // 2. Счётчики объектов, координаты курсора и масштаб справа
    int zoomPct = (int)std::round(zoom * 100.0f);
    std::string rightTxt = "NODES: " + std::to_string(nodeCount) +
                           "  WIRES: " + std::to_string(linkCount) +
                           "  |  X:" + std::to_string((int)std::round(worldMouseX)) +
                           " Y:" + std::to_string((int)std::round(worldMouseY)) +
                           "  |  " + std::to_string(zoomPct) + "%";
    int rw = c.MeasureTextWidth(rightTxt, 1);
    c.DrawText(screenW - rw - 14, barY + 6, rightTxt, th.uiText, 1);
}
