#pragma once
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <functional>
#include <filesystem>
#include <SDL.h>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"
#include "CodeExporter.h"

class NodeInspectorPanel {
public:
    static constexpr int TOP_OFFSET = 61; // Высота двухъярусной шапки (32px меню + 28px вкладки + 1px граница)
    static constexpr int BOTTOM_OFFSET = 26;

    bool isEnabled = true;
    bool isCollapsed = false;
    bool isResizing = false;
    int panelW = 288;

    // Параметры плавной анимации (0.0 .. 1.0)
    float enableAnim = 1.0f;
    float collapseAnim = 0.0f;

    BaseNode* lastTarget = nullptr;
    int editingIdx = -1;
    std::string editBuffer;

    std::vector<float> signalHistory;
    static constexpr int MAX_HISTORY = 140;

    std::vector<std::string> codeLines;
    int codeScrollLine = 0;
    int codeScrollCol = 0;
    float codeRefreshTimer = 0.0f;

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

    void ClearTarget() {
        lastTarget = nullptr;
        editingIdx = -1;
        editBuffer.clear();
        signalHistory.clear();
    }

    int GetExpandedWidth(int winW) const {
        return std::clamp(panelW, 240, std::max(260, winW / 2));
    }

    int GetActualWidth(int winW) const {
        if (enableAnim <= 0.001f) return 0;
        float expW = (float)GetExpandedWidth(winW);
        float colT = EaseOutCubic(collapseAnim);
        float curW = expW + (32.0f - expW) * colT;
        return (int)std::round(curW * EaseOutCubic(enableAnim));
    }

    bool IsPointInside(int mx, int my, int winW, int winH) const {
        if (!isEnabled || enableAnim < 0.5f) return false;
        int w = GetActualWidth(winW);
        return (mx >= winW - w && mx <= winW && my >= TOP_OFFSET && my <= winH - BOTTOM_OFFSET);
    }

    void ScrollHoriz(int deltaCols, int winW) {
        int pw = GetExpandedWidth(winW);
        int visChars = std::max(10, (pw - 24) / 10);
        int maxCol = std::max(0, GetMaxCodeLineLength() - visChars + 2);
        codeScrollCol = std::clamp(codeScrollCol + deltaCols, 0, maxCol);
    }

    int GetMaxCodeLineLength() const {
        int m = 0;
        for (const auto& s : codeLines) {
            if ((int)s.size() > m) m = (int)s.size();
        }
        return m;
    }

    void Update(float dt, BaseNode* target, bool simStepped,
                const NodeList& nodes, const LinkList& links, const std::string& projName) {
        float targetEn = isEnabled ? 1.0f : 0.0f;
        if (enableAnim < targetEn) enableAnim = std::min(targetEn, enableAnim + dt * 6.5f);
        else if (enableAnim > targetEn) enableAnim = std::max(targetEn, enableAnim - dt * 6.5f);

        float targetCol = isCollapsed ? 1.0f : 0.0f;
        if (collapseAnim < targetCol) collapseAnim = std::min(targetCol, collapseAnim + dt * 7.5f);
        else if (collapseAnim > targetCol) collapseAnim = std::max(targetCol, collapseAnim - dt * 7.5f);

        if (target != lastTarget) {
            lastTarget = target;
            editingIdx = -1;
            editBuffer.clear();
            signalHistory.clear();
        }

        if (!target) {
            codeRefreshTimer -= dt;
            if (codeRefreshTimer <= 0.0f) {
                codeRefreshTimer = 0.35f;
                std::string fullCode;
                std::string tmpDir = std::filesystem::temp_directory_path().string();
                CodeExporter::ExportToCpp(tmpDir, "live_preview", nodes, links, fullCode);
                codeLines.clear();
                size_t start = 0;
                while (start < fullCode.size()) {
                    size_t end = fullCode.find('\n', start);
                    if (end == std::string::npos) {
                        codeLines.push_back(fullCode.substr(start));
                        break;
                    }
                    codeLines.push_back(fullCode.substr(start, end - start));
                    start = end + 1;
                }
                int maxScroll = std::max(0, (int)codeLines.size() - 10);
                if (codeScrollLine > maxScroll) codeScrollLine = maxScroll;
            }
            return;
        }

        if (simStepped) {
            float val = 0.0f;
            if (!target->outputs.empty() && !target->outputs.at(0).data.empty()) {
                val = target->outputs.at(0).data.front();
            } else if (!target->inputs.empty() && !target->inputs.at(0).data.empty()) {
                val = target->inputs.at(0).data.front();
            }
            signalHistory.push_back(val);
            if ((int)signalHistory.size() > MAX_HISTORY) {
                signalHistory.erase(signalHistory.begin());
            }
        }
    }

    void HandleWheel(int wheelY, bool shiftHeld, int winW, int winH) {
        if (!isEnabled || isCollapsed || lastTarget != nullptr) return;
        if (shiftHeld) {
            ScrollHoriz(-wheelY * 4, winW);
        } else {
            int rowH = 18;
            int visLines = std::max(5, (winH - TOP_OFFSET - BOTTOM_OFFSET - 48) / rowH);
            int maxScroll = std::max(0, (int)codeLines.size() - visLines);
            codeScrollLine = std::clamp(codeScrollLine - wheelY * 3, 0, maxScroll);
        }
    }

    void HandleTextInput(char ch) {
        if (editingIdx == -1) return;
        if ((ch >= '0' && ch <= '9') || ch == '.' || (ch == '-' && editBuffer.empty())) {
            if (editBuffer.size() < 10) editBuffer += ch;
        }
    }

    bool HandleKeyDown(SDL_Keycode key, BaseNode* target, const std::function<void()>& pushUndo) {
        if (editingIdx == -1) return false;
        if (key == SDLK_BACKSPACE) {
            if (!editBuffer.empty()) editBuffer.pop_back();
            return true;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
            if (target && !editBuffer.empty() && editBuffer != "-" && editBuffer != ".") {
                try {
                    pushUndo();
                    target->ApplySettingValue(editingIdx, std::stof(editBuffer));
                } catch (...) {}
            }
            editingIdx = -1;
            editBuffer.clear();
            return true;
        }
        if (key == SDLK_ESCAPE) {
            editingIdx = -1;
            editBuffer.clear();
            return true;
        }
        return false;
    }

    int HandleMouseDown(int mx, int my, int winW, int winH, BaseNode* target,
                        const std::function<void()>& pushUndo,
                        const std::function<void()>& deleteSelected) {
        if (!isEnabled || enableAnim < 0.8f) return 0;
        int w = GetActualWidth(winW);
        int px = winW - w;
        int py = TOP_OFFSET;
        int ph = winH - TOP_OFFSET - BOTTOM_OFFSET;

        if (!isCollapsed && std::abs(mx - px) <= 6 && my >= py && my <= py + ph) {
            isResizing = true;
            return 1;
        }

        if (mx < px || mx > winW || my < py || my > py + ph) {
            editingIdx = -1;
            editBuffer.clear();
            return 0;
        }

        if (my >= py + 4 && my <= py + 32) {
            if (isCollapsed) {
                isCollapsed = false;
                return 1;
            }
            if (mx >= winW - 30 && mx <= winW - 6) {
                isCollapsed = true;
                editingIdx = -1;
                return 1;
            }
        }

        if (isCollapsed || !target) return 1;

        int curY = py + 36 + 56 + 10 + 22;
        curY += (int)target->inputs.size() * 20;
        curY += (int)target->outputs.size() * 20;
        curY += 12;

        if (!signalHistory.empty()) {
            curY += 20 + 68 + 14;
        }

        auto settings = target->GetSettingsMenu(-1, "");
        if (!settings.empty()) {
            curY += 22;
            for (int i = 0; i < (int)settings.size(); ++i) {
                if (my >= curY && my <= curY + 26 && mx >= px + 12 && mx <= winW - 12) {
                    pushUndo();
                    target->OnSettingAction(i);
                    editingIdx = i;
                    editBuffer.clear();
                    return 1;
                }
                curY += 30;
            }
            curY += 10;
        }

        int btnY = py + ph - 38;
        int halfW = (w - 30) / 2;
        if (my >= btnY && my <= btnY + 26) {
            if (mx >= px + 12 && mx <= px + 12 + halfW) {
                target->hasBreakpoint = !target->hasBreakpoint;
                target->isBreakHit = false;
                return 1;
            }
            if (mx >= px + 18 + halfW && mx <= winW - 12) {
                deleteSelected();
                return 1;
            }
        }

        return 1;
    }

    void HandleMouseDrag(int mx, int winW, float gridStep) {
        if (!isResizing) return;
        int rawW = winW - mx;
        int snapped = (int)(std::round((float)rawW / gridStep) * gridStep);
        panelW = std::clamp(snapped, 240, std::max(260, winW / 2));
    }

    void HandleMouseUp() {
        isResizing = false;
    }

    void Draw(Canvas& c, int winW, int winH, int mx, int my, const ThemePalette& baseTh, bool isLight) const {
        if (enableAnim <= 0.001f) return;

        float a = EaseOutCubic(enableAnim);
        int pw = GetActualWidth(winW);
        if (pw <= 2) return;

            int px = winW - pw;
        int py = TOP_OFFSET;
        int ph = winH - TOP_OFFSET - BOTTOM_OFFSET;
        int maxTextPx = std::max(0, pw - 24);
        ThemePalette th = baseTh;
        th.uiPanelBg   = BlendColor(baseTh.uiPanelBg,   baseTh.canvasBg, a);
        th.uiHoverBg   = BlendColor(baseTh.uiHoverBg,   baseTh.canvasBg, a);
        th.uiBorder    = BlendColor(baseTh.uiBorder,    baseTh.canvasBg, a);
        th.uiText      = BlendColor(baseTh.uiText,      th.uiPanelBg,    a);
        th.nodeSubText = BlendColor(baseTh.nodeSubText, th.uiPanelBg,    a);
        th.inputBoxBg  = BlendColor(baseTh.inputBoxBg,  th.uiPanelBg,    a);
        th.gridDot     = BlendColor(baseTh.gridDot,     th.inputBoxBg,   a);
        auto FitText = [&](const std::string& str, int limitPx) -> std::string {
            if (limitPx <= 6) return "";
            std::string res = str;
            while (!res.empty() && c.MeasureTextWidth(res, 1) > limitPx) {
                res.pop_back();
            }
            return res;
        };
        c.FillRect(px, py, pw, ph, th.uiPanelBg);
        c.FillRect(px, py, 1, ph, isResizing ? BlendColor(0xFF3B82F6, baseTh.canvasBg, a) : th.uiBorder);
        if (pw < 130) {
            float stripAlpha = a * std::clamp((130.0f - (float)pw) / 98.0f, 0.0f, 1.0f);
            uint32_t sTextCol = BlendColor(baseTh.uiText, th.uiPanelBg, stripAlpha);
            uint32_t sSubCol  = BlendColor(baseTh.nodeSubText, th.uiPanelBg, stripAlpha);
            bool hov = (mx >= px && mx <= winW && my >= py + 4 && my <= py + 32);
            if (hov) c.FillRect(px + 2, py + 4, pw - 4, 28, th.uiHoverBg);
            c.DrawText(px + 10, py + 11, "<", sTextCol, 1);
            const char* vert = "INSPECTOR";
            for (int i = 0; vert[i] != '\0'; ++i) {
                std::string ch(1, vert[i]);
                c.DrawText(px + 11, py + 48 + i * 16, ch, sSubCol, 1);
            }
            return;
        }
        float contentAlpha = a * std::clamp(((float)pw - 130.0f) / 110.0f, 0.0f, 1.0f);
        uint32_t cText    = BlendColor(baseTh.uiText,      th.uiPanelBg, contentAlpha);
        uint32_t cSubText = BlendColor(baseTh.nodeSubText, th.uiPanelBg, contentAlpha);
        uint32_t cRed     = BlendColor(0xFFD71921,         th.uiPanelBg, contentAlpha);
        uint32_t cBlue    = BlendColor(0xFF3B82F6,         th.uiPanelBg, contentAlpha);
        c.FillRect(px + 1, py, pw - 1, 34, th.uiHoverBg);
        c.FillRect(px + 1, py + 34, pw - 1, 1, th.uiBorder);
        c.FillCircle(px + 14, py + 17, 4, lastTarget ? cRed : cBlue);
        std::string hdrTitle = lastTarget ? "NODE INSPECTOR" : "C++ LIVE CODE";
        c.DrawText(px + 24, py + 10, FitText(hdrTitle, pw - 64), cText, 1);
        bool colHov = (mx >= winW - 30 && mx <= winW - 6 && my >= py + 6 && my <= py + 28);
        if (colHov) c.FillRect(winW - 30, py + 6, 24, 22, th.uiHoverBg);
        c.DrawText(winW - 22, py + 10, ">", cText, 1);
        if (!lastTarget) {
            int codeTop = py + 40;
            int rowH = 18;
            int visLines = std::max(5, (ph - 48) / rowH);
            int endLine = std::min((int)codeLines.size(), codeScrollLine + visLines);
            for (int i = codeScrollLine; i < endLine; ++i) {
                int ry = codeTop + (i - codeScrollLine) * rowH;
                const std::string& raw = codeLines.at(i);
                std::string trimmed = raw;
                size_t ns = trimmed.find_first_not_of(' ');
                if (ns != std::string::npos) trimmed = trimmed.substr(ns);
                uint32_t col = cText;
                if (trimmed.rfind("//", 0) == 0) col = cSubText;
                else if (trimmed.rfind("#include", 0) == 0) col = cBlue;
                else if (trimmed.rfind("for ", 0) == 0 || trimmed.rfind("if ", 0) == 0 ||
                         trimmed.rfind("else", 0) == 0 || trimmed.rfind("return", 0) == 0 ||
                         trimmed.rfind("int main", 0) == 0) col = cRed;
                std::string disp;
                if (codeScrollCol < (int)raw.size()) {
                    disp = FitText(raw.substr(codeScrollCol), maxTextPx);
                }
                c.DrawText(px + 10, ry + 2, disp, col, 1);
            }
            if ((int)codeLines.size() > visLines) {
                int trackH = ph - 48;
                int thumbH = std::max(20, (int)((float)visLines / (float)codeLines.size() * trackH));
                int maxScroll = std::max(1, (int)codeLines.size() - visLines);
                int thumbY = codeTop + (int)((float)codeScrollLine / (float)maxScroll * (trackH - thumbH));
                c.FillRect(winW - 5, thumbY, 3, thumbH, cRed);
            }
            int maxLineLen = GetMaxCodeLineLength();
            int visChars = std::max(10, maxTextPx / 10);
            if (maxLineLen > visChars) {
                int trackW = pw - 20;
                int thumbW = std::max(24, (int)((float)visChars / (float)maxLineLen * trackW));
                int maxCol = std::max(1, maxLineLen - visChars + 2);
                int thumbX = px + 10 + (int)((float)codeScrollCol / (float)maxCol * (trackW - thumbW));
                c.FillRect(thumbX, py + ph - 5, thumbW, 3, cBlue);
            }
            return;
        }
        int curY = py + 44;
        c.DrawText(px + 12, curY, FitText(lastTarget->title, maxTextPx), cText, 1);
        curY += 20;
        std::string posStr = "POS: " + std::to_string((int)lastTarget->x) + ", " + std::to_string((int)lastTarget->y) +
                             "  SIZE: " + std::to_string((int)lastTarget->w) + "x" + std::to_string((int)lastTarget->h);
        c.DrawText(px + 12, curY, FitText(posStr, maxTextPx), cSubText, 1);
        curY += 20;
        c.FillRect(px + 12, curY, pw - 24, 1, th.uiBorder);
        curY += 10;
        c.DrawText(px + 12, curY, "PINS", cSubText, 1);
        curY += 20;
        for (const auto& pin : lastTarget->inputs) {
            uint32_t pCol = BlendColor(BaseNode::GetPinColor(pin.dataType, isLight), th.uiPanelBg, contentAlpha);
            c.FillCircle(px + 16, curY + 7, 3, pCol);
            std::string valStr = pin.data.empty() ? "0" : FormatNum(pin.data.front());
            std::string line = "IN  " + pin.name + ": " + valStr;
            c.DrawText(px + 26, curY, FitText(line, pw - 38), cText, 1);
            curY += 20;
        }
        for (const auto& pin : lastTarget->outputs) {
            uint32_t pCol = BlendColor(BaseNode::GetPinColor(pin.dataType, isLight), th.uiPanelBg, contentAlpha);
            c.FillCircle(px + 16, curY + 7, 3, pCol);
            std::string valStr = pin.data.empty() ? "0" : FormatNum(pin.data.front());
            std::string line = "OUT " + pin.name + ": " + valStr;
            c.DrawText(px + 26, curY, FitText(line, pw - 38), cText, 1);
            curY += 20;
        }
        curY += 8;
        c.FillRect(px + 12, curY, pw - 24, 1, th.uiBorder);
        curY += 10;
        if (!signalHistory.empty()) {
            c.DrawText(px + 12, curY, "SIGNAL TRACE", cSubText, 1);
            curY += 20;
            int gx = px + 12;
            int gy = curY;
            int gw = pw - 24;
            int gh = 64;
            c.FillRect(gx, gy, gw, gh, th.inputBoxBg);
            c.DrawRect(gx, gy, gw, gh, th.uiBorder);
            float minV = signalHistory.front(), maxV = signalHistory.front();
            for (float v : signalHistory) {
                if (v < minV) minV = v;
                if (v > maxV) maxV = v;
            }
            if (std::abs(maxV - minV) < 1e-4f) {
                minV -= 1.0f;
                maxV += 1.0f;
            }
            if (minV < 0.0f && maxV > 0.0f) {
                int zy = gy + gh - 4 - (int)(((0.0f - minV) / (maxV - minV)) * (gh - 8));
                c.FillRect(gx + 1, zy, gw - 2, 1, th.gridDot);
            }
            if (signalHistory.size() >= 2) {
                for (size_t i = 1; i < signalHistory.size(); ++i) {
                    int x0 = gx + 4 + (int)((float)(i - 1) / (MAX_HISTORY - 1) * (gw - 8));
                    int x1 = gx + 4 + (int)((float)i / (MAX_HISTORY - 1) * (gw - 8));
                    int y0 = gy + gh - 4 - (int)(((signalHistory.at(i - 1) - minV) / (maxV - minV)) * (gh - 8));
                    int y1 = gy + gh - 4 - (int)(((signalHistory.at(i) - minV) / (maxV - minV)) * (gh - 8));
                    c.DrawLine(x0, y0, x1, y1, cRed);
                }
            }
            curY += gh + 12;
        }
        auto settings = lastTarget->GetSettingsMenu(editingIdx, editBuffer);
        if (!settings.empty()) {
            c.DrawText(px + 12, curY, "PARAMETERS", cSubText, 1);
            curY += 22;
            for (int i = 0; i < (int)settings.size(); ++i) {
                bool isEd = (i == editingIdx);
                bool hov = (mx >= px + 12 && mx <= winW - 12 && my >= curY && my <= curY + 26);
                c.FillRect(px + 12, curY, pw - 24, 26, (isEd || hov) ? th.uiHoverBg : th.inputBoxBg);
                c.DrawRect(px + 12, curY, pw - 24, 26, isEd ? cBlue : th.uiBorder);
                c.DrawText(px + 20, curY + 6, FitText(settings.at(i), pw - 36), cText, 1);
                curY += 30;
            }
        }
        int btnY = py + ph - 38;
        int halfW = (pw - 30) / 2;
        bool brkHov = (mx >= px + 12 && mx <= px + 12 + halfW && my >= btnY && my <= btnY + 26);
        c.FillRect(px + 12, btnY, halfW, 26, lastTarget->hasBreakpoint ? cRed : (brkHov ? th.uiHoverBg : th.inputBoxBg));
        c.DrawRect(px + 12, btnY, halfW, 26, th.uiBorder);
        uint32_t brkTxtCol = lastTarget->hasBreakpoint ? BlendColor(0xFFFFFFFF, cRed, contentAlpha) : cText;
        c.DrawText(px + 20, btnY + 6, FitText(lastTarget->hasBreakpoint ? "BRK: ON" : "BRK: OFF", halfW - 12),
                   brkTxtCol, 1);
        bool delHov = (mx >= px + 18 + halfW && mx <= winW - 12 && my >= btnY && my <= btnY + 26);
        c.FillRect(px + 18 + halfW, btnY, halfW, 26, delHov ? cRed : th.inputBoxBg);
        c.DrawRect(px + 18 + halfW, btnY, halfW, 26, th.uiBorder);
        uint32_t delTxtCol = delHov ? BlendColor(0xFFFFFFFF, cRed, contentAlpha) : cText;
        c.DrawText(px + 26 + halfW, btnY + 6, FitText("DELETE", halfW - 12), delTxtCol, 1);
    }
};