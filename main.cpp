#include <SDL.h>
#include <memory>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"
#include "InspectorPanel.h"
#include "WorkspaceUI.h"
#include "CodeExporter.h"
#include "VideoRecorder.h"
#include "ContextMenuUI.h"

struct Toast {
    std::string text;
    float timer;
    bool isAlert;
};

struct WorkspaceTab {
    std::string name;
    std::string snapshot;
    Camera cam;
    StringList undoStack;
    StringList redoStack;
    bool isDirty = false;
};

struct MenuItemRow {
    std::string label;
    std::string shortcut;
    bool hasSub;
};

bool IsPointNearBezier(int mx, int my, float x0, float y0, float x1, float y1, float threshold = 8.0f) {
    float dist = std::max(45.0f, std::abs(x1 - x0) * 0.5f);
    float cx0 = x0 + dist, cy0 = y0;
    float cx1 = x1 - dist, cy1 = y1;
    const int steps = 32;
    for (int i = 0; i <= steps; ++i) {
        float t = (float)i / steps;
        float u = 1.0f - t;
        float px = u*u*u*x0 + 3*u*u*t*cx0 + 3*u*t*t*cx1 + t*t*t*x1;
        float py = u*u*u*y0 + 3*u*u*t*cy0 + 3*u*t*t*cy1 + t*t*t*y1;
        if (std::hypot((float)mx - px, (float)my - py) <= threshold) return true;
    }
    return false;
}

void EvalBezierPoint(float x0, float y0, float x1, float y1, float t, float& outX, float& outY) {
    float dist = std::max(45.0f, std::abs(x1 - x0) * 0.5f);
    float cx0 = x0 + dist, cy0 = y0;
    float cx1 = x1 - dist, cy1 = y1;
    float u = 1.0f - t;
    outX = u*u*u*x0 + 3*u*u*t*cx0 + 3*u*t*t*cx1 + t*t*t*x1;
    outY = u*u*u*y0 + 3*u*u*t*cy0 + 3*u*t*t*cy1 + t*t*t*y1;
}

int main() {
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    AudioEngine::Init();
    SDL_StartTextInput();
    int width = 1280, height = 720;

    SDL_Window* window = SDL_CreateWindow("Copycat", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, SDL_WINDOW_RESIZABLE);

    SaveManager saves;

    SDL_Surface* iconSurf = SDL_LoadBMP("icon.bmp");
    if (!iconSurf) {
        std::string altPath = saves.baseDir + "/icon.bmp";
        iconSurf = SDL_LoadBMP(altPath.c_str());
    }
    if (iconSurf) {
        // Если фон у BMP чёрный (0, 0, 0), делаем его прозрачным для панели задач
        SDL_SetColorKey(iconSurf, SDL_TRUE, SDL_MapRGB(iconSurf->format, 0, 0, 0));
        SDL_SetWindowIcon(window, iconSurf);
        SDL_FreeSurface(iconSurf);
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);

    Canvas canvas(width, height);
    Camera cam;
    ContextMenu menu;
    NodeInspectorPanel inspector;
    QuickNodePalette quickSearch;
    VideoRecorder recorder;
    const float gridStep = 32.0f;

    g_AudioRecordHook = [&](const float* samples, int count) {
        recorder.PushAudioSamples(samples, count);
    };

    NodeList nodes;
    LinkList links;

    std::vector<WorkspaceTab> tabs;
    tabs.push_back({ "default", "", cam, {}, {}, false });
    int activeTabIdx = 0;

    int mouseX = 0, mouseY = 0, prevMouseX = 0, prevMouseY = 0;
    bool middleDown = false;
    int draggedNode = -1, resizedNode = -1, interactingNode = -1, focusedNode = -1;
    float dragOffsetX = 0.0f, dragOffsetY = 0.0f;

    bool isDraggingWire = false;
    bool draggingFromOutput = true;
    int wireAnchorNode = -1, wireAnchorPin = -1;
    int selectedLinkIdx = -1;

    bool isBoxSelecting = false;
    int boxStartX = 0, boxStartY = 0;

    int activeTopMenu = -1;
    int lastTopMenu = 0;
    bool subOpenInTopMenu = false;
    int fileSubKind = 0; // 0: Projects, 1: Export
    bool shortcutsModalOpen = false;

    float topMenuAnim = 0.0f;
    float topSubMenuAnim = 0.0f;
    float recMenuAnim = 0.0f;
    float namingVideoAnim = 0.0f;
    float shotMenuAnim = 0.0f;
    float namingShotAnim = 0.0f;

    const int shotBtnX = 442, shotBtnW = 64;
    const int recBtnX  = 512, recBtnW  = 78;

    bool shotMenuOpen = false;
    int shotSubCategory = 0;
    int pendingShotMode = 3;
    bool isNamingNewShot = false;
    std::string newShotNameBuffer;
    bool takeShotRequested = false;
    std::string requestedShotCustomName;

    bool recMenuOpen = false;
    int recSubCategory = 0;
    bool isNamingNewVideo = false;
    std::string newVideoNameBuffer;

    bool isNamingNewSave = false;
    std::string newSaveNameBuffer;

    std::vector<Toast> toasts;

    StringList undoStack;
    StringList redoStack;
    std::string clipboardData;
    int pasteCount = 0;

    bool isSimPaused = false;
    bool stepOnceRequested = false;
    float simTime = 0.0f;
    bool isLightTheme = true;
    bool showWirePulses = true;
    float autosaveTimer = 60.0f;

    auto ShowStatus = [&](const std::string& msg, bool alert = false) {
        toasts.push_back({msg, 2.2f, alert});
        if (toasts.size() > 3) toasts.erase(toasts.begin());
    };

    auto StartRecordingMode = [&](RecordMode m) {
        recMenuOpen = false;
        isNamingNewVideo = false;
        if (recorder.isRecording) return;
        const char* labels[4] = { "View: UI", "View: Clean", "Full: UI", "Full: Clean" };
        if (recorder.Start(saves.baseDir, tabs.at(activeTabIdx).name, width, height, m, nodes, gridStep)) {
            ShowStatus(std::string("REC: ") + labels[(int)m], true);
        } else {
            ShowStatus("FFmpeg not found!", true);
        }
    };

    auto BeginStopRecordingPrompt = [&]() {
        if (!recorder.isRecording) return;
        recMenuOpen = false;
        if (!isNamingNewVideo) {
            recorder.isNaming = true;
            isNamingNewVideo = true;
            newVideoNameBuffer = tabs.at(activeTabIdx).name;
        } else {
            isNamingNewVideo = false;
            std::string vidName;
            if (recorder.Stop(vidName, newVideoNameBuffer)) ShowStatus("Saved video: " + vidName);
            else ShowStatus("Video save error", true);
        }
    };

    auto FinishStopRecording = [&](const std::string& customName) {
        recMenuOpen = false;
        isNamingNewVideo = false;
        if (!recorder.isRecording) return;
        std::string vidName;
        if (recorder.Stop(vidName, customName)) ShowStatus("Saved video: " + vidName);
        else ShowStatus("Video save error", true);
    };

    auto PushUndo = [&]() {
        std::string snap = saves.SerializeToString(nodes, links, cam, false);
        if (undoStack.empty() || undoStack.back() != snap) {
            undoStack.push_back(snap);
            if (undoStack.size() > 50) undoStack.erase(undoStack.begin());
            redoStack.clear();
            tabs.at(activeTabIdx).isDirty = true;
        }
    };

    auto DoUndo = [&]() {
        if (undoStack.empty()) return;
        redoStack.push_back(saves.SerializeToString(nodes, links, cam, false));
        std::string prev = undoStack.back();
        undoStack.pop_back();
        inspector.ClearTarget();
        if (saves.RestoreFromString(prev, nodes, links)) {
            selectedLinkIdx = -1;
            focusedNode = -1;
            tabs.at(activeTabIdx).isDirty = true;
            ShowStatus("Undo");
        }
    };

    auto DoRedo = [&]() {
        if (redoStack.empty()) return;
        undoStack.push_back(saves.SerializeToString(nodes, links, cam, false));
        std::string nextSnap = redoStack.back();
        redoStack.pop_back();
        inspector.ClearTarget();
        if (saves.RestoreFromString(nextSnap, nodes, links)) {
            selectedLinkIdx = -1;
            focusedNode = -1;
            tabs.at(activeTabIdx).isDirty = true;
            ShowStatus("Redo");
        }
    };

    auto FrameAllNodes = [&]() {
        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        bool hasAny = false;
        for (const auto& n : nodes) {
            if (n->isDeleting) continue;
            minX = std::min(minX, n->x); minY = std::min(minY, n->y);
            maxX = std::max(maxX, n->x + n->w); maxY = std::max(maxY, n->y + n->h);
            hasAny = true;
        }
        if (hasAny) {
            float availW = std::max(200.0f, (float)(width - inspector.GetActualWidth(width) - 80));
            float availH = std::max(200.0f, (float)(height - 130));
            float worldW = std::max(gridStep * 4.0f, maxX - minX + gridStep * 2.0f);
            float worldH = std::max(gridStep * 4.0f, maxY - minY + gridStep * 2.0f);
            cam.zoom = std::clamp(std::min(availW / worldW, availH / worldH), 0.45f, 1.25f);
            cam.x = (availW * 0.5f + 40.0f) - ((minX + maxX) * 0.5f) * cam.zoom;
            cam.y = (availH * 0.5f + 75.0f) - ((minY + maxY) * 0.5f) * cam.zoom;
            ShowStatus("Framed all");
        }
    };

    auto AlignSelected = [&](bool horizontal) {
        float minVal = 1e9f;
        int cnt = 0;
        for (const auto& n : nodes) {
            if (n->isSelected && !n->isDeleting) {
                minVal = std::min(minVal, horizontal ? n->x : n->y);
                cnt++;
            }
        }
        if (cnt > 1) {
            PushUndo();
            for (auto& n : nodes) {
                if (n->isSelected && !n->isDeleting) {
                    if (horizontal) n->x = minVal;
                    else n->y = minVal;
                }
            }
            ShowStatus(horizontal ? "Aligned Left" : "Aligned Top");
        }
    };

    auto SwitchToTab = [&](int newIdx) {
        if (newIdx < 0 || newIdx >= (int)tabs.size() || newIdx == activeTabIdx) return;
        tabs.at(activeTabIdx).snapshot = saves.SerializeToString(nodes, links, cam, false);
        tabs.at(activeTabIdx).cam = cam;
        tabs.at(activeTabIdx).undoStack = undoStack;
        tabs.at(activeTabIdx).redoStack = redoStack;

        activeTabIdx = newIdx;
        inspector.ClearTarget();
        selectedLinkIdx = -1;
        focusedNode = -1;
        nodes.clear();
        links.clear();
        if (!tabs.at(activeTabIdx).snapshot.empty()) {
            saves.RestoreFromString(tabs.at(activeTabIdx).snapshot, nodes, links, &cam);
        } else {
            cam = tabs.at(activeTabIdx).cam;
        }
        undoStack = tabs.at(activeTabIdx).undoStack;
        redoStack = tabs.at(activeTabIdx).redoStack;
        saves.activeSaveName = tabs.at(activeTabIdx).name;
    };
    auto CreateNewTab = [&](const std::string& baseName) {
        tabs.at(activeTabIdx).snapshot = saves.SerializeToString(nodes, links, cam, false);
        tabs.at(activeTabIdx).cam = cam;
        tabs.at(activeTabIdx).undoStack = undoStack;
        tabs.at(activeTabIdx).redoStack = redoStack;
        inspector.ClearTarget();
        selectedLinkIdx = -1;
        focusedNode = -1;
        nodes.clear();
        links.clear();
        cam = Camera{};
        undoStack.clear();
        redoStack.clear();
        tabs.push_back({ baseName, "", cam, {}, {}, false });
        activeTabIdx = (int)tabs.size() - 1;
        saves.activeSaveName = baseName;
    };
    auto CloseTab = [&](int idx) {
        if (tabs.size() <= 1) {
            PushUndo();
            inspector.ClearTarget();
            nodes.clear();
            links.clear();
            tabs.at(0).name = "untitled";
            tabs.at(0).isDirty = false;
            saves.activeSaveName = "untitled";
            return;
        }
        if (idx == activeTabIdx) {
            int nextIdx = (idx > 0) ? (idx - 1) : 1;
            SwitchToTab(nextIdx);
            tabs.erase(tabs.begin() + idx);
            if (activeTabIdx > idx) activeTabIdx--;
        } else {
            tabs.erase(tabs.begin() + idx);
            if (activeTabIdx > idx) activeTabIdx--;
        }
    };
    auto FindLinkAtScreenPos = [&](int sx, int sy) -> int {
        for (int i = (int)links.size() - 1; i >= 0; --i) {
            float wx0, wy0, wx1, wy1;
            nodes.at(links.at(i).fromNode)->GetOutputPos(links.at(i).fromPin, wx0, wy0);
            nodes.at(links.at(i).toNode)->GetInputPos(links.at(i).toPin, wx1, wy1);
            if (IsPointNearBezier(sx, sy,
                                  (float)cam.ToScreenX(wx0), (float)cam.ToScreenY(wy0),
                                  (float)cam.ToScreenX(wx1), (float)cam.ToScreenY(wy1), 8.0f)) {
                return i;
            }
        }
        return -1;
    };
    auto CommitSettingEdit = [&](BaseNode* target) {
        if (target && menu.editingSettingIdx != -1) {
            if (!menu.settingEditBuffer.empty() && menu.settingEditBuffer != "-" && menu.settingEditBuffer != ".") {
                try {
                    PushUndo();
                    target->ApplySettingValue(menu.editingSettingIdx, std::stof(menu.settingEditBuffer));
                } catch (...) {}
            }
            menu.editingSettingIdx = -1;
            menu.settingEditBuffer.clear();
        }
    };
    auto DeleteNode = [&](int idx) {
        if (idx < 0 || idx >= (int)nodes.size()) return;
        if (focusedNode == idx) focusedNode = -1;
        selectedLinkIdx = -1;
        nodes.at(idx)->isDeleting = true;
        nodes.at(idx)->isSelected = false;
        std::erase_if(links, [idx](const Link& l) { return l.fromNode == idx || l.toNode == idx; });
    };
    auto DeleteSelected = [&]() {
        bool hasAnything = (selectedLinkIdx >= 0 && selectedLinkIdx < (int)links.size());
        for (const auto& n : nodes) if (n->isSelected && !n->isDeleting) hasAnything = true;
        if (!hasAnything) return;
        PushUndo();
        if (selectedLinkIdx >= 0 && selectedLinkIdx < (int)links.size()) {
            links.erase(links.begin() + selectedLinkIdx);
            selectedLinkIdx = -1;
        }
        for (int i = (int)nodes.size() - 1; i >= 0; --i) {
            if (nodes.at(i)->isSelected && !nodes.at(i)->isDeleting) DeleteNode(i);
        }
        draggedNode = -1;
        resizedNode = -1;
        interactingNode = -1;
        menu.Close();
    };
    auto GetSingleSelectedNode = [&]() -> BaseNode* {
        BaseNode* res = nullptr;
        int count = 0;
        for (auto& n : nodes) {
            if (n->isSelected && !n->isDeleting) { res = n.get(); count++; }
        }
        return (count == 1) ? res : nullptr;
    };
    const char* topMenus[5] = { "File", "Edit", "View", "Sim", "Help" };
    const int menuX[5] = { 120, 184, 248, 312, 368 };
    const int menuW[5] = { 58,  58,  58,  50,  58 };
    const int topDropW = 276;
    float prevRealTime = SDL_GetTicks() * 0.001f;
    bool running = true;
    while (running) {
        float realTime = SDL_GetTicks() * 0.001f;
        float dt = realTime - prevRealTime;
        prevRealTime = realTime;
        ThemePalette th = GetTheme(isLightTheme);
        for (auto& t : toasts) t.timer -= dt;
        std::erase_if(toasts, [](const Toast& t) { return t.timer <= 0.0f; });
        menu.Update(dt);
        if (tabs.at(activeTabIdx).isDirty && !nodes.empty()) {
            autosaveTimer -= dt;
            if (autosaveTimer <= 0.0f) {
                autosaveTimer = 60.0f;
                std::string prevActive = saves.activeSaveName;
                saves.SaveToFile("autosave", nodes, links, cam);
                saves.activeSaveName = prevActive;
            }
        }
        auto StepAnim = [&](float& val, bool target) {
            float goal = target ? 1.0f : 0.0f;
            if (val < goal) val = std::min(goal, val + dt * 9.5f);
            else if (val > goal) val = std::max(goal, val - dt * 10.5f);
        };
        if (activeTopMenu != -1) lastTopMenu = activeTopMenu;
        StepAnim(topMenuAnim, activeTopMenu != -1);
        StepAnim(topSubMenuAnim, activeTopMenu == 0 && subOpenInTopMenu);
        StepAnim(recMenuAnim, recMenuOpen);
        StepAnim(namingVideoAnim, isNamingNewVideo);
        StepAnim(shotMenuAnim, shotMenuOpen);
        StepAnim(namingShotAnim, isNamingNewShot);
        for (auto& n : nodes) {
            if (!n->isDeleting) n->animAlpha = std::min(1.0f, n->animAlpha + dt * 5.5f);
            else n->animAlpha = std::max(0.0f, n->animAlpha - dt * 6.5f);
        }
        for (int i = (int)nodes.size() - 1; i >= 0; --i) {
            if (nodes.at(i)->isDeleting && nodes.at(i)->animAlpha <= 0.001f) {
                if (focusedNode == i) focusedNode = -1;
                else if (focusedNode > i) focusedNode--;
                for (auto& l : links) {
                    if (l.fromNode > i) l.fromNode--;
                    if (l.toNode > i) l.toNode--;
                }
                nodes.erase(nodes.begin() + i);
            }
        }
        BaseNode* menuTarget = (menu.targetNodeIdx >= 0 && menu.targetNodeIdx < (int)nodes.size())
                                   ? nodes.at(menu.targetNodeIdx).get() : nullptr;
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (shortcutsModalOpen) {
                if (event.type == SDL_KEYDOWN && (event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_F1)) {
                    shortcutsModalOpen = false;
                } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    shortcutsModalOpen = false;
                }
                continue;
            }
            if (quickSearch.isOpen) {
                if (event.type == SDL_TEXTINPUT) { quickSearch.OnTextInput(*event.text.text); continue; }
                if (event.type == SDL_KEYDOWN) {
                    QuickSearchItem chosen{};
                    if (quickSearch.OnKeyDown(event.key.keysym.sym, chosen)) {
                        PushUndo();
                        SpawnNodeByCategory(nodes, chosen.catIdx, chosen.subIdx, quickSearch.spawnWorldX, quickSearch.spawnWorldY);
                    }
                    continue;
                }
                if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    QuickSearchItem chosen{};
                    if (quickSearch.OnMouseDown(event.button.x, event.button.y, width, height, chosen)) {
                        PushUndo();
                        SpawnNodeByCategory(nodes, chosen.catIdx, chosen.subIdx, quickSearch.spawnWorldX, quickSearch.spawnWorldY);
                    }
                    continue;
                }
            }
            if (event.type == SDL_TEXTINPUT && inspector.editingIdx != -1) {
                inspector.HandleTextInput(*event.text.text);
                continue;
            }
            if (event.type == SDL_KEYDOWN && inspector.editingIdx != -1) {
                if (inspector.HandleKeyDown(event.key.keysym.sym, GetSingleSelectedNode(), PushUndo)) continue;
            }
            if (event.type == SDL_TEXTINPUT && isNamingNewVideo) {
                char ch = *event.text.text;
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') {
                    if (newVideoNameBuffer.size() < 24) newVideoNameBuffer += ch;
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN && isNamingNewVideo) {
                if (event.key.keysym.sym == SDLK_BACKSPACE && !newVideoNameBuffer.empty()) newVideoNameBuffer.pop_back();
                else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER || event.key.keysym.sym == SDLK_F11)
                    FinishStopRecording(newVideoNameBuffer);
                else if (event.key.keysym.sym == SDLK_ESCAPE) FinishStopRecording("");
                continue;
            }
            if (event.type == SDL_TEXTINPUT && isNamingNewShot) {
                char ch = *event.text.text;
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') {
                    if (newShotNameBuffer.size() < 24) newShotNameBuffer += ch;
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN && isNamingNewShot) {
                if (event.key.keysym.sym == SDLK_BACKSPACE && !newShotNameBuffer.empty()) newShotNameBuffer.pop_back();
                else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
                    isNamingNewShot = false;
                    requestedShotCustomName = newShotNameBuffer;
                    takeShotRequested = true;
                } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                    isNamingNewShot = false;
                }
                continue;
            }
            if (event.type == SDL_TEXTINPUT && isNamingNewSave) {
                char ch = *event.text.text;
                if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                    (ch >= '0' && ch <= '9') || ch == '-' || ch == '_') {
                    if (newSaveNameBuffer.size() < 18) newSaveNameBuffer += ch;
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN && isNamingNewSave) {
                if (event.key.keysym.sym == SDLK_BACKSPACE && !newSaveNameBuffer.empty()) newSaveNameBuffer.pop_back();
                else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
                    if (!newSaveNameBuffer.empty() && saves.SaveToFile(newSaveNameBuffer, nodes, links, cam)) {
                        tabs.at(activeTabIdx).name = newSaveNameBuffer;
                        tabs.at(activeTabIdx).isDirty = false;
                        ShowStatus("Saved: " + newSaveNameBuffer);
                    }
                    isNamingNewSave = false;
                    subOpenInTopMenu = false;
                    activeTopMenu = -1;
                } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                    isNamingNewSave = false;
                }
                continue;
            }
            if (event.type == SDL_TEXTINPUT && menu.IsInteractive() && menu.editingSettingIdx != -1) {
                char ch = *event.text.text;
                if ((ch >= '0' && ch <= '9') || ch == '.' || (ch == '-' && menu.settingEditBuffer.empty())) {
                    if (menu.settingEditBuffer.size() < 10) menu.settingEditBuffer += ch;
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN && menu.IsInteractive() && menu.editingSettingIdx != -1) {
                if (event.key.keysym.sym == SDLK_BACKSPACE && !menu.settingEditBuffer.empty()) menu.settingEditBuffer.pop_back();
                else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) CommitSettingEdit(menuTarget);
                else if (event.key.keysym.sym == SDLK_ESCAPE) { menu.editingSettingIdx = -1; menu.settingEditBuffer.clear(); }
                continue;
            }
            if (event.type == SDL_TEXTINPUT && focusedNode != -1) {
                nodes.at(focusedNode)->OnTextInput(*event.text.text);
                continue;
            }
            if (event.type == SDL_KEYDOWN && focusedNode != -1) {
                if (event.key.keysym.sym == SDLK_BACKSPACE) nodes.at(focusedNode)->OnBackspace();
                else if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER || event.key.keysym.sym == SDLK_ESCAPE) {
                    nodes.at(focusedNode)->OnFocusLost();
                    focusedNode = -1;
                }
                continue;
            }
            if (event.type == SDL_KEYDOWN) {
                bool ctrl = (SDL_GetModState() & KMOD_CTRL) != 0;
                bool shift = (SDL_GetModState() & KMOD_SHIFT) != 0;
                bool alt = (SDL_GetModState() & KMOD_ALT) != 0;
                if (event.key.keysym.sym == SDLK_F1) {
                    shortcutsModalOpen = true;
                    activeTopMenu = -1;
                    continue;
                }
                if (event.key.keysym.sym == SDLK_TAB || (shift && event.key.keysym.sym == SDLK_a)) {
                    menu.Close();
                    activeTopMenu = -1;
                    recMenuOpen = false;
                    shotMenuOpen = false;
                    float sx = std::round(cam.ToWorldX(mouseX) / gridStep) * gridStep;
                    float sy = std::round(cam.ToWorldY(mouseY) / gridStep) * gridStep;
                    quickSearch.Open(sx, sy);
                    continue;
                }
                if (inspector.IsPointInside(mouseX, mouseY, width, height) && inspector.lastTarget == nullptr) {
                    if (event.key.keysym.sym == SDLK_LEFT) { inspector.ScrollHoriz(-4, width); continue; }
                    if (event.key.keysym.sym == SDLK_RIGHT) { inspector.ScrollHoriz(4, width); continue; }
                }
                if (event.key.keysym.sym == SDLK_DELETE) DeleteSelected();
                else if (event.key.keysym.sym == SDLK_F11) {
                    if (recorder.isRecording) BeginStopRecordingPrompt();
                    else StartRecordingMode(shift ? RecordMode::ViewClean : RecordMode::ViewWithUI);
                } else if (event.key.keysym.sym == SDLK_SPACE) {
                    isSimPaused = !isSimPaused;
                    for (auto& n : nodes) n->isBreakHit = false;
                } else if (event.key.keysym.sym == SDLK_F10) {
                    isSimPaused = true;
                    stepOnceRequested = true;
                    for (auto& n : nodes) n->isBreakHit = false;
                } else if (event.key.keysym.sym == SDLK_F9) {
                    for (auto& n : nodes) {
                        if (n->isSelected) { n->hasBreakpoint = !n->hasBreakpoint; n->isBreakHit = false; }
                    }
                } else if (!ctrl && !shift && !alt && event.key.keysym.sym == SDLK_f) {
                    FrameAllNodes();
                } else if (alt && event.key.keysym.sym == SDLK_LEFT) {
                    AlignSelected(true);
                } else if (alt && event.key.keysym.sym == SDLK_UP) {
                    AlignSelected(false);
                } else if (ctrl && event.key.keysym.sym == SDLK_a) {
                    for (auto& n : nodes) if (!n->isDeleting) n->isSelected = true;
                } else if ((ctrl && event.key.keysym.sym == SDLK_y) || (ctrl && shift && event.key.keysym.sym == SDLK_z)) {
                    DoRedo();
                } else if (ctrl && !shift && event.key.keysym.sym == SDLK_z) {
                    DoUndo();
                } else if (ctrl && event.key.keysym.sym == SDLK_c) {
                    clipboardData = saves.SerializeToString(nodes, links, cam, true);
                    pasteCount = 0;
                    ShowStatus("Copied");
                } else if (ctrl && event.key.keysym.sym == SDLK_v) {
                    if (!clipboardData.empty()) {
                        PushUndo();
                        pasteCount++;
                        int nPasted = saves.PasteFromString(clipboardData, nodes, links, gridStep * pasteCount, gridStep * pasteCount);
                        if (nPasted > 0) ShowStatus("Pasted: " + std::to_string(nPasted));
                    }
                } else if (ctrl && event.key.keysym.sym == SDLK_d) {
                    std::string dup = saves.SerializeToString(nodes, links, cam, true);
                    PushUndo();
                    int nPasted = saves.PasteFromString(dup, nodes, links, gridStep, gridStep);
                    if (nPasted > 0) ShowStatus("Duplicated");
                } else if (ctrl && event.key.keysym.sym == SDLK_s) {
                    if (saves.SaveToFile(saves.activeSaveName, nodes, links, cam)) {
                        tabs.at(activeTabIdx).name = saves.activeSaveName;
                        tabs.at(activeTabIdx).isDirty = false;
                        ShowStatus("Saved: " + saves.activeSaveName);
                    }
                } else if (ctrl && event.key.keysym.sym == SDLK_e) {
                    std::string cppCode;
                    bool noDeps = shift;
                    if (CodeExporter::ExportToCpp(saves.baseDir, tabs.at(activeTabIdx).name, nodes, links, cppCode, noDeps, true)) {
                        ShowStatus(std::string("Exported: ") + tabs.at(activeTabIdx).name + (noDeps ? ".hpp" : ".cpp"));
                    }
                } else if ((ctrl && event.key.keysym.sym == SDLK_p) || event.key.keysym.sym == SDLK_F12) {
                    pendingShotMode = shift ? 3 : 0;
                    requestedShotCustomName.clear();
                    takeShotRequested = true;
                }
            }
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_RESIZED) {
                width = event.window.data1;
                height = event.window.data2;
                canvas = Canvas(width, height);
                SDL_DestroyTexture(texture);
                texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
            }
            if (event.type == SDL_MOUSEMOTION) {
                mouseX = event.motion.x;
                mouseY = event.motion.y;
                menu.UpdateHover(width, height, mouseX, mouseY, menuTarget);
                if (activeTopMenu == 0) {
                    int dropX = menuX[0], dropY = 33, rowH = 30;
                    if (mouseX >= dropX && mouseX < dropX + topDropW) {
                        if (mouseY >= dropY + 1 * rowH && mouseY < dropY + 2 * rowH) {
                            saves.RefreshList();
                            subOpenInTopMenu = true;
                            fileSubKind = 0; // Projects
                        } else if (mouseY >= dropY + 3 * rowH && mouseY < dropY + 4 * rowH) {
                            subOpenInTopMenu = true;
                            fileSubKind = 1; // Export
                        }
                    }
                }
                if (shotMenuOpen) {
                    int dropW = 120, rowH = 30, dropY = 33;
                    if (mouseX >= shotBtnX && mouseX < shotBtnX + dropW &&
                        mouseY >= dropY && mouseY < dropY + 2 * rowH) {
                        shotSubCategory = (mouseY - dropY) / rowH;
                    }
                }
                if (recMenuOpen) {
                    int dropW = 120, rowH = 30, dropY = 33;
                    if (mouseX >= recBtnX && mouseX < recBtnX + dropW &&
                        mouseY >= dropY && mouseY < dropY + 2 * rowH) {
                        recSubCategory = (mouseY - dropY) / rowH;
                    }
                }
            }
            if (event.type == SDL_MOUSEWHEEL) {
                if (inspector.IsPointInside(mouseX, mouseY, width, height)) {
                    bool shiftHeld = (SDL_GetModState() & KMOD_SHIFT) != 0;
                    inspector.HandleWheel(event.wheel.y, shiftHeld, width, height);
                    continue;
                }
                CommitSettingEdit(menuTarget);
                menu.Close();
                activeTopMenu = -1;
                subOpenInTopMenu = false;
                recMenuOpen = false;
                shotMenuOpen = false;
                float oldZoom = cam.zoom;
                cam.zoom = std::clamp(cam.zoom + event.wheel.y * 0.1f, 0.4f, 2.5f);
                cam.x = mouseX - (mouseX - cam.x) * (cam.zoom / oldZoom);
                cam.y = mouseY - (mouseY - cam.y) * (cam.zoom / oldZoom);
            }
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                float wx = cam.ToWorldX(mouseX);
                float wy = cam.ToWorldY(mouseY);
                bool shiftHeld = (SDL_GetModState() & KMOD_SHIFT) != 0;
                if (event.button.button == SDL_BUTTON_RIGHT) {
                    if (mouseY <= 60) continue;
                    CommitSettingEdit(menuTarget);
                    activeTopMenu = -1;
                    subOpenInTopMenu = false;
                    recMenuOpen = false;
                    shotMenuOpen = false;
                    menu.Open(mouseX, mouseY, std::round(wx / gridStep) * gridStep, std::round(wy / gridStep) * gridStep);
                    for (int i = (int)nodes.size() - 1; i >= 0; --i) {
                        if (nodes.at(i)->isDeleting) continue;
                        if (wx >= nodes.at(i)->x && wx <= nodes.at(i)->x + nodes.at(i)->w &&
                            wy >= nodes.at(i)->y && wy <= nodes.at(i)->y + nodes.at(i)->h) {
                            menu.targetNodeIdx = i;
                            break;
                        }
                    }
                    if (menu.targetNodeIdx == -1) {
                        int hitWire = FindLinkAtScreenPos(mouseX, mouseY);
                        if (hitWire != -1) {
                            menu.targetLinkIdx = hitWire;
                            selectedLinkIdx = hitWire;
                            for (auto& n : nodes) n->isSelected = false;
                        }
                    }
                }
                if (event.button.button == SDL_BUTTON_MIDDLE) {
                    CommitSettingEdit(menuTarget);
                    menu.Close();
                    activeTopMenu = -1;
                    subOpenInTopMenu = false;
                    recMenuOpen = false;
                    shotMenuOpen = false;
                    middleDown = true;
                }
                if (event.button.button == SDL_BUTTON_LEFT) {
                    if (focusedNode != -1) {
                        nodes.at(focusedNode)->OnFocusLost();
                        focusedNode = -1;
                    }
                    if (isNamingNewVideo) {
                        int boxW = 220, boxH = 54, boxY = 33;
                        if (mouseX >= recBtnX && mouseX <= recBtnX + boxW && mouseY >= boxY && mouseY <= boxY + boxH) continue;
                    }
                    if (isNamingNewShot) {
                        int boxW = 220, boxH = 54, boxY = 33;
                        if (mouseX >= shotBtnX && mouseX <= shotBtnX + boxW && mouseY >= boxY && mouseY <= boxY + boxH) continue;
                    }
                    if (shotMenuOpen) {
                        int dropW = 120, rowH = 30, dropY = 33;
                        int subW = 110, subX = shotBtnX + dropW + 2, subY = dropY + shotSubCategory * rowH;
                        if (mouseX >= subX && mouseX < subX + subW && mouseY >= subY && mouseY < subY + 2 * rowH) {
                            int subRow = (mouseY - subY) / rowH;
                            pendingShotMode = shotSubCategory * 2 + subRow;
                            shotMenuOpen = false;
                            isNamingNewShot = true;
                            newShotNameBuffer = tabs.at(activeTabIdx).name;
                            continue;
                        }
                        if (mouseX >= shotBtnX && mouseX < shotBtnX + dropW && mouseY >= dropY && mouseY < dropY + 2 * rowH) {
                            shotSubCategory = (mouseY - dropY) / rowH;
                            continue;
                        }
                        shotMenuOpen = false;
                    }
                    if (recMenuOpen) {
                        int dropW = 120, rowH = 30, dropY = 33;
                        int subW = 110, subX = recBtnX + dropW + 2, subY = dropY + recSubCategory * rowH;
                        if (mouseX >= subX && mouseX < subX + subW && mouseY >= subY && mouseY < subY + 2 * rowH) {
                            int subRow = (mouseY - subY) / rowH;
                            StartRecordingMode((RecordMode)(recSubCategory * 2 + subRow));
                            continue;
                        }
                        if (mouseX >= recBtnX && mouseX < recBtnX + dropW && mouseY >= dropY && mouseY < dropY + 2 * rowH) {
                            recSubCategory = (mouseY - dropY) / rowH;
                            continue;
                        }
                        recMenuOpen = false;
                    }
                    if (activeTopMenu != -1) {
                        int dropX = menuX[activeTopMenu];
                        int dropY = 33;
                        int rowH = 30;
                        if (activeTopMenu == 0 && subOpenInTopMenu) {
                            int subX = dropX + topDropW + 2;
                            int subY = dropY + (fileSubKind == 0 ? 1 : 3) * rowH;
                            int subW = 230, subRowH = 28;
                            if (fileSubKind == 1) {
                                if (mouseX >= subX && mouseX < subX + subW && mouseY >= subY && mouseY < subY + 2 * subRowH) {
                                    int row = (mouseY - subY) / subRowH;
                                    bool noDeps = (row == 1);
                                    std::string code;
                                    if (CodeExporter::ExportToCpp(saves.baseDir, tabs.at(activeTabIdx).name, nodes, links, code, noDeps, true)) {
                                        ShowStatus(std::string("Exported: ") + tabs.at(activeTabIdx).name + (noDeps ? ".hpp" : ".cpp"));
                                    }
                                    subOpenInTopMenu = false;
                                    activeTopMenu = -1;
                                    continue;
                                }
                            } else {
                                int subTotalH = (1 + (int)saves.saveNames.size()) * subRowH;
                                if (mouseX >= subX && mouseX < subX + subW && mouseY >= subY && mouseY < subY + subTotalH) {
                                    int row = (mouseY - subY) / subRowH;
                                    if (row == 0) {
                                        isNamingNewSave = true;
                                        newSaveNameBuffer.clear();
                                    } else {
                                        std::string chosen = saves.saveNames.at(row - 1);
                                        if (mouseX >= subX + subW - 28) {
                                            saves.DeleteSave(chosen);
                                            ShowStatus("Deleted: " + chosen, true);
                                        } else {
                                            int existingTab = -1;
                                            for (int t = 0; t < (int)tabs.size(); ++t) {
                                                if (tabs.at(t).name == chosen) { existingTab = t; break; }
                                            }
                                            if (existingTab != -1) SwitchToTab(existingTab);
                                            else if (tabs.size() < 6 && !nodes.empty()) CreateNewTab(chosen);
                                            else tabs.at(activeTabIdx).name = chosen;
                                            PushUndo();
                                            inspector.ClearTarget();
                                            if (saves.LoadFromFile(chosen, nodes, links, cam)) {
                                                selectedLinkIdx = -1;
                                                focusedNode = -1;
                                                tabs.at(activeTabIdx).isDirty = false;
                                                ShowStatus("Loaded: " + chosen);
                                            }
                                            subOpenInTopMenu = false;
                                            activeTopMenu = -1;
                                        }
                                    }
                                    continue;
                                }
                            }
                        }
                        int counts[5] = { 4, 9, 5, 5, 3 };
                        int totalH = counts[activeTopMenu] * rowH;
                        if (mouseX >= dropX && mouseX < dropX + topDropW && mouseY >= dropY && mouseY < dropY + totalH) {
                            int r = (mouseY - dropY) / rowH;
                            if (activeTopMenu == 0) {
                                if (r == 0) { if (tabs.size() < 6) CreateNewTab("tab_" + std::to_string((int)tabs.size() + 1)); activeTopMenu = -1; }
                                else if (r == 1) { saves.RefreshList(); subOpenInTopMenu = true; fileSubKind = 0; }
                                else if (r == 2) {
                                    if (saves.SaveToFile(saves.activeSaveName, nodes, links, cam)) {
                                        tabs.at(activeTabIdx).name = saves.activeSaveName;
                                        tabs.at(activeTabIdx).isDirty = false;
                                        ShowStatus("Saved: " + saves.activeSaveName);
                                    }
                                    activeTopMenu = -1;
                                }
                                else if (r == 3) { subOpenInTopMenu = true; fileSubKind = 1; }
                            } else if (activeTopMenu == 1) {
                                if (r == 0) DoUndo();
                                else if (r == 1) DoRedo();
                                else if (r == 2) { clipboardData = saves.SerializeToString(nodes, links, cam, true); pasteCount = 0; ShowStatus("Copied"); }
                                else if (r == 3 && !clipboardData.empty()) { PushUndo(); pasteCount++; saves.PasteFromString(clipboardData, nodes, links, gridStep * pasteCount, gridStep * pasteCount); }
                                else if (r == 4) { std::string dup = saves.SerializeToString(nodes, links, cam, true); PushUndo(); saves.PasteFromString(dup, nodes, links, gridStep, gridStep); }
                                else if (r == 5) { for (auto& n : nodes) if (!n->isDeleting) n->isSelected = true; }
                                else if (r == 6) AlignSelected(true);
                                else if (r == 7) AlignSelected(false);
                                else if (r == 8) DeleteSelected();
                                activeTopMenu = -1;
                            } else if (activeTopMenu == 2) {
                                if (r == 0) isLightTheme = !isLightTheme;
                                else if (r == 1) { inspector.isEnabled = !inspector.isEnabled; if (inspector.isEnabled) inspector.isCollapsed = false; }
                                else if (r == 2) showWirePulses = !showWirePulses;
                                else if (r == 3) { FrameAllNodes(); activeTopMenu = -1; }
                                else if (r == 4) { cam.zoom = 1.0f; activeTopMenu = -1; }
                            } else if (activeTopMenu == 3) {
                                if (r == 0) { isSimPaused = !isSimPaused; for (auto& n : nodes) n->isBreakHit = false; }
                                else if (r == 1) { isSimPaused = true; stepOnceRequested = true; for (auto& n : nodes) n->isBreakHit = false; }
                                else if (r == 2) { simTime = 0.0f; ShowStatus("Timer reset"); }
                                else if (r == 3) { for (auto& n : nodes) if (n->isSelected) { n->hasBreakpoint = !n->hasBreakpoint; n->isBreakHit = false; } }
                                else if (r == 4) { for (auto& n : nodes) { n->hasBreakpoint = false; n->isBreakHit = false; } ShowStatus("Cleared breaks"); }
                                activeTopMenu = -1;
                            } else if (activeTopMenu == 4) {
                                if (r == 0) quickSearch.Open(cam.ToWorldX(width / 2), cam.ToWorldY(height / 2));
                                else if (r == 1) shortcutsModalOpen = true;
                                else if (r == 2) ShowStatus("Copycat Visual IDE // C++ & SDL2");
                                activeTopMenu = -1;
                            }
                            continue;
                        }
                    }
                    if (mouseY >= 0 && mouseY <= 32) {
                        menu.Close();
                        bool hitBarBtn = false;
                        for (int m = 0; m < 5; ++m) {
                            if (mouseX >= menuX[m] && mouseX < menuX[m] + menuW[m]) {
                                activeTopMenu = (activeTopMenu == m) ? -1 : m;
                                subOpenInTopMenu = false;
                                isNamingNewSave = false;
                                isNamingNewShot = false;
                                recMenuOpen = false;
                                shotMenuOpen = false;
                                hitBarBtn = true;
                                break;
                            }
                        }
                        if (hitBarBtn) continue;
                        activeTopMenu = -1;
                        subOpenInTopMenu = false;
                        if (mouseX >= shotBtnX && mouseX <= shotBtnX + shotBtnW) {
                            recMenuOpen = false;
                            if (isNamingNewShot) {
                                isNamingNewShot = false;
                                requestedShotCustomName = newShotNameBuffer;
                                takeShotRequested = true;
                            } else {
                                shotMenuOpen = !shotMenuOpen;
                            }
                            continue;
                        }
                        if (mouseX >= recBtnX && mouseX <= recBtnX + recBtnW) {
                            shotMenuOpen = false;
                            if (recorder.isRecording) BeginStopRecordingPrompt();
                            else recMenuOpen = !recMenuOpen;
                            continue;
                        }
                        int resetW = 76, stepW = 68, runW = 76;
                        int resetX = width - resetW - 8;
                        int stepX  = resetX - stepW - 4;
                        int runX   = stepX - runW - 4;
                        if (mouseX >= runX && mouseX <= runX + runW) {
                            isSimPaused = !isSimPaused;
                            for (auto& n : nodes) n->isBreakHit = false;
                        } else if (mouseX >= stepX && mouseX <= stepX + stepW) {
                            isSimPaused = true;
                            stepOnceRequested = true;
                            for (auto& n : nodes) n->isBreakHit = false;
                        } else if (mouseX >= resetX && mouseX <= resetX + resetW) {
                            simTime = 0.0f;
                            ShowStatus("Timer reset");
                        }
                        continue;
                    }
                    if (mouseY >= 33 && mouseY <= 60) {
                        activeTopMenu = -1;
                        subOpenInTopMenu = false;
                        recMenuOpen = false;
                        shotMenuOpen = false;
                        menu.Close();
                        int tabX = 8;
                        int tabW = 164;
                        for (int t = 0; t < (int)tabs.size(); ++t) {
                            if (mouseX >= tabX && mouseX <= tabX + tabW) {
                                if (mouseX >= tabX + tabW - 22) CloseTab(t);
                                else SwitchToTab(t);
                                break;
                            }
                            tabX += tabW + 4;
                        }
                        if (tabs.size() < 6 && mouseX >= tabX && mouseX <= tabX + 26) {
                            CreateNewTab("tab_" + std::to_string((int)tabs.size() + 1));
                        }
                        continue;
                    }
                    activeTopMenu = -1;
                    subOpenInTopMenu = false;
                    int inspRes = inspector.HandleMouseDown(mouseX, mouseY, width, height, GetSingleSelectedNode(), PushUndo, DeleteSelected);
                    if (inspRes > 0) continue;
                       if (menu.IsInteractive()) {
                        if (menu.targetLinkIdx != -1) {
                            if (mouseX >= menu.screenX && mouseX < menu.screenX + menu.width &&
                                mouseY >= menu.screenY && mouseY < menu.screenY + menu.itemHeight) {
                                int lIdx = menu.targetLinkIdx;
                                if (lIdx >= 0 && lIdx < (int)links.size()) {
                                    PushUndo();
                                    links.erase(links.begin() + lIdx);
                                    selectedLinkIdx = -1;
                                }
                            }
                            menu.Close();
                            continue;
                        }

                        if (menu.targetNodeIdx != -1 && menuTarget) {
                            if (menu.settingsSubOpen) {
                                auto setItems = menuTarget->GetSettingsMenu(-1, "");
                                int subX = menu.screenX + menu.width + 2;
                                int subY = menu.screenY;
                                int subH = (int)setItems.size() * menu.itemHeight;
                                if (mouseX >= subX && mouseX < subX + menu.subWidth &&
                                    mouseY >= subY && mouseY < subY + subH) {
                                    CommitSettingEdit(menuTarget);
                                    int clickedRow = (mouseY - subY) / menu.itemHeight;
                                    PushUndo();
                                    menuTarget->OnSettingAction(clickedRow);
                                    menu.editingSettingIdx = clickedRow;
                                    menu.settingEditBuffer.clear();
                                    continue;
                                }
                            }

                            CommitSettingEdit(menuTarget);
                            auto actions = menu.GetNodeActions(menuTarget);
                            int totalH = (int)actions.size() * menu.itemHeight;
                            if (mouseX >= menu.screenX && mouseX < menu.screenX + menu.width &&
                                mouseY >= menu.screenY && mouseY < menu.screenY + totalH) {
                                int idx = (mouseY - menu.screenY) / menu.itemHeight;
                                std::string act = actions.at(idx);
                                if (act == "Settings") {
                                    menu.settingsSubOpen = !menu.settingsSubOpen;
                                    continue;
                                } else if (act == "Breakpoint" || act == "Remove Break") {
                                    menuTarget->hasBreakpoint = !menuTarget->hasBreakpoint;
                                    menuTarget->isBreakHit = false;
                                } else if (act == "Delete") {
                                    PushUndo();
                                    DeleteNode(menu.targetNodeIdx);
                                }
                                menu.Close();
                                continue;
                            }
                            menu.Close();
                        } else {
                            auto cats = menu.GetCategories();
                            if (menu.activeCategory >= 0 && menu.activeCategory < (int)cats.size()) {
                                const auto& subItems = cats.at(menu.activeCategory).items;
                                int subX = menu.screenX + menu.width + 2;
                                int subY = menu.screenY + menu.activeCategory * menu.itemHeight;
                                int subH = (int)subItems.size() * menu.itemHeight;
                                if (mouseX >= subX && mouseX < subX + menu.subWidth &&
                                    mouseY >= subY && mouseY < subY + subH) {
                                    PushUndo();
                                    int cat = menu.activeCategory;
                                    int sub = (mouseY - subY) / menu.itemHeight;
                                    SpawnNodeByCategory(nodes, cat, sub, menu.spawnWorldX, menu.spawnWorldY);
                                    menu.Close();
                                    continue;
                                }
                            }
                            menu.Close();
                        }
                    }

                    bool hitSomething = false;
                    selectedLinkIdx = -1;

                    for (int i = (int)nodes.size() - 1; i >= 0; --i) {
                        auto& n = nodes.at(i);
                        if (n->isDeleting) continue;

                        for (int p = 0; p < (int)n->outputs.size(); ++p) {
                            float px, py;
                            n->GetOutputPos(p, px, py);
                            if (std::hypot(wx - px, wy - py) <= 12.0f) {
                                PushUndo();
                                bool altHeld = (SDL_GetModState() & KMOD_ALT) != 0;
                                int existingIdx = -1;
                                if (altHeld) {
                                    for (int k = (int)links.size() - 1; k >= 0; --k) {
                                        if (links.at(k).fromNode == i && links.at(k).fromPin == p) { existingIdx = k; break; }
                                    }
                                }
                                if (existingIdx != -1) {
                                    isDraggingWire = true;
                                    draggingFromOutput = false;
                                    wireAnchorNode = links.at(existingIdx).toNode;
                                    wireAnchorPin = links.at(existingIdx).toPin;
                                    links.erase(links.begin() + existingIdx);
                                } else {
                                    isDraggingWire = true;
                                    draggingFromOutput = true;
                                    wireAnchorNode = i;
                                    wireAnchorPin = p;
                                }
                                hitSomething = true;
                                break;
                            }
                        }
                        if (hitSomething) break;

                        for (int p = 0; p < (int)n->inputs.size(); ++p) {
                            float px, py;
                            n->GetInputPos(p, px, py);
                            if (std::hypot(wx - px, wy - py) <= 12.0f) {
                                for (int k = (int)links.size() - 1; k >= 0; --k) {
                                    if (links.at(k).toNode == i && links.at(k).toPin == p) {
                                        PushUndo();
                                        isDraggingWire = true;
                                        draggingFromOutput = true;
                                        wireAnchorNode = links.at(k).fromNode;
                                        wireAnchorPin = links.at(k).fromPin;
                                        links.erase(links.begin() + k);
                                        hitSomething = true;
                                        break;
                                    }
                                }
                            }
                            if (hitSomething) break;
                        }
                        if (hitSomething) break;

                        if (wx >= n->x + n->w - 16 && wx <= n->x + n->w &&
                            wy >= n->y + n->h - 16 && wy <= n->y + n->h) {
                            PushUndo();
                            resizedNode = i;
                            hitSomething = true;
                            break;
                        }

                        if (wx >= n->x && wx <= n->x + n->w &&
                            wy >= n->y && wy <= n->y + n->h) {
                            hitSomething = true;
                            if (shiftHeld) {
                                n->isSelected = !n->isSelected;
                            } else {
                                if (!n->isSelected) {
                                    for (auto& other : nodes) other->isSelected = false;
                                    n->isSelected = true;
                                }
                                if (n->OnMouseDown(wx - n->x, wy - n->y)) {
                                    PushUndo();
                                    interactingNode = i;
                                    focusedNode = i;
                                } else {
                                    PushUndo();
                                    draggedNode = i;
                                    dragOffsetX = wx - n->x;
                                    dragOffsetY = wy - n->y;
                                }
                            }
                            break;
                        }
                    }

                    if (!hitSomething) {
                        int hitWire = FindLinkAtScreenPos(mouseX, mouseY);
                        if (hitWire != -1) {
                            selectedLinkIdx = hitWire;
                            if (!shiftHeld) for (auto& n : nodes) n->isSelected = false;
                            hitSomething = true;
                        }
                    }

                    if (!hitSomething) {
                        if (!shiftHeld) for (auto& n : nodes) n->isSelected = false;
                        isBoxSelecting = true;
                        boxStartX = mouseX;
                        boxStartY = mouseY;
                    }
                }
            }
            if (event.type == SDL_MOUSEBUTTONUP) {
                if (event.button.button == SDL_BUTTON_MIDDLE) middleDown = false;
                if (event.button.button == SDL_BUTTON_LEFT) {
                    if (isBoxSelecting) {
                        float wx0 = cam.ToWorldX(std::min(boxStartX, mouseX));
                        float wy0 = cam.ToWorldY(std::min(boxStartY, mouseY));
                        float wx1 = cam.ToWorldX(std::max(boxStartX, mouseX));
                        float wy1 = cam.ToWorldY(std::max(boxStartY, mouseY));
                        for (auto& n : nodes) {
                            if (!n->isDeleting &&
                                n->x + n->w >= wx0 && n->x <= wx1 &&
                                n->y + n->h >= wy0 && n->y <= wy1) {
                                n->isSelected = true;
                            }
                        }
                        isBoxSelecting = false;
                    }
                    if (isDraggingWire) {
                        float wx = cam.ToWorldX(mouseX);
                        float wy = cam.ToWorldY(mouseY);
                        if (draggingFromOutput) {
                            for (int i = 0; i < (int)nodes.size(); ++i) {
                                if (i == wireAnchorNode || nodes.at(i)->isDeleting) continue;
                                for (int p = 0; p < (int)nodes.at(i)->inputs.size(); ++p) {
                                    float px, py;
                                    nodes.at(i)->GetInputPos(p, px, py);
                                    if (std::hypot(wx - px, wy - py) <= 16.0f) {
                                        std::erase_if(links, [i, p](const Link& l) { return l.toNode == i && l.toPin == p; });
                                        links.push_back({wireAnchorNode, wireAnchorPin, i, p});
                                        break;
                                    }
                                }
                            }
                        } else {
                            for (int i = 0; i < (int)nodes.size(); ++i) {
                                if (i == wireAnchorNode || nodes.at(i)->isDeleting) continue;
                                for (int p = 0; p < (int)nodes.at(i)->outputs.size(); ++p) {
                                    float px, py;
                                    nodes.at(i)->GetOutputPos(p, px, py);
                                    if (std::hypot(wx - px, wy - py) <= 16.0f) {
                                        std::erase_if(links, [&](const Link& l) { return l.toNode == wireAnchorNode && l.toPin == wireAnchorPin; });
                                        links.push_back({i, p, wireAnchorNode, wireAnchorPin});
                                        break;
                                    }
                                }
                            }
                        }
                        isDraggingWire = false;
                        wireAnchorNode = -1;
                        wireAnchorPin = -1;
                    }
                    inspector.HandleMouseUp();
                    draggedNode = -1;
                    resizedNode = -1;
                    if (interactingNode != -1) nodes.at(interactingNode)->OnMouseUp();
                    interactingNode = -1;
                }
            }
        }
        if (middleDown) {
            cam.x += (mouseX - prevMouseX);
            cam.y += (mouseY - prevMouseY);
        }
        if (inspector.isResizing) inspector.HandleMouseDrag(mouseX, width, gridStep);
        if (interactingNode != -1) {
            nodes.at(interactingNode)->OnMouseDrag(cam.ToWorldX(mouseX) - nodes.at(interactingNode)->x,
                                                   cam.ToWorldY(mouseY) - nodes.at(interactingNode)->y);
        }
        if (draggedNode != -1) {
            float targetX = std::round((cam.ToWorldX(mouseX) - dragOffsetX) / gridStep) * gridStep;
            float targetY = std::round((cam.ToWorldY(mouseY) - dragOffsetY) / gridStep) * gridStep;
            float dx = targetX - nodes.at(draggedNode)->x;
            float dy = targetY - nodes.at(draggedNode)->y;
            if (dx != 0.0f || dy != 0.0f) {
                for (auto& n : nodes) {
                    if (n->isSelected && !n->isDeleting) { n->x += dx; n->y += dy; }
                }
            }
        }
        if (resizedNode != -1) {
            auto& n = nodes.at(resizedNode);
            n->w = std::max(gridStep * 4, std::round((cam.ToWorldX(mouseX) - n->x) / gridStep) * gridStep);
            if (!n->compactRowMode) {
                n->h = std::max(gridStep * 3, std::round((cam.ToWorldY(mouseY) - n->y) / gridStep) * gridStep);
                n->UpdateAutoHeight();
            }
        }
        AudioEngine::ClearFrameVoices();
        bool shouldStep = (!isSimPaused) || stepOnceRequested;
        if (shouldStep) {
            simTime += stepOnceRequested ? 0.05f : dt;
            for (auto& n : nodes) {
                for (auto& inPin : n->inputs) inPin.data.clear();
            }
            for (const auto& link : links) {
                nodes.at(link.toNode)->inputs.at(link.toPin).data = nodes.at(link.fromNode)->outputs.at(link.fromPin).data;
            }
            bool hitBreakpointThisTick = false;
            for (auto& n : nodes) {
                if (n->isDeleting) continue;
                n->Process(simTime);
                float curSig = 0.0f;
                for (const auto& inP : n->inputs) {
                    if (!inP.data.empty()) curSig += inP.data.front();
                }
                if (n->hasBreakpoint && !stepOnceRequested) {
                    if (std::abs(curSig - n->prevInputSig) > 1e-4f && std::abs(curSig) > 1e-4f) {
                        n->isBreakHit = true;
                        hitBreakpointThisTick = true;
                    }
                }
                n->prevInputSig = curSig;
            }
            if (hitBreakpointThisTick) {
                isSimPaused = true;
                ShowStatus("Breakpoint hit", true);
            }
            stepOnceRequested = false;
        }
        inspector.Update(dt, GetSingleSelectedNode(), shouldStep, nodes, links, tabs.at(activeTabIdx).name);
        canvas.Clear(th.canvasBg);
        canvas.DrawDotGrid(cam.x, cam.y, gridStep * cam.zoom, th.gridDot);
        int baseThick = std::max(1, (int)std::round(2.0f * cam.zoom));
        float pulsePhase = std::fmod(simTime * 2.2f, 1.0f);
        for (int i = 0; i < (int)links.size(); ++i) {
            const auto& link = links.at(i);
            float x0, y0, x1, y1;
            nodes.at(link.fromNode)->GetOutputPos(link.fromPin, x0, y0);
            nodes.at(link.toNode)->GetInputPos(link.toPin, x1, y1);
            float sx0 = (float)cam.ToScreenX(x0), sy0 = (float)cam.ToScreenY(y0);
            float sx1 = (float)cam.ToScreenX(x1), sy1 = (float)cam.ToScreenY(y1);
            const auto& srcPin = nodes.at(link.fromNode)->outputs.at(link.fromPin);
            bool isSel = (i == selectedLinkIdx);
            bool isBoolHigh = (srcPin.dataType == PinDataType::Bool && !srcPin.data.empty() && srcPin.data.front() > 0.5f);
            uint32_t wireCol = BaseNode::GetPinColor(srcPin.dataType, isLightTheme);
            if (isSel) wireCol = 0xFF3B82F6;
            else if (srcPin.dataType == PinDataType::Bool) wireCol = isBoolHigh ? 0xFFD71921 : th.nodeSubText;
            int thick = isSel ? (baseThick + 2) : baseThick;
            canvas.DrawBezier(sx0, sy0, sx1, sy1, wireCol, thick);
            if (showWirePulses && isBoolHigh && !isSimPaused && cam.zoom >= 0.5f) {
                float px, py;
                EvalBezierPoint(sx0, sy0, sx1, sy1, pulsePhase, px, py);
                canvas.FillCircle((int)std::round(px), (int)std::round(py), std::max(2, (int)std::round(3.0f * cam.zoom)), 0xFFFFFFFF);
            }
        }
        if (isDraggingWire && wireAnchorNode != -1) {
            float ax, ay;
            if (draggingFromOutput) {
                nodes.at(wireAnchorNode)->GetOutputPos(wireAnchorPin, ax, ay);
                canvas.DrawBezier((float)cam.ToScreenX(ax), (float)cam.ToScreenY(ay),
                                  (float)mouseX, (float)mouseY, 0xFF3B82F6, baseThick + 1);
            } else {
                nodes.at(wireAnchorNode)->GetInputPos(wireAnchorPin, ax, ay);
                canvas.DrawBezier((float)mouseX, (float)mouseY,
                                  (float)cam.ToScreenX(ax), (float)cam.ToScreenY(ay), 0xFF3B82F6, baseThick + 1);
            }
        }
        for (int i = 0; i < (int)nodes.size(); ++i) {
            bool highlighted = nodes.at(i)->isSelected || nodes.at(i)->isBreakHit || (menu.IsInteractive() && menu.targetNodeIdx == i);
            nodes.at(i)->Draw(canvas, cam, highlighted, th, isLightTheme);
        }
        if (isDraggingWire && wireAnchorNode != -1) {
            PinDataType anchorType = draggingFromOutput
                                         ? nodes.at(wireAnchorNode)->outputs.at(wireAnchorPin).dataType
                                         : nodes.at(wireAnchorNode)->inputs.at(wireAnchorPin).dataType;
            int ringR = std::max(5, (int)std::round(7.0f * cam.zoom));
            for (int i = 0; i < (int)nodes.size(); ++i) {
                if (i == wireAnchorNode || nodes.at(i)->isDeleting) continue;
                if (draggingFromOutput) {
                    for (int p = 0; p < (int)nodes.at(i)->inputs.size(); ++p) {
                        if (nodes.at(i)->inputs.at(p).dataType == anchorType) {
                            float px, py;
                            nodes.at(i)->GetInputPos(p, px, py);
                            canvas.DrawRect(cam.ToScreenX(px) - ringR, cam.ToScreenY(py) - ringR, ringR * 2, ringR * 2, 0xFF3B82F6);
                        }
                    }
                } else {
                    for (int p = 0; p < (int)nodes.at(i)->outputs.size(); ++p) {
                        if (nodes.at(i)->outputs.at(p).dataType == anchorType) {
                            float px, py;
                            nodes.at(i)->GetOutputPos(p, px, py);
                            canvas.DrawRect(cam.ToScreenX(px) - ringR, cam.ToScreenY(py) - ringR, ringR * 2, ringR * 2, 0xFF3B82F6);
                        }
                    }
                }
            }
        }
        if (isBoxSelecting) {
            int bx = std::min(boxStartX, mouseX);
            int by = std::min(boxStartY, mouseY);
            int bw = std::abs(mouseX - boxStartX);
            int bh = std::abs(mouseY - boxStartY);
            canvas.DrawRect(bx, by, bw, bh, 0xFF3B82F6);
        }
        int hoveredWire = FindLinkAtScreenPos(mouseX, mouseY);
        if (hoveredWire != -1 && !menu.isOpen && !quickSearch.isOpen && mouseY > 60 && !inspector.IsPointInside(mouseX, mouseY, width, height)) {
            const auto& l = links.at(hoveredWire);
            const auto& outData = nodes.at(l.fromNode)->outputs.at(l.fromPin).data;
            std::string tip = outData.empty() ? "0" : FormatNum(outData.front());
            int tw = canvas.MeasureTextWidth(tip, 1) + 16;
            canvas.FillRect(mouseX + 12, mouseY - 24, tw, 22, th.uiPanelBg);
            canvas.DrawRect(mouseX + 12, mouseY - 24, tw, 22, th.uiBorder);
            canvas.DrawText(mouseX + 20, mouseY - 19, tip, th.uiText, 1);
        }
        inspector.Draw(canvas, width, height, mouseX, mouseY, th, isLightTheme);
        // ДВУХЪЯРУСНАЯ ШАПКА IDE (60 PX)
        canvas.FillRect(0, 0, width, 60, th.uiPanelBg);
        canvas.FillRect(0, 32, width, 1, th.uiBorder);
        canvas.FillRect(0, 60, width, 1, th.uiBorder);
        canvas.FillCircle(18, 16, 4, 0xFFD71921);
        canvas.DrawText(28, 9, "Copycat", th.uiText, 1);
        canvas.FillRect(112, 6, 1, 20, th.uiBorder);
        if (activeTopMenu != -1 && mouseY >= 0 && mouseY <= 32) {
            for (int m = 0; m < 5; ++m) {
                if (mouseX >= menuX[m] && mouseX < menuX[m] + menuW[m]) {
                    if (activeTopMenu != m) {
                        activeTopMenu = m;
                        subOpenInTopMenu = false;
                        isNamingNewSave = false;
                        isNamingNewShot = false;
                    }
                    break;
                }
            }
        }
        for (int m = 0; m < 5; ++m) {
            bool isAct = (activeTopMenu == m);
            bool hov = (mouseX >= menuX[m] && mouseX < menuX[m] + menuW[m] && mouseY >= 2 && mouseY <= 30);
            if (isAct || hov) canvas.FillRect(menuX[m], 3, menuW[m], 26, th.uiHoverBg);
            if (isAct) canvas.FillRect(menuX[m], 28, menuW[m], 2, 0xFF3B82F6);
            canvas.DrawText(menuX[m] + 10, 9, topMenus[m], isAct ? th.uiText : th.nodeSubText, 1);
        }
        canvas.FillRect(434, 6, 1, 20, th.uiBorder);
        bool shotHov = (mouseX >= shotBtnX && mouseX <= shotBtnX + shotBtnW && mouseY >= 4 && mouseY <= 28);
        canvas.FillRect(shotBtnX, 4, shotBtnW, 24, (shotMenuOpen || isNamingNewShot || shotHov) ? th.uiHoverBg : th.inputBoxBg);
        canvas.DrawRect(shotBtnX, 4, shotBtnW, 24, isNamingNewShot ? 0xFF3B82F6 : th.uiBorder);
        canvas.DrawText(shotBtnX + (shotBtnW - canvas.MeasureTextWidth("SHOT", 1)) / 2, 9, "SHOT", th.uiText, 1);
        bool recHov = (mouseX >= recBtnX && mouseX <= recBtnX + recBtnW && mouseY >= 4 && mouseY <= 28);
        bool blink = recorder.isRecording && !isNamingNewVideo && (std::fmod(realTime, 1.0f) < 0.5f);
        canvas.FillRect(recBtnX, 4, recBtnW, 24, recorder.isRecording ? 0xFFD71921 : (recHov || recMenuOpen ? th.uiHoverBg : th.inputBoxBg));
        canvas.DrawRect(recBtnX, 4, recBtnW, 24, recorder.isRecording ? 0xFFD71921 : th.uiBorder);
        canvas.FillCircle(recBtnX + 13, 16, 4, recorder.isRecording ? (blink ? 0xFFFFFFFF : 0xFFFF9999) : 0xFFD71921);
        const char* recLabel = !recorder.isRecording ? "REC" : (isNamingNewVideo ? "SAVE" : "STOP");
        canvas.DrawText(recBtnX + 24, 9, recLabel, recorder.isRecording ? 0xFFFFFFFF : th.uiText, 1);
        int resetW = 76, stepW = 68, runW = 76;
        int resetX = width - resetW - 8;
        int stepX  = resetX - stepW - 4;
        int runX   = stepX - runW - 4;
        char timeStr[32];
        std::snprintf(timeStr, sizeof(timeStr), "%.1fs", simTime);
        int timeW = canvas.MeasureTextWidth(timeStr, 1);
        if (runX - timeW - 24 > recBtnX + recBtnW + 16) {
            canvas.DrawText(runX - timeW - 14, 9, timeStr, th.nodeSubText, 1);
            canvas.FillRect(runX - timeW - 24, 6, 1, 20, th.uiBorder);
        }
        bool runHov = (mouseX >= runX && mouseX <= runX + runW && mouseY >= 4 && mouseY <= 28);
        canvas.FillRect(runX, 4, runW, 24, isSimPaused ? 0xFFD71921 : (runHov ? th.uiHoverBg : th.inputBoxBg));
        canvas.DrawRect(runX, 4, runW, 24, th.uiBorder);
        const char* runTxt = isSimPaused ? "Run" : "Pause";
        canvas.DrawText(runX + (runW - canvas.MeasureTextWidth(runTxt, 1)) / 2, 9, runTxt, isSimPaused ? 0xFFFFFFFF : th.uiText, 1);
        bool stpHov = (mouseX >= stepX && mouseX <= stepX + stepW && mouseY >= 4 && mouseY <= 28);
        canvas.FillRect(stepX, 4, stepW, 24, stpHov ? th.uiHoverBg : th.inputBoxBg);
        canvas.DrawRect(stepX, 4, stepW, 24, th.uiBorder);
        canvas.DrawText(stepX + (stepW - canvas.MeasureTextWidth("Step", 1)) / 2, 9, "Step", th.uiText, 1);
        bool rstHov = (mouseX >= resetX && mouseX <= resetX + resetW && mouseY >= 4 && mouseY <= 28);
        canvas.FillRect(resetX, 4, resetW, 24, rstHov ? th.uiHoverBg : th.inputBoxBg);
        canvas.DrawRect(resetX, 4, resetW, 24, th.uiBorder);
        canvas.DrawText(resetX + (resetW - canvas.MeasureTextWidth("Reset", 1)) / 2, 9, "Reset", th.uiText, 1);
        // ЯРУС 2: Полоса вкладок
        canvas.FillRect(0, 33, width, 27, th.inputBoxBg);
        int tabX = 8;
        int tabW = 164;
        for (int t = 0; t < (int)tabs.size(); ++t) {
            bool isActTab = (t == activeTabIdx);
            bool tabHov = (mouseX >= tabX && mouseX <= tabX + tabW && mouseY >= 34 && mouseY <= 59);
            canvas.FillRect(tabX, 35, tabW, 25, isActTab ? th.uiPanelBg : (tabHov ? th.uiHoverBg : th.inputBoxBg));
            canvas.DrawRect(tabX, 35, tabW, 25, isActTab ? th.uiBorder : th.inputBoxBg);
            if (isActTab) canvas.FillRect(tabX, 35, tabW, 2, 0xFF3B82F6);
            std::string tName = tabs.at(t).name;
            if (tName.size() > 13) tName = tName.substr(0, 13) + "..";
            if (tabs.at(t).isDirty) tName += "*";
            canvas.DrawText(tabX + 10, 41, tName, isActTab ? th.uiText : th.nodeSubText, 1);
            canvas.DrawText(tabX + tabW - 18, 41, "x", th.nodeSubText, 1);
            tabX += tabW + 4;
        }
        if (tabs.size() < 6 && tabX + 26 < width - 8) {
            bool plusHov = (mouseX >= tabX && mouseX <= tabX + 26 && mouseY >= 35 && mouseY <= 59);
            canvas.FillRect(tabX, 35, 26, 25, plusHov ? th.uiHoverBg : th.inputBoxBg);
            canvas.DrawRect(tabX, 35, 26, 25, th.uiBorder);
            canvas.DrawText(tabX + 9, 41, "+", th.uiText, 1);
        }
        bool anyBreak = false;
        int activeNodeCount = 0;
        for (const auto& n : nodes) {
            if (!n->isDeleting) activeNodeCount++;
            if (n->isBreakHit) anyBreak = true;
        }
        DrawIdeStatusBar(canvas, width, height, tabs.at(activeTabIdx).name,
                         isSimPaused, anyBreak, activeNodeCount, (int)links.size(),
                         cam.ToWorldX(mouseX), cam.ToWorldY(mouseY), cam.zoom, th);
        if (takeShotRequested) {
            takeShotRequested = false;
            std::string shotFile;
            if (saves.ExportSchemeScreenshot(nodes, links, cam, width, height, gridStep,
                                             isLightTheme, isSimPaused, anyBreak,
                                             tabs.at(activeTabIdx).name, mouseX, mouseY,
                                             pendingShotMode, shotFile, requestedShotCustomName, &canvas.pixels)) {
                ShowStatus("Saved shot: " + shotFile);
            } else {
                ShowStatus("Screenshot error", true);
            }
            requestedShotCustomName.clear();
        }
        for (int i = 0; i < (int)toasts.size(); ++i) {
            const auto& t = toasts.at(i);
            float alpha = std::clamp(t.timer / 0.45f, 0.0f, 1.0f);
            int idxFromBottom = (int)toasts.size() - 1 - i;
            int tw = canvas.MeasureTextWidth(t.text, 1) + 34;
            int thH = 28;
            int tx = 16;
            int ty = height - 34 - thH - idxFromBottom * (thH + 6);
            auto FadeColor = [&](uint32_t target, uint32_t bg) -> uint32_t {
                int r0 = (bg >> 16) & 0xFF, g0 = (bg >> 8) & 0xFF, b0 = bg & 0xFF;
                int r1 = (target >> 16) & 0xFF, g1 = (target >> 8) & 0xFF, b1 = target & 0xFF;
                int r = r0 + (int)((r1 - r0) * alpha);
                int g = g0 + (int)((g1 - g0) * alpha);
                int b = b0 + (int)((b1 - b0) * alpha);
                return 0xFF000000 | (r << 16) | (g << 8) | b;
            };
            uint32_t bgCol     = FadeColor(th.uiPanelBg, th.canvasBg);
            uint32_t borderCol = FadeColor(th.uiBorder, th.canvasBg);
            uint32_t textCol   = FadeColor(th.uiText, th.uiPanelBg);
            uint32_t dotCol    = FadeColor(t.isAlert ? 0xFFD71921 : 0xFF3B82F6, th.uiPanelBg);
            canvas.FillRect(tx, ty, tw, thH, bgCol);
            canvas.DrawRect(tx, ty, tw, thH, borderCol);
            canvas.FillCircle(tx + 12, ty + thH / 2, 3, dotCol);
            canvas.DrawText(tx + 22, ty + 8, t.text, textCol, 1);
        }
        auto EaseOut = [](float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            float u = 1.0f - t;
            return 1.0f - u * u * u;
        };
        auto BlendUi = [&](uint32_t target, uint32_t bg, float a) -> uint32_t {
            a = std::clamp(a, 0.0f, 1.0f);
            if (a >= 0.99f) return target;
            int r0 = (bg >> 16) & 0xFF, g0 = (bg >> 8) & 0xFF, b0 = bg & 0xFF;
            int r1 = (target >> 16) & 0xFF, g1 = (target >> 8) & 0xFF, b1 = target & 0xFF;
            int r = r0 + (int)((r1 - r0) * a);
            int g = g0 + (int)((g1 - g0) * a);
            int b = b0 + (int)((b1 - b0) * a);
            return 0xFF000000 | (r << 16) | (g << 8) | b;
        };
        if (namingShotAnim > 0.001f) {
            float a = EaseOut(namingShotAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int boxW = 220, boxH = 54;
            int boxX = shotBtnX, boxY = 33 + slideY;
            uint32_t bgCol  = BlendUi(th.uiPanelBg,  th.canvasBg, a);
            uint32_t inCol  = BlendUi(th.inputBoxBg, bgCol,       a);
            uint32_t txtCol = BlendUi(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendUi(th.nodeSubText,bgCol,       a);
            canvas.FillRect(boxX + 4, boxY + 4, boxW, boxH, BlendUi(th.nodeShadow, th.canvasBg, a));
            canvas.FillRect(boxX, boxY, boxW, boxH, bgCol);
            canvas.DrawRect(boxX, boxY, boxW, boxH, BlendUi(0xFF3B82F6, th.canvasBg, a));
            canvas.DrawText(boxX + 10, boxY + 6, "SAVE SHOT AS:", subCol, 1);
            canvas.FillRect(boxX + 8, boxY + 24, boxW - 16, 22, inCol);
            canvas.DrawRect(boxX + 8, boxY + 24, boxW - 16, 22, BlendUi(0xFF3B82F6, bgCol, a));
            canvas.DrawText(boxX + 14, boxY + 28, newShotNameBuffer + "_", txtCol, 1);
        }
        if (namingVideoAnim > 0.001f) {
            float a = EaseOut(namingVideoAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int boxW = 220, boxH = 54;
            int boxX = recBtnX, boxY = 33 + slideY;
            uint32_t bgCol  = BlendUi(th.uiPanelBg,  th.canvasBg, a);
            uint32_t inCol  = BlendUi(th.inputBoxBg, bgCol,       a);
            uint32_t txtCol = BlendUi(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendUi(th.nodeSubText,bgCol,       a);
            canvas.FillRect(boxX + 4, boxY + 4, boxW, boxH, BlendUi(th.nodeShadow, th.canvasBg, a));
            canvas.FillRect(boxX, boxY, boxW, boxH, bgCol);
            canvas.DrawRect(boxX, boxY, boxW, boxH, BlendUi(0xFFD71921, th.canvasBg, a));
            canvas.DrawText(boxX + 10, boxY + 6, "SAVE VIDEO AS:", subCol, 1);
            canvas.FillRect(boxX + 8, boxY + 24, boxW - 16, 22, inCol);
            canvas.DrawRect(boxX + 8, boxY + 24, boxW - 16, 22, BlendUi(0xFF3B82F6, bgCol, a));
            canvas.DrawText(boxX + 14, boxY + 28, newVideoNameBuffer + "_", txtCol, 1);
        }
        if (shotMenuAnim > 0.001f) {
            float a = EaseOut(shotMenuAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int dropW = 120, rowH = 30;
            int dropX = shotBtnX, dropY = 33 + slideY;
            const char* mainCats[2] = { "View", "Full" };
            int totalH = 2 * rowH;
            uint32_t shCol  = BlendUi(th.nodeShadow, th.canvasBg, a);
            uint32_t bgCol  = BlendUi(th.uiPanelBg,  th.canvasBg, a);
            uint32_t hovCol = BlendUi(th.uiHoverBg,  th.canvasBg, a);
            uint32_t brdCol = BlendUi(th.uiBorder,   th.canvasBg, a);
            uint32_t txtCol = BlendUi(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendUi(th.nodeSubText,bgCol,       a);
            canvas.FillRect(dropX + 4, dropY + 4, dropW, totalH, shCol);
            canvas.FillRect(dropX, dropY, dropW, totalH, bgCol);
            for (int i = 0; i < 2; ++i) {
                int ry = dropY + i * rowH;
                if (i == shotSubCategory) canvas.FillRect(dropX + 2, ry + 2, dropW - 4, rowH - 4, hovCol);
                canvas.DrawText(dropX + 12, ry + 8, mainCats[i], txtCol, 1);
                canvas.DrawText(dropX + dropW - 18, ry + 8, ">", subCol, 1);
            }
            canvas.DrawRect(dropX, dropY, dropW, totalH, brdCol);
            int subW = 110;
            int subX = dropX + dropW + 2;
            int subY = dropY + shotSubCategory * rowH;
            const char* subItems[2] = { "UI", "Clean" };
            canvas.FillRect(subX + 4, subY + 4, subW, totalH, shCol);
            canvas.FillRect(subX, subY, subW, totalH, bgCol);
            for (int j = 0; j < 2; ++j) {
                int jy = subY + j * rowH;
                bool hov = shotMenuOpen && (mouseX >= subX && mouseX < subX + subW && mouseY >= jy && mouseY < jy + rowH);
                if (hov) canvas.FillRect(subX + 2, jy + 2, subW - 4, rowH - 4, hovCol);
                uint32_t dotC = BlendUi((j == 1) ? 0xFFD71921 : 0xFF3B82F6, bgCol, a);
                canvas.FillCircle(subX + 14, jy + rowH / 2, 3, dotC);
                canvas.DrawText(subX + 26, jy + 8, subItems[j], txtCol, 1);
            }
            canvas.DrawRect(subX, subY, subW, totalH, brdCol);
        }
        if (recMenuAnim > 0.001f) {
            float a = EaseOut(recMenuAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int dropW = 120, rowH = 30;
            int dropX = recBtnX, dropY = 33 + slideY;
            const char* mainCats[2] = { "View", "Full" };
            int totalH = 2 * rowH;
            uint32_t shCol  = BlendUi(th.nodeShadow, th.canvasBg, a);
            uint32_t bgCol  = BlendUi(th.uiPanelBg,  th.canvasBg, a);
            uint32_t hovCol = BlendUi(th.uiHoverBg,  th.canvasBg, a);
            uint32_t brdCol = BlendUi(th.uiBorder,   th.canvasBg, a);
            uint32_t txtCol = BlendUi(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendUi(th.nodeSubText,bgCol,       a);
            canvas.FillRect(dropX + 4, dropY + 4, dropW, totalH, shCol);
            canvas.FillRect(dropX, dropY, dropW, totalH, bgCol);
            for (int i = 0; i < 2; ++i) {
                int ry = dropY + i * rowH;
                if (i == recSubCategory) canvas.FillRect(dropX + 2, ry + 2, dropW - 4, rowH - 4, hovCol);
                canvas.DrawText(dropX + 12, ry + 8, mainCats[i], txtCol, 1);
                canvas.DrawText(dropX + dropW - 18, ry + 8, ">", subCol, 1);
            }
            canvas.DrawRect(dropX, dropY, dropW, totalH, brdCol);
            int subW = 110;
            int subX = dropX + dropW + 2;
            int subY = dropY + recSubCategory * rowH;
            const char* subItems[2] = { "UI", "Clean" };
            canvas.FillRect(subX + 4, subY + 4, subW, totalH, shCol);
            canvas.FillRect(subX, subY, subW, totalH, bgCol);
            for (int j = 0; j < 2; ++j) {
                int jy = subY + j * rowH;
                bool hov = recMenuOpen && (mouseX >= subX && mouseX < subX + subW && mouseY >= jy && mouseY < jy + rowH);
                if (hov) canvas.FillRect(subX + 2, jy + 2, subW - 4, rowH - 4, hovCol);
                uint32_t dotC = BlendUi((j == 1) ? 0xFFD71921 : 0xFF3B82F6, bgCol, a);
                canvas.FillCircle(subX + 14, jy + rowH / 2, 3, dotC);
                canvas.DrawText(subX + 26, jy + 8, subItems[j], txtCol, 1);
            }
            canvas.DrawRect(subX, subY, subW, totalH, brdCol);
        }
        if (topMenuAnim > 0.001f && lastTopMenu >= 0 && lastTopMenu < 5) {
            float a = EaseOut(topMenuAnim);
            int slideY = (int)std::round((1.0f - a) * -8.0f);
            int dropX = menuX[lastTopMenu];
            int dropY = 33 + slideY;
            int rowH = 30;
            std::vector<MenuItemRow> rows;
            if (lastTopMenu == 0) {
                rows = {
                    { "New Tab",      "",       false },
                    { "Projects...",  "",       true  },
                    { "Save",         "Ctrl+S", false },
                    { "Export",       "Ctrl+E", true  }
                };
            } else if (lastTopMenu == 1) {
                rows = {
                    { "Undo",         "Ctrl+Z", false },
                    { "Redo",         "Ctrl+Y", false },
                    { "Copy",         "Ctrl+C", false },
                    { "Paste",        "Ctrl+V", false },
                    { "Duplicate",    "Ctrl+D", false },
                    { "Select All",   "Ctrl+A", false },
                    { "Align Left",   "Alt+Lt", false },
                    { "Align Top",    "Alt+Up", false },
                    { "Delete",       "Del",    false }
                };
            } else if (lastTopMenu == 2) {
                rows = {
                    { std::string("Theme: ") + (isLightTheme ? "Light" : "Dark"), "", false },
                    { std::string("Inspector: ") + (inspector.isEnabled ? "ON" : "OFF"), "", false },
                    { std::string("Wire Pulses: ") + (showWirePulses ? "ON" : "OFF"), "", false },
                    { "Frame All",    "F",      false },
                    { "Reset Zoom",   "100%",   false }
                };
            } else if (lastTopMenu == 3) {
                rows = {
                    { isSimPaused ? "Run" : "Pause", "Space", false },
                    { "Step Forward", "F10",    false },
                    { "Reset Timer",  "",       false },
                    { "Toggle Break", "F9",     false },
                    { "Clear Breaks", "",       false }
                };
            } else {
                rows = {
                    { "Quick Search",      "Tab", false },
                    { "Shortcuts Guide",   "F1",  false },
                    { "About Copycat",     "",    false }
                };
            }
            int totalH = (int)rows.size() * rowH;
            uint32_t shCol  = BlendUi(th.nodeShadow, th.canvasBg, a);
            uint32_t bgCol  = BlendUi(th.uiPanelBg,  th.canvasBg, a);
            uint32_t hovCol = BlendUi(th.uiHoverBg,  th.canvasBg, a);
            uint32_t brdCol = BlendUi(th.uiBorder,   th.canvasBg, a);
            uint32_t txtCol = BlendUi(th.uiText,     bgCol,       a);
            uint32_t subCol = BlendUi(th.nodeSubText,bgCol,       a);
            canvas.FillRect(dropX + 4, dropY + 4, topDropW, totalH, shCol);
            canvas.FillRect(dropX, dropY, topDropW, totalH, bgCol);
            for (int i = 0; i < (int)rows.size(); ++i) {
                int ry = dropY + i * rowH;
                bool hov = (activeTopMenu == lastTopMenu) &&
                           (mouseX >= dropX && mouseX < dropX + topDropW && mouseY >= ry && mouseY < ry + rowH);
                bool isSubActive = (lastTopMenu == 0 && subOpenInTopMenu && ((i == 1 && fileSubKind == 0) || (i == 3 && fileSubKind == 1)));
                if (hov || isSubActive) canvas.FillRect(dropX + 2, ry + 2, topDropW - 4, rowH - 4, hovCol);
                canvas.DrawText(dropX + 12, ry + 8, rows.at(i).label, txtCol, 1);
                if (rows.at(i).hasSub) {
                    canvas.DrawText(dropX + topDropW - 18, ry + 8, ">", subCol, 1);
                } else if (!rows.at(i).shortcut.empty()) {
                    int sw = canvas.MeasureTextWidth(rows.at(i).shortcut, 1);
                    canvas.DrawText(dropX + topDropW - sw - 12, ry + 8, rows.at(i).shortcut, subCol, 1);
                }
            }
            canvas.DrawRect(dropX, dropY, topDropW, totalH, brdCol);
            if (lastTopMenu == 0 && topSubMenuAnim > 0.001f) {
                float sa = a * EaseOut(topSubMenuAnim);
                int subSlideX = (int)std::round((1.0f - EaseOut(topSubMenuAnim)) * -10.0f);
                int subX = dropX + topDropW + 2 + subSlideX;
                int subY = dropY + (fileSubKind == 0 ? 1 : 3) * rowH;
                int subW = 230, subRowH = 28;
                int subTotalH = (fileSubKind == 1) ? (2 * subRowH) : ((1 + (int)saves.saveNames.size()) * subRowH);
                uint32_t sSh  = BlendUi(th.nodeShadow, th.canvasBg, sa);
                uint32_t sBg  = BlendUi(th.uiPanelBg,  th.canvasBg, sa);
                uint32_t sHov = BlendUi(th.uiHoverBg,  th.canvasBg, sa);
                uint32_t sBrd = BlendUi(th.uiBorder,   th.canvasBg, sa);
                uint32_t sTxt = BlendUi(th.uiText,     sBg,         sa);
                uint32_t sSub = BlendUi(th.nodeSubText,sBg,         sa);
                canvas.FillRect(subX + 4, subY + 4, subW, subTotalH, sSh);
                canvas.FillRect(subX, subY, subW, subTotalH, sBg);
                if (fileSubKind == 1) {
                    const char* expItems[2] = { "With Deps (.cpp)", "No Deps (.hpp)" };
                    for (int j = 0; j < 2; ++j) {
                        int jy = subY + j * subRowH;
                        bool hov = subOpenInTopMenu && (mouseX >= subX && mouseX < subX + subW && mouseY >= jy && mouseY < jy + subRowH);
                        if (hov) canvas.FillRect(subX + 2, jy + 2, subW - 4, subRowH - 4, sHov);
                        uint32_t dotC = BlendUi((j == 1) ? 0xFFD71921 : 0xFF3B82F6, sBg, sa);
                        canvas.FillCircle(subX + 12, jy + subRowH / 2, 3, dotC);
                        canvas.DrawText(subX + 24, jy + 7, expItems[j], sTxt, 1);
                    }
                } else {
                    bool hoverNew = subOpenInTopMenu && (mouseX >= subX && mouseX < subX + subW && mouseY >= subY && mouseY < subY + subRowH);
                    if (isNamingNewSave) {
                        canvas.FillRect(subX + 2, subY + 2, subW - 4, subRowH - 4, sHov);
                        canvas.DrawText(subX + 10, subY + 7, newSaveNameBuffer + "_", sTxt, 1);
                    } else {
                        if (hoverNew) canvas.FillRect(subX + 2, subY + 2, subW - 4, subRowH - 4, sHov);
                        canvas.DrawText(subX + 10, subY + 7, "+ Save As...", sTxt, 1);
                    }
                    for (int i = 0; i < (int)saves.saveNames.size(); ++i) {
                        int ry = subY + (i + 1) * subRowH;
                        bool rowHov = subOpenInTopMenu && (mouseX >= subX && mouseX < subX + subW && mouseY >= ry && mouseY < ry + subRowH);
                        if (rowHov) canvas.FillRect(subX + 2, ry + 2, subW - 4, subRowH - 4, sHov);
                        std::string itemName = saves.saveNames.at(i);
                        uint32_t itemCol = (itemName == saves.activeSaveName) ? sTxt : sSub;
                        canvas.DrawText(subX + 10, ry + 7, itemName, itemCol, 1);
                        canvas.DrawText(subX + subW - 20, ry + 7, "x", sSub, 1);
                    }
                }
                canvas.DrawRect(subX, subY, subW, subTotalH, sBrd);
            }
        }
        if (shortcutsModalOpen) {
            int mw = 480, mh = 340;
            int mx0 = (width - mw) / 2, my0 = (height - mh) / 2;
            canvas.FillRect(mx0 + 6, my0 + 6, mw, mh, th.nodeShadow);
            canvas.FillRect(mx0, my0, mw, mh, th.uiPanelBg);
            canvas.FillRect(mx0, my0, mw, 32, th.uiHoverBg);
            canvas.DrawRect(mx0, my0, mw, mh, 0xFF3B82F6);
            canvas.FillCircle(mx0 + 16, my0 + 16, 4, 0xFFD71921);
            canvas.DrawText(mx0 + 28, my0 + 9, "COPYCAT // SHORTCUTS GUIDE", th.uiText, 1);
            canvas.DrawText(mx0 + mw - 24, my0 + 9, "x", th.nodeSubText, 1);
            const char* keysList[10] = {
                "Tab / Shift+A", "F", "Space / F10", "F9", "Ctrl+Z / Ctrl+Y",
                "Ctrl+C / V / D", "Alt+Left / Up", "Ctrl+S / Ctrl+E", "F11 / F12", "MMB / Wheel"
            };
            const char* descList[10] = {
                "Quick Node Search", "Frame All Nodes", "Pause / Step Sim", "Toggle Breakpoint",
                "Undo / Redo", "Copy / Paste / Dup", "Align Selected", "Save / Export C++",
                "Rec Video / Shot", "Pan / Zoom Canvas"
            };
            for (int r = 0; r < 10; ++r) {
                int ry = my0 + 44 + r * 28;
                canvas.DrawText(mx0 + 18, ry, keysList[r], 0xFF3B82F6, 1);
                canvas.DrawText(mx0 + 210, ry, descList[r], th.uiText, 1);
            }
        }
        BaseNode* currentTarget = (menu.targetNodeIdx >= 0 && menu.targetNodeIdx < (int)nodes.size())
                                      ? nodes.at(menu.targetNodeIdx).get() : nullptr;
        menu.Draw(canvas, width, height, mouseX, mouseY, currentTarget, th);
        quickSearch.Draw(canvas, width, height, mouseX, mouseY, th);
        if (recorder.isRecording && !recorder.isNaming) {
            if (recorder.mode == RecordMode::ViewWithUI) {
                recorder.PushVideoFrame(canvas.pixels, width, height);
            } else {
                recorder.RenderCustomFrame(gridStep, nodes, links, cam, th, isLightTheme,
                                           isSimPaused, anyBreak, tabs.at(activeTabIdx).name, mouseX, mouseY,
                                           showWirePulses, simTime);
            }
        }
        SDL_UpdateTexture(texture, nullptr, canvas.pixels.data(), width * sizeof(uint32_t));
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
        prevMouseX = mouseX;
        prevMouseY = mouseY;
    }
    if (tabs.at(activeTabIdx).isDirty && !nodes.empty()) {
        std::string prevActive = saves.activeSaveName;
        saves.SaveToFile("autosave", nodes, links, cam);
        saves.activeSaveName = prevActive;
    }
    if (recorder.isRecording) {
        std::string dummy;
        recorder.Stop(dummy);
    }
    AudioEngine::Shutdown();
    SDL_StopTextInput();
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}