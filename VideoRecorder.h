#pragma once
#include <cstdio>
#include <string>
#include <vector>
#include <filesystem>
#include <chrono>
#include <ctime>
#include <fstream>
#include <mutex>
#include <cstdint>
#include <algorithm>
#include <cmath>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"
#include "WorkspaceUI.h"

namespace fs = std::filesystem;

enum class RecordMode {
    ViewWithUI = 0,
    ViewClean = 1,
    AllNodesWithUI = 2,
    AllNodesClean = 3
};

class VideoRecorder {
public:
    bool isRecording = false;
    bool isNaming = false;
    RecordMode mode = RecordMode::ViewWithUI;
    FILE* videoPipe = nullptr;
    std::ofstream audioOut;
    std::mutex audioMutex;

    int recWidth = 0;
    int recHeight = 0;
    Camera fixedFullCam;
    std::string tempVideoPath;
    std::string tempAudioPath;
    std::string finalMp4Path;
    std::string finalShortName;
    int frameCount = 0;
    std::chrono::steady_clock::time_point recStartTime;

    bool IsCleanMode() const {
        return mode == RecordMode::ViewClean || mode == RecordMode::AllNodesClean;
    }

    bool IsAllNodesMode() const {
        return mode == RecordMode::AllNodesWithUI || mode == RecordMode::AllNodesClean;
    }

    void ComputeFullBounds1To1(const NodeList& nodes, float gridStep, int fallbackW, int fallbackH,
                               int& outW, int& outH, Camera& outCam) const {
        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        bool hasAny = false;
        for (const auto& n : nodes) {
            if (n->isDeleting) continue;
            minX = std::min(minX, n->x);
            minY = std::min(minY, n->y);
            maxX = std::max(maxX, n->x + n->w);
            maxY = std::max(maxY, n->y + n->h);
            hasAny = true;
        }
        if (!hasAny) {
            outW = (fallbackW / 2) * 2;
            outH = (fallbackH / 2) * 2;
            outCam = Camera{};
            return;
        }

        float padLeft = 48.0f;
        float padRight = 48.0f;
        float padTop = IsCleanMode() ? 48.0f : 72.0f;
        float padBottom = IsCleanMode() ? 56.0f : 56.0f;

        int rawW = (int)std::ceil((maxX - minX) + padLeft + padRight);
        int rawH = (int)std::ceil((maxY - minY) + padTop + padBottom);

        outW = std::max(320, ((rawW + 1) / 2) * 2);
        outH = std::max(240, ((rawH + 1) / 2) * 2);

        outCam.zoom = 1.0f;
        outCam.x = padLeft - minX;
        outCam.y = padTop - minY;
    }

    bool Start(const std::string& baseDir, const std::string& projName, int winW, int winH,
               RecordMode recMode, const NodeList& nodes, float gridStep) {
        if (isRecording) return false;

        mode = recMode;
        isNaming = false;

        if (IsAllNodesMode()) {
            ComputeFullBounds1To1(nodes, gridStep, winW, winH, recWidth, recHeight, fixedFullCam);
        } else {
            recWidth = (winW / 2) * 2;
            recHeight = (winH / 2) * 2;
        }

        if (recWidth <= 0 || recHeight <= 0) return false;

        std::string videoDir = baseDir + "/videos";
        std::error_code ec;
        if (!fs::exists(videoDir, ec)) fs::create_directories(videoDir, ec);

        auto now = std::chrono::system_clock::now();
        std::time_t t = std::chrono::system_clock::to_time_t(now);
        char timeBuf[32];
        std::strftime(timeBuf, sizeof(timeBuf), "%H%M%S", std::localtime(&t));

        const char* prefixes[4] = { "view_ui_", "view_clean_", "full_ui_", "full_clean_" };
        finalShortName = std::string(prefixes[(int)mode]) + projName + "_" + std::string(timeBuf) + ".mp4";
        finalMp4Path   = videoDir + "/" + finalShortName;
        tempVideoPath  = videoDir + "/.tmp_vid.mp4";
        tempAudioPath  = videoDir + "/.tmp_aud.raw";

        {
            std::lock_guard<std::mutex> lock(audioMutex);
            audioOut.open(tempAudioPath, std::ios::binary);
            if (!audioOut.is_open()) return false;
        }

        char q = '"';
        std::string cmd = std::string("ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgra -s ") +
                          std::to_string(recWidth) + "x" + std::to_string(recHeight) +
                          " -r 60 -i - -c:v libx264 -preset ultrafast -crf 18 -pix_fmt yuv420p " +
                          q + tempVideoPath + q;

        videoPipe = popen(cmd.c_str(), "w");
        if (!videoPipe) {
            std::lock_guard<std::mutex> lock(audioMutex);
            audioOut.close();
            return false;
        }

        frameCount = 0;
        recStartTime = std::chrono::steady_clock::now();
        isRecording = true;
        return true;
    }

    void PushAudioSamples(const float* samples, int count) {
        if (!isRecording || isNaming) return;
        std::lock_guard<std::mutex> lock(audioMutex);
        if (audioOut.is_open()) {
            audioOut.write(reinterpret_cast<const char*>(samples), count * sizeof(float));
        }
    }

    void RenderCustomFrame(float gridStep, const NodeList& nodes, const LinkList& links,
                           const Camera& userCam, const ThemePalette& th, bool isLightTheme,
                           bool isSimPaused, bool anyBreak, const std::string& tabName,
                           int mouseX, int mouseY, bool showWirePulses, float simTime) {
        if (!isRecording || isNaming) return;

        int w = recWidth;
        int h = recHeight;
        Canvas recCanvas(w, h);
        Camera activeCam = IsAllNodesMode() ? fixedFullCam : userCam;

        recCanvas.Clear(th.canvasBg);
        recCanvas.DrawDotGrid(activeCam.x, activeCam.y, gridStep * activeCam.zoom, th.gridDot);

        int baseThick = std::max(1, (int)std::round(2.0f * activeCam.zoom));
        float pulsePhase = std::fmod(simTime * 2.2f, 1.0f);

        for (int i = 0; i < (int)links.size(); ++i) {
            const auto& link = links.at(i);
            float x0, y0, x1, y1;
            nodes.at(link.fromNode)->GetOutputPos(link.fromPin, x0, y0);
            nodes.at(link.toNode)->GetInputPos(link.toPin, x1, y1);

            float sx0 = (float)activeCam.ToScreenX(x0), sy0 = (float)activeCam.ToScreenY(y0);
            float sx1 = (float)activeCam.ToScreenX(x1), sy1 = (float)activeCam.ToScreenY(y1);

            const auto& srcPin = nodes.at(link.fromNode)->outputs.at(link.fromPin);
            bool isBoolHigh = (srcPin.dataType == PinDataType::Bool && !srcPin.data.empty() && srcPin.data.front() > 0.5f);
            uint32_t wireCol = BaseNode::GetPinColor(srcPin.dataType, isLightTheme);

            if (srcPin.dataType == PinDataType::Bool) {
                wireCol = isBoolHigh ? 0xFFD71921 : th.nodeSubText;
            }
            recCanvas.DrawBezier(sx0, sy0, sx1, sy1, wireCol, baseThick);

            if (showWirePulses && isBoolHigh && !isSimPaused && activeCam.zoom >= 0.5f) {
                float dist = std::max(45.0f, std::abs(sx1 - sx0) * 0.5f);
                float cx0 = sx0 + dist, cy0 = sy0;
                float cx1 = sx1 - dist, cy1 = sy1;
                float u = 1.0f - pulsePhase;
                float px = u*u*u*sx0 + 3*u*u*pulsePhase*cx0 + 3*u*pulsePhase*pulsePhase*cx1 + pulsePhase*pulsePhase*pulsePhase*sx1;
                float py = u*u*u*sy0 + 3*u*u*pulsePhase*cy0 + 3*u*pulsePhase*pulsePhase*cy1 + pulsePhase*pulsePhase*pulsePhase*sy1;
                recCanvas.FillCircle((int)std::round(px), (int)std::round(py), std::max(2, (int)std::round(3.0f * activeCam.zoom)), 0xFFFFFFFF);
            }
        }

        int activeCount = 0;
        for (int i = 0; i < (int)nodes.size(); ++i) {
            if (!nodes.at(i)->isDeleting) activeCount++;
            nodes.at(i)->Draw(recCanvas, activeCam, nodes.at(i)->isBreakHit, th, isLightTheme);
        }

        if (IsCleanMode()) {
            int pad = 24;
            recCanvas.FillRect(0, 0, w, pad, th.canvasBg);
            recCanvas.FillRect(0, h - pad, w, pad, th.canvasBg);
            recCanvas.FillRect(0, 0, pad, h, th.canvasBg);
            recCanvas.FillRect(w - pad, 0, pad, h, th.canvasBg);
            recCanvas.DrawRect(pad, pad, w - pad * 2, h - pad * 2, th.uiBorder);

            std::string wm = "Copycat";
            int tw = recCanvas.MeasureTextWidth(wm, 1);
            int boxW = tw + 28;
            int boxH = 24;
            int bx = w - pad - boxW - 12;
            int by = h - pad - boxH - 12;

            recCanvas.FillRect(bx, by, boxW, boxH, th.uiPanelBg);
            recCanvas.DrawRect(bx, by, boxW, boxH, th.uiBorder);
            recCanvas.FillCircle(bx + 11, by + boxH / 2, 3, 0xFFD71921);
            recCanvas.DrawText(bx + 20, by + 6, wm, th.uiText, 1);
        } else {
            recCanvas.FillRect(0, 0, w, 42, th.uiPanelBg);
            recCanvas.FillRect(0, 42, w, 1, th.uiBorder);
            recCanvas.FillCircle(20, 21, 5, 0xFFD71921);
            recCanvas.DrawText(32, 14, "Copycat  //  " + tabName, th.uiText, 1);

            DrawIdeStatusBar(recCanvas, w, h, tabName, isSimPaused, anyBreak, activeCount, (int)links.size(),
                             activeCam.ToWorldX(mouseX), activeCam.ToWorldY(mouseY), activeCam.zoom, th);
        }

        PushVideoFrame(recCanvas.pixels, w, h);
    }

    void PushVideoFrame(const std::vector<uint32_t>& pixels, int srcW, int srcH) {
        if (!isRecording || isNaming || !videoPipe) return;
        std::vector<uint32_t> rowBuf(recWidth, 0xFF000000);
        int copyW = std::min(srcW, recWidth);
        int copyH = std::min(srcH, recHeight);

        for (int y = 0; y < recHeight; ++y) {
            if (y < copyH) {
                std::copy_n(&pixels[y * srcW], copyW, rowBuf.begin());
            } else {
                std::fill(rowBuf.begin(), rowBuf.end(), 0xFF000000);
            }
            fwrite(rowBuf.data(), sizeof(uint32_t), recWidth, videoPipe);
        }
        frameCount++;
    }

    bool Stop(std::string& outSavedName, const std::string& customName = "") {
        if (!isRecording) return false;
        isRecording = false;
        isNaming = false;

        double elapsedSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - recStartTime).count();
        double actualFps = (elapsedSec > 0.1 && frameCount > 1) ? ((double)frameCount / elapsedSec) : 60.0;

        if (videoPipe) {
            fflush(videoPipe);
            pclose(videoPipe);
            videoPipe = nullptr;
        }
        {
            std::lock_guard<std::mutex> lock(audioMutex);
            if (audioOut.is_open()) audioOut.close();
        }

        if (!customName.empty()) {
            fs::path p(finalMp4Path);
            finalShortName = customName + ".mp4";
            finalMp4Path = (p.parent_path() / finalShortName).string();
        }

        std::error_code ec;
        bool hasAudio = (fs::exists(tempAudioPath, ec) && fs::file_size(tempAudioPath, ec) > 1024);

        char q = '"';
        int res = -1;
            if (hasAudio) {
            std::string muxCmd = std::string("ffmpeg -y -loglevel error -itsscale ") +
                                 std::to_string(60.0 / actualFps) + " -i " + q + tempVideoPath + q +
                                 " -f f32le -ar 44100 -ac 1 -i " + q + tempAudioPath + q +
                                 " -c:v copy -c:a aac -b:a 192k -shortest " + q + finalMp4Path + q;
            res = std::system(muxCmd.c_str());
        } else {
            std::string fixCmd = std::string("ffmpeg -y -loglevel error -itsscale ") +
                                 std::to_string(60.0 / actualFps) + " -i " + q + tempVideoPath + q +
                                 " -c:v copy " + q + finalMp4Path + q;
            res = std::system(fixCmd.c_str());
        }
        fs::remove(tempVideoPath, ec);
        fs::remove(tempAudioPath, ec);
        outSavedName = finalShortName;
        return (res == 0);
    }
};