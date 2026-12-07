#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"
#include "VideoRecorder.h"

struct TopBarTabInfo {
    std::string name;
    bool isDirty;
};

struct MenuEntry {
    std::string label;
    std::string shortcut;
    bool hasSubmenu = false;
    bool separatorAfter = false;
};

enum class TopBarCommand {
    None = 0,
    NewTab,
    Save,
    SaveAsStart,
    LoadSave,
    DeleteSave,
    ShotNewStart,
    ShotUpdate,
    ShotDelete,
    ExportCpp,
    Undo,
    Redo,
    Copy,
    Paste,
    Duplicate,
    SelectAll,
    AlignLeft,
    AlignTop,
    DeleteSel,
    ToggleTheme,
    ToggleInspector,
    TogglePulses,
    FrameAll,
    ResetZoom,
    TogglePause,
    StepSim,
    ResetSim,
    ToggleBreakpoint,
    ClearBreakpoints,
    OpenQuickSearch,
    ShowHelpModal
};

struct TopBarResult {
    bool consumed = false;
    TopBarCommand cmd = TopBarCommand::None;
    std::string argStr;
    int tabIdx = -1;
};

class TopMenuBar {
public:
    static constexpr int TOTAL_H = 60;
    static constexpr int MENU_H = 32;
    static constexpr int TABS_H = 28;

    int activeMenu = -1; // -1: закрыто, 0: File, 1: Edit, 2: View, 3: Sim, 4: Help
    float menuAnim = 0.0f;

    bool subOpen = false;
    int subType = 0; // 0: Saves, 1: Screenshots
    float subAnim = 0.0f;

    bool isNamingSave = false;
    std::string saveNameBuf;

    bool isNamingShot = false;
    std::string shotNameBuf;

    bool recMenuOpen = false;
    int recSubCategory = 0;
    float recMenuAnim = 0.0f;

    bool isNamingVideo = false;
    std::string videoNameBuf;
    float namingVideoAnim = 0.0f;

    bool helpModalOpen = false;

    void CloseAllDropdowns() {
        activeMenu = -1;
        subOpen = false;
        isNamingSave = false;
        isNamingShot = false;
        recMenuOpen = false;
    }

    bool IsAnyInputActive() const {
        return isNamingSave || isNamingShot || isNamingVideo;
    }

    bool IsAnyPopupOpen() const {
        return activeMenu != -1 || recMenuOpen || isNamingVideo || helpModalOpen;
    }

    static float EaseOut(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        float u = 1.0f - t;
        return 1.0f - u * u * u;
    }

    static uint32_t BlendCol(uint32_t target, uint32_t bg, float a) {
        a = std::clamp(a, 0.0f, 1.0f);
        if (a >= 0.99f) return target;
        int r0 = (bg >> 16) & 0xFF, g0 = (bg >> 8) & 0xFF, b0 = bg & 0xFF;
        int r1 = (target >> 16) & 0xFF, g1 = (target >> 8) & 0xFF, b1 = target & 0xFF;
        int r = r0 + (int)((r1 - r0) * a);
        int g = g0 + (int)((g1 - g0) * a);
        int b = b0 + (int)((b1 - b0) * a);
        return 0xFF000000 | (r << 16) | (g << 8) | b;
    }

    void Update(float dt) {
        auto Step = [&](float& v, bool target) {
            float g = target ? 1.0f : 0.0f;
            if (v < g) v = std::min(g, v + dt * 9.5f);
            else if (v > g) v = std::max(g, v - dt * 11.0f);
        };
        Step(menuAnim, activeMenu != -1);
        Step(subAnim, activeMenu == 0 && subOpen);
        Step(recMenuAnim, recMenuOpen);
        Step(namingVideoAnim, isNamingVideo);
    }

    std::vector<MenuEntry> GetMenuEntries(int menuIdx, bool isLightTheme, bool inspectorOn, bool pulsesOn, bool isPaused) const {
        if (menuIdx == 0) { // File
            return {
                { "New Tab",        "Ctrl+T", false, false },
                { "Open Saved",     "",       true,  false },
                { "Save",           "Ctrl+S", false, false },
                { "Save As...",     "",       false, true  },
                { "Screenshots",    "",       true,  false },
                { "Export C++",     "Ctrl+E", false, false }
            };
        }
        if (menuIdx == 1) { // Edit
            return {
                { "Undo",           "Ctrl+Z",   false, false },
                { "Redo",           "Ctrl+Y",   false, true  },
                { "Copy",           "Ctrl+C",   false, false },
                { "Paste",          "Ctrl+V",   false, false },
                { "Duplicate",      "Ctrl+D",   false, true  },
                { "Select All",     "Ctrl+A",   false, false },
                { "Align Left",     "Alt+Left", false, false },
                { "Align Top",      "Alt+Up",   false, true  },
                { "Delete",         "Del",      false, false }
            };
        }
        if (menuIdx == 2) { // View
            return {
                { std::string("Theme: ") + (isLightTheme ? "Light" : "Dark"), "", false, false },
                { std::string("Inspector: ") + (inspectorOn ? "ON" : "OFF"), "", false, false },
                { std::string("Wire Pulses: ") + (pulsesOn ? "ON" : "OFF"), "", false, true  },
                { "Frame All",      "F",    false, false },
                { "Reset Zoom",     "100%", false, false }
            };
        }
        if (menuIdx == 3) { // Sim
            return {
                { isPaused ? "Run Simulation" : "Pause Simulation", "Space", false, false },
                { "Step Forward",   "F10",   false, false },
                { "Reset Timer",    "",      false, true  },
                { "Toggle Break",   "F9",    false, false },
                { "Clear Breaks",   "",      false, false }
            };
        }
        if (menuIdx == 4) { // Help
            return {
                { "Quick Node Search", "Tab", false, true  },
                { "Shortcuts & About", "F1",  false, false }
            };
        }
        return {};
    }

    int GetMenuHeaderX(int idx) const {
        const int xs[5] = { 108, 160, 212, 266, 314 };
        return xs[std::clamp(idx, 0, 4)];
    }

    int GetMenuHeaderW(int idx) const {
        const int ws[5] = { 48, 48, 50, 44, 48 };
        return ws[std::clamp(idx, 0, 4)];
    }

    void OnMouseMove(int mx, int my, int winW, bool isLightTheme, bool inspectorOn, bool pulsesOn, bool isPaused) {
        if (activeMenu != -1 && my >= 2 && my <= MENU_H - 2) {
            for (int i = 0; i < 5; ++i) {
                int hx = GetMenuHeaderX(i);
                int hw = GetMenuHeaderW(i);
                if (mx >= hx && mx < hx + hw && activeMenu != i) {
                    activeMenu = i;
                    subOpen = false;
                    isNamingSave = false;
                    isNamingShot = false;
                    break;
                }
            }
        }

        if (activeMenu == 0) {
            int dropX = GetMenuHeaderX(0);
            int dropY = MENU_H;
            int dropW = 240, rowH = 30;
            if (mx >= dropX && mx < dropX + dropW) {
                int row = (my - dropY) / rowH;
                if (row == 1) { subOpen = true; subType = 0; isNamingShot = false; }
                else if (row == 4) { subOpen = true; subType = 1; isNamingSave = false; }
            }
        }

        if (recMenuOpen) {
            int dropW = 120, rowH = 30;
            int dropX = winW - dropW - 8, dropY = MENU_H;
            if (mx >= dropX && mx < dropX + dropW && my >= dropY && my < dropY + 2 * rowH) {
                recSubCategory = (my - dropY) / rowH;
            }
        }
    }

    bool HandleTextInput(char ch) {
        auto IsValidChar = [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_';
        };
        if (isNamingSave) {
            if (IsValidChar(ch) && saveNameBuf.size() < 20) saveNameBuf += ch;
            return true;
        }
        if (isNamingShot) {
            if (IsValidChar(ch) && shotNameBuf.size() < 20) shotNameBuf += ch;
            return true;
        }
        if (isNamingVideo) {
            if (IsValidChar(ch) && videoNameBuf.size() < 24) videoNameBuf += ch;
            return true;
        }
        return false;
    }

    bool HandleKeyDown(SDL_Keycode key, TopBarResult& outRes) {
        if (helpModalOpen) {
            if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_F1) {
                helpModalOpen = false;
                return true;
            }
            return true;
        }
        if (isNamingSave) {
            if (key == SDLK_BACKSPACE && !saveNameBuf.empty()) saveNameBuf.pop_back();
            else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                if (!saveNameBuf.empty()) {
                    outRes.cmd = TopBarCommand::SaveAsStart;
                    outRes.argStr = saveNameBuf;
                }
                CloseAllDropdowns();
            } else if (key == SDLK_ESCAPE) {
                isNamingSave = false;
            }
            return true;
        }
        if (isNamingShot) {
            if (key == SDLK_BACKSPACE && !shotNameBuf.empty()) shotNameBuf.pop_back();
            else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                if (!shotNameBuf.empty()) {
                    outRes.cmd = TopBarCommand::ShotNewStart;
                    outRes.argStr = shotNameBuf;
                }
                CloseAllDropdowns();
            } else if (key == SDLK_ESCAPE) {
                isNamingShot = false;
            }
            return true;
        }
        if (isNamingVideo) {
            if (key == SDLK_BACKSPACE && !videoNameBuf.empty()) videoNameBuf.pop_back();
            else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_F11) {
                outRes.argStr = videoNameBuf;
                isNamingVideo = false;
                outRes.consumed = true;
            } else if (key == SDLK_ESCAPE) {
                outRes.argStr.clear();
                isNamingVideo = false;
                outRes.consumed = true;
            }
            return true;
        }
        return false;
    }

    TopBarResult HandleMouseDown(int mx, int my, int winW, int winH,
                                 const std::vector<TopBarTabInfo>& tabs, int activeTabIdx,
                                 SaveManager& saves, bool isLightTheme, bool inspectorOn,
                                 bool pulsesOn, bool isPaused, bool isRecording,
                                 int& outRecModeChosen, bool& outRecStartRequested, bool& outRecStopRequested) {
        TopBarResult res;
        outRecStartRequested = false;
        outRecStopRequested = false;
        if (helpModalOpen) {
            helpModalOpen = false;
            res.consumed = true;
            return res;
        }
        if (isNamingVideo) {
            int boxW = 220, boxH = 54;
            int boxX = winW - boxW - 8, boxY = MENU_H;
            if (mx >= boxX && mx <= boxX + boxW && my >= boxY && my <= boxY + boxH) {
                res.consumed = true;
                return res;
            }
        }
        // 1. Клик по выпадающему меню REC
        if (recMenuOpen) {
            int dropW = 120, rowH = 30;
            int dropX = winW - dropW - 8, dropY = MENU_H;
            int subW = 110, subX = dropX - subW - 2, subY = dropY + recSubCategory * rowH;
            if (mx >= subX && mx < subX + subW && my >= subY && my < subY + 2 * rowH) {
                int subRow = (my - subY) / rowH;
                outRecModeChosen = recSubCategory * 2 + subRow;
                outRecStartRequested = true;
                recMenuOpen = false;
                res.consumed = true;
                return res;
            }
            if (mx >= dropX && mx < dropX + dropW && my >= dropY && my < dropY + 2 * rowH) {
                recSubCategory = (my - dropY) / rowH;
                res.consumed = true;
                return res;
            }
            recMenuOpen = false;
        }
        // 2. Клик по открытому выпадающему меню (File / Edit / View / Sim / Help)
        if (activeMenu != -1) {
            int dropX = GetMenuHeaderX(activeMenu);
            int dropY = MENU_H;
            int dropW = 240, rowH = 30;
            auto entries = GetMenuEntries(activeMenu, isLightTheme, inspectorOn, pulsesOn, isPaused);
            int totalH = (int)entries.size() * rowH;
            // Подменю File -> Open Saved или Screenshots
            if (activeMenu == 0 && subOpen) {
                int subX = dropX + dropW + 2;
                int subY = dropY + (subType == 0 ? 1 : 4) * rowH;
                int subW = 230, subRowH = 28;
                const auto& list = (subType == 0) ? saves.saveNames : saves.shotNames;
                int subTotalH = (1 + (int)list.size()) * subRowH;
                if (mx >= subX && mx < subX + subW && my >= subY && my < subY + subTotalH) {
                    int row = (my - subY) / subRowH;
                    if (row == 0) {
                        if (subType == 0) { isNamingSave = true; saveNameBuf.clear(); }
                        else { isNamingShot = true; shotNameBuf.clear(); }
                    } else {
                        std::string chosen = list.at(row - 1);
                        if (mx >= subX + subW - 26) {
                            res.cmd = (subType == 0) ? TopBarCommand::DeleteSave : TopBarCommand::ShotDelete;
                            res.argStr = chosen;
                        } else {
                            res.cmd = (subType == 0) ? TopBarCommand::LoadSave : TopBarCommand::ShotUpdate;
                            res.argStr = chosen;
                            CloseAllDropdowns();
                        }
                    }
                    res.consumed = true;
                    return res;
                }
            }
            if (mx >= dropX && mx < dropX + dropW && my >= dropY && my < dropY + totalH) {
                int row = (my - dropY) / rowH;
                if (activeMenu == 0) {
                    if (row == 0) { res.cmd = TopBarCommand::NewTab; CloseAllDropdowns(); }
                    else if (row == 1) { saves.RefreshList(); subOpen = true; subType = 0; isNamingSave = false; }
                    else if (row == 2) { res.cmd = TopBarCommand::Save; CloseAllDropdowns(); }
                    else if (row == 3) { saves.RefreshList(); subOpen = true; subType = 0; isNamingSave = true; saveNameBuf.clear(); }
                    else if (row == 4) { saves.RefreshList(); subOpen = true; subType = 1; isNamingShot = false; }
                    else if (row == 5) { res.cmd = TopBarCommand::ExportCpp; CloseAllDropdowns(); }
                } else if (activeMenu == 1) {
                    const TopBarCommand cmds[9] = {
                        TopBarCommand::Undo, TopBarCommand::Redo, TopBarCommand::Copy, TopBarCommand::Paste,
                        TopBarCommand::Duplicate, TopBarCommand::SelectAll, TopBarCommand::AlignLeft,
                        TopBarCommand::AlignTop, TopBarCommand::DeleteSel
                    };
                    res.cmd = cmds[row];
                    CloseAllDropdowns();
                } else if (activeMenu == 2) {
                    const TopBarCommand cmds[5] = {
                        TopBarCommand::ToggleTheme, TopBarCommand::ToggleInspector, TopBarCommand::TogglePulses,
                        TopBarCommand::FrameAll, TopBarCommand::ResetZoom
                    };
                    res.cmd = cmds[row];
                    if (row >= 3) CloseAllDropdowns();
                } else if (activeMenu == 3) {
                    const TopBarCommand cmds[5] = {
                        TopBarCommand::TogglePause, TopBarCommand::StepSim, TopBarCommand::ResetSim,
                        TopBarCommand::ToggleBreakpoint, TopBarCommand::ClearBreakpoints
                    };
                    res.cmd = cmds[row];
                    CloseAllDropdowns();
                } else if (activeMenu == 4) {
                    if (row == 0) { res.cmd = TopBarCommand::OpenQuickSearch; CloseAllDropdowns(); }
                    else if (row == 1) { helpModalOpen = true; CloseAllDropdowns(); }
                }
                res.consumed = true;
                return res;
            }
        }
        // 3. Ярус 1 (0..32 px): Меню слева и Транспорт + REC справа
        if (my >= 0 && my < MENU_H) {
            for (int i = 0; i < 5; ++i) {
                int hx = GetMenuHeaderX(i);
                int hw = GetMenuHeaderW(i);
                if (mx >= hx && mx < hx + hw) {
                    if (activeMenu == i) CloseAllDropdowns();
                    else {
                        CloseAllDropdowns();
                        if (i == 0) saves.RefreshList();
                        activeMenu = i;
                    }
                    res.consumed = true;
                    return res;
                }
            }
            // Правые кнопки транспорта: [Run/Pause] [Step] [Reset] [Timer] [REC]
            int recW = 78;
            int recX = winW - recW - 8;
            int rstW = 54, rstX = recX - rstW - 88;
            int stpW = 50, stpX = rstX - stpW - 4;
            int runW = 64, runX = stpX - runW - 4;
            if (mx >= recX && mx <= recX + recW && my >= 4 && my <= MENU_H - 4) {
                CloseAllDropdowns();
                if (isRecording) outRecStopRequested = true;
                else recMenuOpen = !recMenuOpen;
                res.consumed = true;
                return res;
            }
            if (mx >= runX && mx <= runX + runW && my >= 4 && my <= MENU_H - 4) {
                res.cmd = TopBarCommand::TogglePause;
                res.consumed = true;
                return res;
            }
            if (mx >= stpX && mx <= stpX + stpW && my >= 4 && my <= MENU_H - 4) {
                res.cmd = TopBarCommand::StepSim;
                res.consumed = true;
                return res;
            }
            if (mx >= rstX && mx <= rstX + rstW && my >= 4 && my <= MENU_H - 4) {
                res.cmd = TopBarCommand::ResetSim;
                res.consumed = true;
                return res;
            }
            CloseAllDropdowns();
            res.consumed = true;
            return res;
        }
        // 4. Ярус 2 (32..60 px): Полоса вкладок проектов
        if (my >= MENU_H && my < TOTAL_H) {
            CloseAllDropdowns();
            int tabX = 8;
            int tabW = 156;
            for (int t = 0; t < (int)tabs.size(); ++t) {
                if (mx >= tabX && mx <= tabX + tabW) {
                    res.tabIdx = t;
                    res.cmd = (mx >= tabX + tabW - 22) ? TopBarCommand::DeleteSel : TopBarCommand::None;
                    // Используем argStr == "CLOSE_TAB" для закрытия вкладки
                    if (mx >= tabX + tabW - 22) res.argStr = "CLOSE_TAB";
                    else res.argStr = "SWITCH_TAB";
                    res.consumed = true;
                    return res;
                }
                tabX += tabW + 4;
            }
            if (tabs.size() < 4 && mx >= tabX && mx <= tabX + 26) {
                res.cmd = TopBarCommand::NewTab;
                res.consumed = true;
                return res;
            }
            res.consumed = true;
            return res;
        }
        CloseAllDropdowns();
        return res;
    }
    void Draw(Canvas& c, int winW, int winH, int mx, int my,
              const std::vector& tabs, int activeTabIdx,
              const SaveManager& saves, bool isLightTheme, bool inspectorOn,
              bool pulsesOn, bool isPaused, float simTime, bool isRecording,
              float realTime, const ThemePalette& th) const {
        // Фон всей двухъярусной шапки
        c.FillRect(0, 0, winW, MENU_H, th.uiPanelBg);
        c.FillRect(0, MENU_H, winW, 1, th.uiBorder);
        c.FillRect(0, MENU_H + 1, winW, TABS_H - 1, th.inputBoxBg);
        c.FillRect(0, TOTAL_H, winW, 1, th.uiBorder);
        // Логотип слева
        c.FillCircle(18, MENU_H / 2, 4, 0xFFD71921);
        c.DrawText(29, 9, "Copycat", th.uiText, 1);
        c.FillRect(98, 6, 1, MENU_H - 12, th.uiBorder);
        // Заголовки меню: File | Edit | View | Sim | Help
        const char* names[5] = { "File", "Edit", "View", "Sim", "Help" };
        for (int i = 0; i < 5; ++i) {
            int hx = GetMenuHeaderX(i);
            int hw = GetMenuHeaderW(i);
            bool hov = (mx >= hx && mx < hx + hw && my >= 2 && my < MENU_H - 2);
            bool act = (activeMenu == i);
            if (act || hov) {
                c.FillRect(hx, 3, hw, MENU_H - 6, th.uiHoverBg);
                if (act) c.FillRect(hx, MENU_H - 3, hw, 2, 0xFF3B82F6);
            }
            c.DrawText(hx + 8, 9, names[i], act ? th.uiText : (hov ? th.uiText : th.nodeSubText), 1);
        }
        // Правый блок транспорта и REC в Ярусе 1
        int recW = 78;
        int recX = winW - recW - 8;
        int rstW = 54, rstX = recX - rstW - 88;
        int stpW = 50, stpX = rstX - stpW - 4;
        int runW = 64, runX = stpX - runW - 4;
        // Run / Pause
        bool runHov = (mx >= runX && mx <= runX + runW && my >= 4 && my <= MENU_H - 4);
        c.FillRect(runX, 4, runW, MENU_H - 8, isPaused ? 0xFFD71921 : (runHov ? th.uiHoverBg : th.inputBoxBg));
        c.DrawRect(runX, 4, runW, MENU_H - 8, isPaused ? 0xFFD71921 : th.uiBorder);
        c.DrawText(runX + 12, 9, isPaused ? "Run" : "Pause", isPaused ? 0xFFFFFFFF : th.uiText, 1);
        // Step
        bool stpHov = (mx >= stpX && mx <= stpX + stpW && my >= 4 && my <= MENU_H - 4);
        c.FillRect(stpX, 4, stpW, MENU_H - 8, stpHov ? th.uiHoverBg : th.inputBoxBg);
        c.DrawRect(stpX, 4, stpW, MENU_H - 8, th.uiBorder);
        c.DrawText(stpX + 9, 9, "Step", th.uiText, 1);
        // Reset
        bool rstHov = (mx >= rstX && mx <= rstX + rstW && my >= 4 && my <= MENU_H - 4);
        c.FillRect(rstX, 4, rstW, MENU_H - 8, rstHov ? th.uiHoverBg : th.inputBoxBg);
        c.DrawRect(rstX, 4, rstW, MENU_H - 8, th.uiBorder);
        c.DrawText(rstX + 6, 9, "Reset", th.uiText, 1);
        // Живой счётчик времени симуляции
        char timeBuf[24];
        std::snprintf(timeBuf, sizeof(timeBuf), "%05.1fs", simTime);
        c.DrawText(rstX + rstW + 10, 9, timeBuf, th.nodeSubText, 1);
        // REC / STOP
        bool recHov = (mx >= recX && mx <= recX + recW && my >= 4 && my <= MENU_H - 4);
        bool blink = isRecording && !isNamingVideo && (std::fmod(realTime, 1.0f) < 0.5f);
        c.FillRect(recX, 4, recW, MENU_H - 8, isRecording ? 0xFFD71921 : (recHov || recMenuOpen ? th.uiHoverBg : th.inputBoxBg));
        c.DrawRect(recX, 4, recW, MENU_H - 8, isRecording ? 0xFFD71921 : th.uiBorder);
        c.FillCircle(recX + 13, MENU_H / 2, 4, isRecording ? (blink ? 0xFFFFFFFF : 0xFFFF9999) : 0xFFD71921);
        const char* recLabel = !isRecording ? "REC" : (isNamingVideo ? "SAVE" : "STOP");
        c.DrawText(recX + 24, 9, recLabel, isRecording ? 0xFFFFFFFF : th.uiText, 1);
        // =================================================================
        // ЯРУС 2: ВКЛАДКИ ПРОЕКТОВ
        // =================================================================
        int tabX = 8;
        int tabW = 156;
        for (int t = 0; t < (int)tabs.size(); ++t) {
            bool isAct = (t == activeTabIdx);
            bool hov = (mx >= tabX && mx <= tabX + tabW && my >= MENU_H + 2 && my < TOTAL_H - 2);
            c.FillRect(tabX, MENU_H + 3, tabW, TABS_H - 4, isAct ? th.uiPanelBg : (hov ? th.uiHoverBg : th.inputBoxBg));
            c.DrawRect(tabX, MENU_H + 3, tabW, TABS_H - 4, isAct ? 0xFF3B82F6 : th.uiBorder);
            if (isAct) c.FillRect(tabX, MENU_H + 3, tabW, 2, 0xFF3B82F6);
            std::string label = tabs.at(t).name;
            if (label.size() > 13) label = label.substr(0, 13) + "..";
            if (tabs.at(t).isDirty) label += "*";
            c.DrawText(tabX + 10, MENU_H + 9, label, isAct ? th.uiText : th.nodeSubText, 1);
            c.DrawText(tabX + tabW - 18, MENU_H + 9, "x", th.nodeSubText, 1);
            tabX += tabW + 4;
        }
        if (tabs.size() < 4) {
            bool plusHov = (mx >= tabX && mx <= tabX + 26 && my >= MENU_H + 3 && my < TOTAL_H - 1);
            c.FillRect(tabX, MENU_H + 3, 26, TABS_H - 4, plusHov ? th.uiHoverBg : th.inputBoxBg);
            c.DrawRect(tabX, MENU_H + 3, 26, TABS_H - 4, th.uiBorder);
            c.DrawText(tabX + 9, MENU_H + 9, "+", th.uiText, 1);
        }
        // =================================================================
        // ВЫПАДАЮЩИЕ СПИСКИ МЕНЮ (с плавной анимацией)
        // =================================================================
        if (activeMenu != -1 && menuAnim > 0.001f) {
            float a = EaseOut(menuAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int dropX = GetMenuHeaderX(activeMenu);
            int dropY = MENU_H + slideY;
            int dropW = 240, rowH = 30;
            auto entries = GetMenuEntries(activeMenu, isLightTheme, inspectorOn, pulsesOn, isPaused);
            int totalH = (int)entries.size() * rowH;
            uint32_t shCol  = BlendCol(th.nodeShadow, th.canvasBg, a);
            uint32_t bgCol  = BlendCol(th.uiPanelBg,  th.canvasBg, a);
            uint32_t hovCol = BlendCol(th.uiHoverBg,  th.canvasBg, a);
            uint32_t brdCol = BlendCol(th.uiBorder,   th.canvasBg, a);
            uint32_t txtCol = BlendCol(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendCol(th.nodeSubText,bgCol,       a);
            c.FillRect(dropX + 4, dropY + 4, dropW, totalH, shCol);
            c.FillRect(dropX, dropY, dropW, totalH, bgCol);
            for (int i = 0; i < (int)entries.size(); ++i) {
                int ry = dropY + i * rowH;
                bool hov = (mx >= dropX && mx < dropX + dropW && my >= ry && my < ry + rowH);
                bool activeSub = (activeMenu == 0 && subOpen && ((subType == 0 && i == 1) || (subType == 1 && i == 4)));
                if (hov || activeSub) c.FillRect(dropX + 2, ry + 2, dropW - 4, rowH - 4, hovCol);
                c.DrawText(dropX + 12, ry + 8, entries.at(i).label, txtCol, 1);
                if (entries.at(i).hasSubmenu) {
                    c.DrawText(dropX + dropW - 18, ry + 8, ">", subCol, 1);
                } else if (!entries.at(i).shortcut.empty()) {
                    int sw = c.MeasureTextWidth(entries.at(i).shortcut, 1);
                    c.DrawText(dropX + dropW - sw - 12, ry + 8, entries.at(i).shortcut, subCol, 1);
                }
                if (entries.at(i).separatorAfter) {
                    c.FillRect(dropX + 8, ry + rowH - 1, dropW - 16, 1, brdCol);
                }
            }
            c.DrawRect(dropX, dropY, dropW, totalH, brdCol);
            if (activeMenu == 0 && subOpen && subAnim > 0.001f) {
                float sa = a * EaseOut(subAnim);
                int subSlideX = (int)std::round((1.0f - EaseOut(subAnim)) * -10.0f);
                int subX = dropX + dropW + 2 + subSlideX;
                int subY = dropY + (subType == 0 ? 1 : 4) * rowH;
                int subW = 230, subRowH = 28;
                const auto& list = (subType == 0) ? saves.saveNames : saves.shotNames;
                int subTotalH = (1 + (int)list.size()) * subRowH;
                uint32_t sSh  = BlendCol(th.nodeShadow, th.canvasBg, sa);
                uint32_t sBg  = BlendCol(th.uiPanelBg,  th.canvasBg, sa);
                uint32_t sHov = BlendCol(th.uiHoverBg,  th.canvasBg, sa);
                uint32_t sBrd = BlendCol(th.uiBorder,   th.canvasBg, sa);
                uint32_t sTxt = BlendCol(th.uiText,     sBg,         sa);
                uint32_t sSub = BlendCol(th.nodeSubText,sBg,         sa);
                c.FillRect(subX + 4, subY + 4, subW, subTotalH, sSh);
                c.FillRect(subX, subY, subW, subTotalH, sBg);
                bool isNaming = (subType == 0) ? isNamingSave : isNamingShot;
                const std::string& buf = (subType == 0) ? saveNameBuf : shotNameBuf;
                bool hovNew = (mx >= subX && mx < subX + subW && my >= subY && my < subY + subRowH);
                if (isNaming || hovNew) c.FillRect(subX + 2, subY + 2, subW - 4, subRowH - 4, sHov);
                c.DrawText(subX + 10, subY + 7, isNaming ? (buf + "_") : (subType == 0 ? "+ New Save" : "+ New Shot"), sTxt, 1);
                for (int i = 0; i < (int)list.size(); ++i) {
                    int ry = subY + (i + 1) * subRowH;
                    bool rHov = (mx >= subX && mx < subX + subW && my >= ry && my < ry + subRowH);
                    if (rHov) c.FillRect(subX + 2, ry + 2, subW - 4, subRowH - 4, sHov);
                    uint32_t itemCol = (subType == 0 && list.at(i) == saves.activeSaveName) ? sTxt : sSub;
                    c.DrawText(subX + 10, ry + 7, list.at(i), itemCol, 1);
                    c.DrawText(subX + subW - 18, ry + 7, "x", sSub, 1);
                }
                c.DrawRect(subX, subY, subW, subTotalH, sBrd);
            }
        }
        if (recMenuAnim > 0.001f) {
            float a = EaseOut(recMenuAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int dropW = 120, rowH = 30;
            int dropX = winW - dropW - 8, dropY = MENU_H + slideY;
            const char* mainCats[2] = { "View", "Full" };
            int totalH = 2 * rowH;
            uint32_t shCol  = BlendCol(th.nodeShadow, th.canvasBg, a);
            uint32_t bgCol  = BlendCol(th.uiPanelBg,  th.canvasBg, a);
            uint32_t hovCol = BlendCol(th.uiHoverBg,  th.canvasBg, a);
            uint32_t brdCol = BlendCol(th.uiBorder,   th.canvasBg, a);
            uint32_t txtCol = BlendCol(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendCol(th.nodeSubText,bgCol,       a);
            c.FillRect(dropX + 4, dropY + 4, dropW, totalH, shCol);
            c.FillRect(dropX, dropY, dropW, totalH, bgCol);
            for (int i = 0; i < 2; ++i) {
                int ry = dropY + i * rowH;
                if (i == recSubCategory) c.FillRect(dropX + 2, ry + 2, dropW - 4, rowH - 4, hovCol);
                c.DrawText(dropX + 12, ry + 8, "<", subCol, 1);
                c.DrawText(dropX + 28, ry + 8, mainCats[i], txtCol, 1);
            }
            c.DrawRect(dropX, dropY, dropW, totalH, brdCol);
            int subW = 110, subX = dropX - subW - 2, subY = dropY + recSubCategory * rowH;
            const char* subItems[2] = { "UI", "Clean" };
            c.FillRect(subX + 4, subY + 4, subW, totalH, shCol);
            c.FillRect(subX, subY, subW, totalH, bgCol);
            for (int j = 0; j < 2; ++j) {
                int jy = subY + j * rowH;
                bool hov = recMenuOpen && (mx >= subX && mx < subX + subW && my >= jy && my < jy + rowH);
                if (hov) c.FillRect(subX + 2, jy + 2, subW - 4, rowH - 4, hovCol);
                c.FillCircle(subX + 14, jy + rowH / 2, 3, BlendCol((j == 1) ? 0xFFD71921 : 0xFF3B82F6, bgCol, a));
                c.DrawText(subX + 26, jy + 8, subItems[j], txtCol, 1);
            }
            c.DrawRect(subX, subY, subW, totalH, brdCol);
        }
        if (namingVideoAnim > 0.001f) {
            float a = EaseOut(namingVideoAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int boxW = 220, boxH = 54;
            int boxX = winW - boxW - 8, boxY = MENU_H + slideY;
            uint32_t bgCol  = BlendCol(th.uiPanelBg,  th.canvasBg, a);
            uint32_t inCol  = BlendCol(th.inputBoxBg, bgCol,       a);
            uint32_t txtCol = BlendCol(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendCol(th.nodeSubText,bgCol,       a);
            c.FillRect(boxX + 4, boxY + 4, boxW, boxH, BlendCol(th.nodeShadow, th.canvasBg, a));
            c.FillRect(boxX, boxY, boxW, boxH, bgCol);
            c.DrawRect(boxX, boxY, boxW, boxH, BlendCol(0xFFD71921, th.canvasBg, a));
            c.DrawText(boxX + 10, boxY + 6, "SAVE VIDEO AS:", subCol, 1);
            c.FillRect(boxX + 8, boxY + 24, boxW - 16, 22, inCol);
            c.DrawRect(boxX + 8, boxY + 24, boxW - 16, 22, BlendCol(0xFF3B82F6, bgCol, a));
            c.DrawText(boxX + 14, boxY + 28, videoNameBuf + "_", txtCol, 1);
        }
        if (helpModalOpen) {
            int mw = 460, mh = 320;
            int mx0 = (winW - mw) / 2, my0 = (winH - mh) / 2;
            c.FillRect(mx0 + 6, my0 + 6, mw, mh, th.nodeShadow);
            c.FillRect(mx0, my0, mw, mh, th.uiPanelBg);
            c.DrawRect(mx0, my0, mw, mh, 0xFF3B82F6);
            c.FillRect(mx0, my0, mw, 32, th.uiHoverBg);
            c.FillCircle(mx0 + 16, my0 + 16, 4, 0xFFD71921);
            c.DrawText(mx0 + 28, my0 + 9, "COPYCAT IDE  //  SHORTCUTS", th.uiText, 1);
            const char* lines[] = {
                "TAB / SHIFT+A   Quick Node Search",
                "F               Frame All Nodes in View",
                "ALT + LEFT/UP   Align Selected Nodes",
                "CTRL + Z / Y    Undo / Redo Action",
                "CTRL + S / E    Save Project / Export C++",
                "SPACE / F10     Run-Pause / Step Forward",
                "F9              Toggle Node Breakpoint",
                "F11 / F12       Record Video / Screenshot"
            };
            for (int i = 0; i < 8; ++i) {
                c.DrawText(mx0 + 20, my0 + 48 + i * 28, lines[i], th.uiText, 1);
            }
            c.DrawText(mx0 + 20, my0 + mh - 26, "Click anywhere or press ESC to close", th.nodeSubText, 1);
        }
    }
};