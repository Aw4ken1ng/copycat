#pragma once
#include <SDL.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <memory>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "Nodes.h"
#include "WorkspaceUI.h"

namespace fs = std::filesystem;

using NodeList = std::vector<std::unique_ptr<BaseNode>>;
using LinkList = std::vector<Link>;

struct SaveManager {
    std::string baseDir;
    std::string folder;
    StringList saveNames;
    std::string shotFolder;
    StringList shotNames;
    std::string activeSaveName = "default";

    SaveManager() {
        const char* home = std::getenv("HOME");
        baseDir = home ? (std::string(home) + "/CopycatProjects") : "CopycatProjects";
        folder = baseDir + "/saves";
        shotFolder = baseDir + "/screenshots";
        RefreshList();
    }

    void RefreshList() {
        saveNames.clear();
        std::error_code ec;
        if (!fs::exists(folder, ec)) {
            fs::create_directories(folder, ec);
        }
        for (const auto& entry : fs::directory_iterator(folder, ec)) {
            if (entry.is_regular_file() && entry.path().extension() == ".ccat") {
                saveNames.push_back(entry.path().stem().string());
            }
        }
        std::sort(saveNames.begin(), saveNames.end());

        shotNames.clear();
        if (!fs::exists(shotFolder, ec)) {
            fs::create_directories(shotFolder, ec);
        }
        for (const auto& entry : fs::directory_iterator(shotFolder, ec)) {
            if (entry.is_regular_file() && entry.path().extension() == ".bmp") {
                shotNames.push_back(entry.path().stem().string());
            }
        }
        std::sort(shotNames.begin(), shotNames.end());
    }

    void DeleteSave(const std::string& name) {
        std::error_code ec;
        fs::remove(folder + "/" + name + ".ccat", ec);
        RefreshList();
    }

    void DeleteShot(const std::string& name) {
        std::error_code ec;
        fs::remove(shotFolder + "/" + name + ".bmp", ec);
        RefreshList();
    }

    static std::string GetNodeTypeTag(const BaseNode* n) {
        if (dynamic_cast<const NumberInputNode*>(n)) return "Number";
        if (dynamic_cast<const SliderNode*>(n))      return "Slider";
        if (dynamic_cast<const BoolNode*>(n))        return "Bool";
        if (dynamic_cast<const ButtonNode*>(n))      return "Button";
        if (dynamic_cast<const CommentNode*>(n))     return "Comment";
        if (dynamic_cast<const IfNode*>(n))          return "If";
        if (const auto* cmp = dynamic_cast<const CompareNode*>(n)) {
            if (cmp->mode == 1) return "Less";
            if (cmp->mode == 2) return "Equal";
            return "Greater";
        }
        if (const auto* gate = dynamic_cast<const LogicGateNode*>(n)) {
            if (gate->gate == GateType::Or)  return "Or";
            if (gate->gate == GateType::Xor) return "Xor";
            return "And";
        }
        if (dynamic_cast<const NotNode*>(n))         return "Not";
        if (dynamic_cast<const SRLatchNode*>(n))     return "SRLatch";
        if (dynamic_cast<const PulseNode*>(n))       return "Pulse";
        if (dynamic_cast<const TimerNode*>(n))       return "Timer";
        if (dynamic_cast<const ClockNode*>(n))       return "Clock";
        if (dynamic_cast<const CounterNode*>(n))     return "Counter";
        if (const auto* m = dynamic_cast<const MathNode*>(n)) {
            if (m->op == MathOp::Sub) return "Sub";
            if (m->op == MathOp::Mul) return "Mul";
            if (m->op == MathOp::Div) return "Div";
            return "Add";
        }
        if (const auto* tr = dynamic_cast<const TrigNode*>(n)) return tr->isCos ? "Cos" : "Sin";
        if (dynamic_cast<const CustomExprNode*>(n))  return "CustomExpr";
        if (dynamic_cast<const PointNode*>(n))       return "Point";
        if (dynamic_cast<const DistanceNode*>(n))    return "Distance";
        if (dynamic_cast<const CircleNode*>(n))      return "Circle";
        if (dynamic_cast<const SegmentNode*>(n))     return "Segment";
        if (dynamic_cast<const VectorNode*>(n))      return "Vector";
        if (dynamic_cast<const FuncNode*>(n))        return "Func";
        if (dynamic_cast<const MergeLayerNode*>(n))  return "Merge";
        if (dynamic_cast<const Plotter2DNode*>(n))   return "Plotter2D";
        if (dynamic_cast<const InspectorNode*>(n))   return "Inspector";
        if (dynamic_cast<const WaveGenNode*>(n))     return "WaveGen";
        if (dynamic_cast<const LineChartNode*>(n))   return "LineChart";
        if (dynamic_cast<const BarChartNode*>(n))    return "BarChart";
        if (dynamic_cast<const NoteFreqNode*>(n))    return "NoteFreq";
        if (dynamic_cast<const SpeakerNode*>(n))     return "Speaker";

        if (dynamic_cast<const FactorialNode*>(n))   return "Factorial";
        if (dynamic_cast<const PermuteNode*>(n))     return "Permute";
        if (dynamic_cast<const CombineNode*>(n))     return "Combine";
        if (dynamic_cast<const ProbabilityNode*>(n)) return "Probability";
        if (dynamic_cast<const RandomNode*>(n))      return "Random";
        if (dynamic_cast<const StatsNode*>(n))       return "Stats";

        if (dynamic_cast<const StepSeq8Node*>(n))    return "StepSeq8";
        if (dynamic_cast<const ScaleNode*>(n))       return "Scale";
        if (dynamic_cast<const ADSRNode*>(n))        return "ADSR";
        if (dynamic_cast<const GlyphPercNode*>(n))   return "GlyphPerc";

        return "Unknown";
    }

    static BaseNode* ParseNodeLine(const std::string& line) {
        std::istringstream nss(line);
        std::string tag;
        float x = 0, y = 0, w = 192, h = 96;
        nss >> tag >> x >> y >> w >> h;

        BaseNode* node = nullptr;
        if (tag == "Number") { float v = 0; nss >> v; node = new NumberInputNode(x, y, v); }
        else if (tag == "Slider") {
            float v = 5, mn = 0, mx = 20, st = 0.1f; nss >> v >> mn >> mx >> st;
            auto* s = new SliderNode(x, y, v); s->minVal = mn; s->maxVal = mx; s->step = st; node = s;
        }
        else if (tag == "Bool") { int st = 0; nss >> st; auto* b = new BoolNode(x, y); b->state = (st != 0); node = b; }
        else if (tag == "Button") {
            int latch = 0, pressed = 0;
            nss >> latch >> pressed;
            auto* btn = new ButtonNode(x, y);
            btn->latchMode = (latch != 0);
            btn->isPressed = btn->latchMode && (pressed != 0);
            node = btn;
        }
        else if (tag == "Comment") {
            std::string txt; nss >> txt; std::replace(txt.begin(), txt.end(), '_', ' ');
            auto* c = new CommentNode(x, y); c->text = txt; node = c;
        }
        else if (tag == "If") { node = new IfNode(x, y); }
        else if (tag == "Greater") { node = new CompareNode(x, y, 0); }
        else if (tag == "Less") { node = new CompareNode(x, y, 1); }
        else if (tag == "Equal") { node = new CompareNode(x, y, 2); }
        else if (tag == "And") { node = new LogicGateNode(x, y, GateType::And); }
        else if (tag == "Or") { node = new LogicGateNode(x, y, GateType::Or); }
        else if (tag == "Xor") { node = new LogicGateNode(x, y, GateType::Xor); }
        else if (tag == "Not") { node = new NotNode(x, y); }
        else if (tag == "SRLatch") { node = new SRLatchNode(x, y); }
        else if (tag == "Pulse") { node = new PulseNode(x, y); }
        else if (tag == "Timer") { float d = 1.0f; nss >> d; auto* t = new TimerNode(x, y); t->delaySec = d; node = t; }
        else if (tag == "Clock") { float p = 1.0f; nss >> p; auto* ck = new ClockNode(x, y); ck->periodSec = p; node = ck; }
        else if (tag == "Counter") {
            float cnt = 0.0f, st = 1.0f; nss >> cnt >> st;
            auto* cn = new CounterNode(x, y); cn->count = cnt; cn->step = st; node = cn;
        }
        else if (tag == "Add") { node = new MathNode(x, y, MathOp::Add); }
        else if (tag == "Sub") { node = new MathNode(x, y, MathOp::Sub); }
        else if (tag == "Mul") { node = new MathNode(x, y, MathOp::Mul); }
        else if (tag == "Div") { node = new MathNode(x, y, MathOp::Div); }
        else if (tag == "Sin") { node = new TrigNode(x, y, false); }
        else if (tag == "Cos") { node = new TrigNode(x, y, true); }
        else if (tag == "CustomExpr") {
            std::string ex;
            std::getline(nss, ex);
            if (!ex.empty() && ex[0] == ' ') ex.erase(0, 1);
            auto* ce = new CustomExprNode(x, y);
            if (!ex.empty()) ce->expr = ex;
            node = ce;
        }
        else if (tag == "Point") { node = new PointNode(x, y); }
        else if (tag == "Distance") { node = new DistanceNode(x, y); }
        else if (tag == "Circle") { node = new CircleNode(x, y); }
        else if (tag == "Segment") { node = new SegmentNode(x, y); }
        else if (tag == "Vector") { node = new VectorNode(x, y); }
        else if (tag == "Func") {
            std::string f; nss >> f; std::replace(f.begin(), f.end(), '_', ' ');
            auto* fn = new FuncNode(x, y); fn->formula = f; node = fn;
        }
        else if (tag == "Merge") { node = new MergeLayerNode(x, y); }
        else if (tag == "Plotter2D") {
            float r = 10.0f; nss >> r;
            auto* pl = new Plotter2DNode(x, y); pl->range = r; node = pl;
        }
        else if (tag == "Inspector") { node = new InspectorNode(x, y); }
        else if (tag == "WaveGen") { int wt = 0; nss >> wt; auto* wg = new WaveGenNode(x, y); wg->waveType = wt; node = wg; }
        else if (tag == "LineChart") { node = new LineChartNode(x, y); }
        else if (tag == "BarChart") { node = new BarChartNode(x, y); }
        else if (tag == "NoteFreq") { node = new NoteFreqNode(x, y); }
        else if (tag == "Speaker") { int wt = 0; nss >> wt; auto* sp = new SpeakerNode(x, y); sp->waveType = wt; node = sp; }
        else if (tag == "Factorial") { node = new FactorialNode(x, y); }
        else if (tag == "Permute") { node = new PermuteNode(x, y); }
        else if (tag == "Combine") { node = new CombineNode(x, y); }
        else if (tag == "Probability") { node = new ProbabilityNode(x, y); }
        else if (tag == "Random") {
            float mn = 1.0f, mx = 6.0f; int im = 1;
            nss >> mn >> mx >> im;
            auto* rn = new RandomNode(x, y);
            rn->minVal = mn; rn->maxVal = mx; rn->intMode = (im != 0);
            node = rn;
        }
        else if (tag == "Stats") { node = new StatsNode(x, y); }
        else if (tag == "StepSeq8") {
            auto* sq = new StepSeq8Node(x, y);
            for (int k = 0; k < 8; ++k) nss >> sq->steps[k];
            node = sq;
        }
        else if (tag == "Scale") {
            auto* sc = new ScaleNode(x, y);
            nss >> sc->scaleMode >> sc->baseOctave;
            node = sc;
        }
        else if (tag == "ADSR") {
            auto* ad = new ADSRNode(x, y);
            nss >> ad->attack >> ad->decay >> ad->sustain >> ad->release;
            node = ad;
        }
        else if (tag == "GlyphPerc") {
            auto* gp = new GlyphPercNode(x, y);
            nss >> gp->percType >> gp->volume >> gp->baseFreq >> gp->pitchSweep >> gp->decaySec >> gp->waveType;
            node = gp;
        }
        if (node) { node->w = w; node->h = h; node->animAlpha = 1.0f; }
        return node;
    }
    std::string SerializeToString(const NodeList& nodes,
                                  const LinkList& links,
                                  const Camera& cam,
                                  bool onlySelected = false) const {
        std::ostringstream out;
        out << "CAM " << cam.x << " " << cam.y << " " << cam.zoom << "\n";
        std::vector indexMap(nodes.size(), -1);
        std::vector<const BaseNode*> targetNodes;
        for (size_t i = 0; i < nodes.size(); ++i) {
            if (!onlySelected || nodes.at(i)->isSelected) {
                indexMap.at(i) = (int)targetNodes.size();
                targetNodes.push_back(nodes.at(i).get());
            }
        }
        out << "NODES " << targetNodes.size() << "\n";
        for (const BaseNode* n : targetNodes) {
            std::string tag = GetNodeTypeTag(n);
            out << tag << " " << n->x << " " << n->y << " " << n->w << " " << n->h;
            if (const auto* num = dynamic_cast<const NumberInputNode*>(n)) {
                out << " " << num->value;
            } else if (const auto* sl = dynamic_cast<const SliderNode*>(n)) {
                out << " " << sl->value << " " << sl->minVal << " " << sl->maxVal << " " << sl->step;
            } else if (const auto* bl = dynamic_cast<const BoolNode*>(n)) {
                out << " " << (bl->state ? 1 : 0);
            } else if (const auto* btn = dynamic_cast<const ButtonNode*>(n)) {
                out << " " << (btn->latchMode ? 1 : 0) << " " << (btn->isPressed ? 1 : 0);
            } else if (const auto* cm = dynamic_cast<const CommentNode*>(n)) {
                std::string safeTxt = cm->text;
                std::replace(safeTxt.begin(), safeTxt.end(), ' ', '_');
                out << " " << (safeTxt.empty() ? "Note" : safeTxt);
            } else if (const auto* ce = dynamic_cast<const CustomExprNode*>(n)) {
                out << " " << (ce->expr.empty() ? "0" : ce->expr);
            } else if (const auto* tm = dynamic_cast<const TimerNode*>(n)) {
                out << " " << tm->delaySec;
            } else if (const auto* ck = dynamic_cast<const ClockNode*>(n)) {
                out << " " << ck->periodSec;
            } else if (const auto* cnt = dynamic_cast<const CounterNode*>(n)) {
                out << " " << cnt->count << " " << cnt->step;
            } else if (const auto* fn = dynamic_cast<const FuncNode*>(n)) {
                std::string safeF = fn->formula;
                std::replace(safeF.begin(), safeF.end(), ' ', '_');
                out << " " << (safeF.empty() ? "x" : safeF);
            } else if (const auto* pl = dynamic_cast<const Plotter2DNode*>(n)) {
                out << " " << pl->range;
            } else if (const auto* wg = dynamic_cast<const WaveGenNode*>(n)) {
                out << " " << wg->waveType;
            } else if (const auto* sp = dynamic_cast<const SpeakerNode*>(n)) {
                out << " " << sp->waveType;
            } else if (const auto* rn = dynamic_cast<const RandomNode*>(n)) {
                out << " " << rn->minVal << " " << rn->maxVal << " " << (rn->intMode ? 1 : 0);
            } else if (const auto* sq = dynamic_cast<const StepSeq8Node*>(n)) {
                for (int k = 0; k < 8; ++k) out << " " << sq->steps[k];
            } else if (const auto* sc = dynamic_cast<const ScaleNode*>(n)) {
                out << " " << sc->scaleMode << " " << sc->baseOctave;
            } else if (const auto* ad = dynamic_cast<const ADSRNode*>(n)) {
                out << " " << ad->attack << " " << ad->decay << " " << ad->sustain << " " << ad->release;
            } else if (const auto* gp = dynamic_cast<const GlyphPercNode*>(n)) {
                out << " " << gp->percType << " " << gp->volume << " "
                    << gp->baseFreq << " " << gp->pitchSweep << " " << gp->decaySec << " " << gp->waveType;
            }
            out << "\n";
        }
        LinkList targetLinks;
        for (const auto& l : links) {
            if (l.fromNode >= 0 && l.fromNode < (int)indexMap.size() &&
                l.toNode >= 0 && l.toNode < (int)indexMap.size()) {
                int nf = indexMap.at(l.fromNode);
                int nt = indexMap.at(l.toNode);
                if (nf != -1 && nt != -1) {
                    targetLinks.push_back({nf, l.fromPin, nt, l.toPin});
                }
            }
        }
        out << "LINKS " << targetLinks.size() << "\n";
        for (const auto& l : targetLinks) {
            out << l.fromNode << " " << l.fromPin << " " << l.toNode << " " << l.toPin << "\n";
        }
        return out.str();
    }
    bool RestoreFromString(const std::string& data,
                           NodeList& nodes,
                           LinkList& links,
                           Camera* outCam = nullptr) const {
        if (data.empty()) return false;
        std::istringstream in(data);
        NodeList loadedNodes;
        LinkList loadedLinks;
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::istringstream iss(line);
            std::string head;
            iss >> head;
            if (head == "CAM" && outCam) {
                iss >> outCam->x >> outCam->y >> outCam->zoom;
            } else if (head == "NODES") {
                int count = 0;
                iss >> count;
                for (int i = 0; i < count && std::getline(in, line); ++i) {
                    BaseNode* node = ParseNodeLine(line);
                    if (node) loadedNodes.emplace_back(node);
                }
            } else if (head == "LINKS") {
                int count = 0;
                iss >> count;
                for (int i = 0; i < count && std::getline(in, line); ++i) {
                    std::istringstream lss(line);
                    Link l{};
                    lss >> l.fromNode >> l.fromPin >> l.toNode >> l.toPin;
                    if (l.fromNode >= 0 && l.fromNode < (int)loadedNodes.size() &&
                        l.toNode >= 0 && l.toNode < (int)loadedNodes.size()) {
                        loadedLinks.push_back(l);
                    }
                }
            }
        }
        nodes = std::move(loadedNodes);
        links = std::move(loadedLinks);
        return true;
    }
    int PasteFromString(const std::string& data,
                        NodeList& nodes,
                        LinkList& links,
                        float offsetX, float offsetY) const {
        if (data.empty()) return 0;
        std::istringstream in(data);
        int baseIdx = (int)nodes.size();
        int pastedCount = 0;
        for (auto& n : nodes) n->isSelected = false;
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty()) continue;
            std::istringstream iss(line);
            std::string head;
            iss >> head;
            if (head == "NODES") {
                int count = 0;
                iss >> count;
                for (int i = 0; i < count && std::getline(in, line); ++i) {
                    BaseNode* node = ParseNodeLine(line);
                    if (node) {
                        node->x += offsetX;
                        node->y += offsetY;
                        node->isSelected = true;
                        nodes.emplace_back(node);
                        pastedCount++;
                    }
                }
            } else if (head == "LINKS") {
                int count = 0;
                iss >> count;
                for (int i = 0; i < count && std::getline(in, line); ++i) {
                    std::istringstream lss(line);
                    Link l{};
                    lss >> l.fromNode >> l.fromPin >> l.toNode >> l.toPin;
                    l.fromNode += baseIdx;
                    l.toNode += baseIdx;
                    if (l.fromNode >= baseIdx && l.fromNode < (int)nodes.size() &&
                        l.toNode >= baseIdx && l.toNode < (int)nodes.size()) {
                        links.push_back(l);
                    }
                }
            }
        }
        return pastedCount;
    }
    bool SaveToFile(const std::string& name,
                    const NodeList& nodes,
                    const LinkList& links,
                    const Camera& cam) {
        if (name.empty()) return false;
        std::error_code ec;
        fs::create_directories(folder, ec);
        std::ofstream out(folder + "/" + name + ".ccat");
        if (!out.is_open()) return false;
        out << SerializeToString(nodes, links, cam, false);
        activeSaveName = name;
        RefreshList();
        return true;
    }
    bool LoadFromFile(const std::string& name,
                      NodeList& nodes,
                      LinkList& links,
                      Camera& cam) {
        std::ifstream in(folder + "/" + name + ".ccat");
        if (!in.is_open()) return false;
        std::stringstream ss;
        ss << in.rdbuf();
        if (RestoreFromString(ss.str(), nodes, links, &cam)) {
            activeSaveName = name;
            return true;
        }
        return false;
    }
    bool ExportSchemeScreenshot(const NodeList& nodes,
                                const LinkList& links,
                                const Camera& userCam,
                                int winW, int winH,
                                float gridStep,
                                bool isLightTheme,
                                bool isSimPaused,
                                bool anyBreak,
                                const std::string& tabName,
                                int mouseX, int mouseY,
                                int shotMode,
                                std::string& outFileName,
                                const std::string& customName = "",
                                const std::vector<uint32_t>* screenPixels = nullptr) {
        std::error_code ec;
        fs::create_directories(shotFolder, ec);
        const char* prefixes[4] = { "view_ui_", "view_clean_", "full_ui_", "full_clean_" };
        std::string fullPath;
        if (!customName.empty()) {
            outFileName = customName + ".bmp";
            fullPath = shotFolder + "/" + outFileName;
        } else {
            int index = 1;
            while (true) {
                outFileName = std::string(prefixes[shotMode]) + activeSaveName + "_" + std::to_string(index) + ".bmp";
                fullPath = shotFolder + "/" + outFileName;
                if (!fs::exists(fullPath, ec)) break;
                index++;
            }
        }
        if (shotMode == 0 && screenPixels && (int)screenPixels->size() == winW * winH) {
            SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
                const_cast<uint32_t*>(screenPixels->data()), winW, winH, 32, winW * sizeof(uint32_t), SDL_PIXELFORMAT_ARGB8888);
            if (!surf) return false;
            int res = SDL_SaveBMP(surf, fullPath.c_str());
            SDL_FreeSurface(surf);
            RefreshList();
            return (res == 0);
        }
        ThemePalette th = GetTheme(isLightTheme);
        bool isClean = (shotMode == 1 || shotMode == 3);
        bool isFull  = (shotMode == 2 || shotMode == 3);
        int imgW = winW;
        int imgH = winH;
        Camera shotCam = userCam;
        if (isFull && !nodes.empty()) {
            float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
            bool hasAny = false;
            for (const auto& n : nodes) {
                if (n->isDeleting) continue;
                minX = std::min(minX, n->x); minY = std::min(minY, n->y);
                maxX = std::max(maxX, n->x + n->w); maxY = std::max(maxY, n->y + n->h);
                hasAny = true;
            }
            if (hasAny) {
                float padLeft = 48.0f, padRight = 48.0f;
                float padTop = isClean ? 48.0f : 72.0f;
                float padBottom = 56.0f;
                imgW = std::max(320, (int)std::ceil((maxX - minX) + padLeft + padRight));
                imgH = std::max(240, (int)std::ceil((maxY - minY) + padTop + padBottom));
                shotCam.zoom = 1.0f;
                shotCam.x = padLeft - minX;
                shotCam.y = padTop - minY;
            }
        }
        Canvas shotCanvas(imgW, imgH);
        shotCanvas.Clear(th.canvasBg);
        shotCanvas.DrawDotGrid(shotCam.x, shotCam.y, gridStep * shotCam.zoom, th.gridDot);
        int baseThick = std::max(1, (int)std::round(2.0f * shotCam.zoom));
        for (const auto& link : links) {
            float x0, y0, x1, y1;
            nodes.at(link.fromNode)->GetOutputPos(link.fromPin, x0, y0);
            nodes.at(link.toNode)->GetInputPos(link.toPin, x1, y1);
            const auto& srcPin = nodes.at(link.fromNode)->outputs.at(link.fromPin);
            uint32_t wireCol = BaseNode::GetPinColor(srcPin.dataType, isLightTheme);
            if (srcPin.dataType == PinDataType::Bool) {
                bool isHigh = (!srcPin.data.empty() && srcPin.data.front() > 0.5f);
                wireCol = isHigh ? 0xFFD71921 : th.nodeSubText;
            }
            shotCanvas.DrawBezier((float)shotCam.ToScreenX(x0), (float)shotCam.ToScreenY(y0),
                                  (float)shotCam.ToScreenX(x1), (float)shotCam.ToScreenY(y1), wireCol, baseThick);
        }
        int activeCount = 0;
        for (const auto& n : nodes) {
            if (!n->isDeleting) {
                activeCount++;
                n->Draw(shotCanvas, shotCam, false, th, isLightTheme);
            }
        }
        if (isClean) {
            int pad = 24;
            shotCanvas.FillRect(0, 0, imgW, pad, th.canvasBg);
            shotCanvas.FillRect(0, imgH - pad, imgW, pad, th.canvasBg);
            shotCanvas.FillRect(0, 0, pad, imgH, th.canvasBg);
            shotCanvas.FillRect(imgW - pad, 0, pad, imgH, th.canvasBg);
            shotCanvas.DrawRect(pad, pad, imgW - pad * 2, imgH - pad * 2, th.uiBorder);
            std::string wm = "Copycat";
            int tw = shotCanvas.MeasureTextWidth(wm, 1);
            int boxW = tw + 28, boxH = 24;
            int bx = imgW - pad - boxW - 12;
            int by = imgH - pad - boxH - 12;
            shotCanvas.FillRect(bx, by, boxW, boxH, th.uiPanelBg);
            shotCanvas.DrawRect(bx, by, boxW, boxH, th.uiBorder);
            shotCanvas.FillCircle(bx + 11, by + boxH / 2, 3, 0xFFD71921);
            shotCanvas.DrawText(bx + 20, by + 6, wm, th.uiText, 1);
        } else {
            shotCanvas.FillRect(0, 0, imgW, 60, th.uiPanelBg);
            shotCanvas.FillRect(0, 32, imgW, 1, th.uiBorder);
            shotCanvas.FillRect(0, 60, imgW, 1, th.uiBorder);
            shotCanvas.FillCircle(18, 16, 4, 0xFFD71921);
            shotCanvas.DrawText(28, 9, "Copycat", th.uiText, 1);
            shotCanvas.FillRect(112, 6, 1, 20, th.uiBorder);
            const char* topMenus[5] = { "File", "Edit", "View", "Sim", "Help" };
            int menuX[5] = { 120, 184, 248, 312, 368 };
            for (int m = 0; m < 5; ++m) {
                shotCanvas.DrawText(menuX[m] + 10, 9, topMenus[m], th.nodeSubText, 1);
            }
            shotCanvas.FillRect(0, 33, imgW, 27, th.inputBoxBg);
            int tabX = 8, tabW = 164;
            shotCanvas.FillRect(tabX, 35, tabW, 25, th.uiPanelBg);
            shotCanvas.DrawRect(tabX, 35, tabW, 25, th.uiBorder);
            shotCanvas.FillRect(tabX, 35, tabW, 2, 0xFF3B82F6);
            std::string tName = tabName;
            if (tName.size() > 14) tName = tName.substr(0, 14) + "..";
            shotCanvas.DrawText(tabX + 10, 41, tName, th.uiText, 1);
            shotCanvas.DrawText(tabX + tabW - 18, 41, "x", th.nodeSubText, 1);
            DrawIdeStatusBar(shotCanvas, imgW, imgH, tabName, isSimPaused, anyBreak, activeCount, (int)links.size(),
                             shotCam.ToWorldX(mouseX), shotCam.ToWorldY(mouseY), shotCam.zoom, th);
        }
        SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormatFrom(
            shotCanvas.pixels.data(), imgW, imgH, 32, imgW * sizeof(uint32_t), SDL_PIXELFORMAT_ARGB8888);
        if (!surf) return false;
        int res = SDL_SaveBMP(surf, fullPath.c_str());
        SDL_FreeSurface(surf);
        RefreshList();
        return (res == 0);
    }
};