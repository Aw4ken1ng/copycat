#pragma once
#include <SDL.h>
#include <string>
#include <vector>
#include <memory>
#include <cmath>
#include <algorithm>
#include "Canvas.h"
#include "Nodes.h"
#include "SaveSystem.h"

struct PonderSlide {
    std::string stepTitle;
    float duration = 4.0f;
    int visibleNodes = 1;
    int visibleLinks = 0;
    float targetValA = 5.0f;
    float targetValB = 5.0f;
    int focusNodeIdx = 0;
    int calloutOffsetX = 110;
    int calloutOffsetY = -10;
    StringList lines;
};

class PonderOverlay {
public:
    bool isOpen = false;
    std::string nodeTitle;
    NodeList sceneNodes;
    LinkList sceneLinks;
    std::vector<PonderSlide> slides;

    float timer = 0.0f;
    float totalDuration = 16.0f;
    bool isPlaying = true;
    int dynNodeA = -1;
    int dynNodeB = -1;

    // Интерактивность внутри сцены Ponder
    int draggedIdx = -1;
    int interactingIdx = -1;
    int focusedIdx = -1;
    float dragOffX = 0.0f;
    float dragOffY = 0.0f;
    bool userModifiedScene = false;
    int lastSlideIdx = -1;
    int curMouseX = 0;
    int curMouseY = 0;

    void Close() {
        isOpen = false;
        sceneNodes.clear();
        sceneLinks.clear();
        slides.clear();
        draggedIdx = -1;
        interactingIdx = -1;
        focusedIdx = -1;
    }

    int GetCurrentSlideIndex() const {
        if (slides.empty()) return 0;
        float acc = 0.0f;
        for (int i = 0; i < (int)slides.size(); ++i) {
            acc += slides.at(i).duration;
            if (timer < acc) return i;
        }
        return (int)slides.size() - 1;
    }

    void JumpToSlide(int idx) {
        if (slides.empty()) return;
        idx = std::clamp(idx, 0, (int)slides.size() - 1);
        float acc = 0.0f;
        for (int i = 0; i < idx; ++i) acc += slides.at(i).duration;
        timer = acc + 0.01f;
        userModifiedScene = false;
    }

    Camera GetStageCamera(int screenW, int screenH) const {
        int winW = std::min(880, screenW - 80);
        int winH = std::min(500, screenH - 80);
        int winX = (screenW - winW) / 2;
        int winY = (screenH - winH) / 2;
        Camera pCam;
        pCam.x = (float)(winX + 8) + 12.0f;
        pCam.y = (float)(winY + 36) + 12.0f;
        pCam.zoom = 0.92f;
        return pCam;
    }

    static bool IsNearWire(int mx, int my, float x0, float y0, float x1, float y1) {
        float dist = std::max(45.0f, std::abs(x1 - x0) * 0.5f);
        float cx0 = x0 + dist, cy0 = y0;
        float cx1 = x1 - dist, cy1 = y1;
        for (int i = 0; i <= 28; ++i) {
            float t = (float)i / 28.0f;
            float u = 1.0f - t;
            float px = u*u*u*x0 + 3*u*u*t*cx0 + 3*u*t*t*cx1 + t*t*t*x1;
            float py = u*u*u*y0 + 3*u*u*t*cy0 + 3*u*t*t*cy1 + t*t*t*y1;
            if (std::hypot((float)mx - px, (float)my - py) <= 8.0f) return true;
        }
        return false;
    }

    void OpenForNode(const BaseNode* src) {
        if (!src) return;
        Close();
        isOpen = true;
        isPlaying = true;
        timer = 0.0f;
        nodeTitle = src->title;
        dynNodeA = -1;
        dynNodeB = -1;
        userModifiedScene = false;
        lastSlideIdx = -1;

        std::string tag = SaveManager::GetNodeTypeTag(src);

        if (tag == "Greater" || tag == "Less" || tag == "Equal") {
            int mode = (tag == "Greater") ? 0 : (tag == "Less" ? 1 : 2);
            std::string sym = (mode == 0) ? ">" : (mode == 1 ? "<" : "=");
            std::string desc = (mode == 0) ? "Strict greater-than comparator (A > B)."
                               : (mode == 1) ? "Strict less-than comparator (A < B)."
                                             : "Equality comparator (A = B).";

            sceneNodes.emplace_back(new CompareNode(260.0f, 165.0f, mode));
            sceneNodes.emplace_back(new NumberInputNode(30.0f, 125.0f, 5.0f));
            sceneNodes.emplace_back(new NumberInputNode(30.0f, 215.0f, 5.0f));
            sceneNodes.emplace_back(new InspectorNode(520.0f, 165.0f));
            dynNodeA = 1; dynNodeB = 2;

            sceneLinks.push_back({1, 0, 0, 0});
            sceneLinks.push_back({2, 0, 0, 1});
            sceneLinks.push_back({0, 0, 3, 0});

            slides = {
                { "Overview", 4.0f, 1, 0, 5.0f, 5.0f, 0, 115, -15,
                 { desc, "Checks condition between", "left operand A and B." } },
                { "Connections", 4.5f, 4, 3, 5.0f, 5.0f, 0, 40, -115,
                 { "Inputs: 'a' and 'b' (numbers).", "Output: 'res' (boolean 1/0)." } },
                { "In Action", 5.0f, 4, 3, 8.0f, 5.0f, 0, 40, -115,
                 { "Compares numeric values.", "Emits TRUE (1) when A " + sym + " B,", "FALSE (0) otherwise." } },
                { "Applications", 4.5f, 4, 3, 8.0f, 5.0f, 0, 40, -115,
                 { "Ideal for threshold triggers,", "counter limits, and", "conditional branching." } }
            };
        }
        else if (tag == "If") {
            sceneNodes.emplace_back(new IfNode(270.0f, 155.0f));
            auto* b = new BoolNode(30.0f, 105.0f); b->state = false;
            sceneNodes.emplace_back(b);
            sceneNodes.emplace_back(new NumberInputNode(30.0f, 185.0f, 100.0f));
            sceneNodes.emplace_back(new NumberInputNode(30.0f, 265.0f, 0.0f));
            sceneNodes.emplace_back(new InspectorNode(525.0f, 155.0f));
            dynNodeA = 1;

            sceneLinks.push_back({1, 0, 0, 0});
            sceneLinks.push_back({2, 0, 0, 1});
            sceneLinks.push_back({3, 0, 0, 2});
            sceneLinks.push_back({0, 0, 4, 0});

            slides = {
                { "Overview", 4.0f, 1, 0, 0.0f, 0.0f, 0, 115, -15,
                 { "Conditional multiplexer.", "Routes one of two numbers", "based on a boolean signal." } },
                { "Connections", 4.5f, 5, 4, 0.0f, 0.0f, 0, 35, -115,
                 { "cond: Bool control signal.", "true / false: candidate values.", "out: selected number." } },
                { "In Action", 5.0f, 5, 4, 1.0f, 0.0f, 0, 35, -115,
                 { "When cond is TRUE (1),", "passes 'true' branch (100).", "Otherwise passes 'false' (0)." } },
                { "Applications", 4.5f, 5, 4, 1.0f, 0.0f, 0, 35, -115,
                 { "Used for switching frequencies,", "selecting coordinates, or", "clamping signal states." } }
            };
        }
        else if (tag == "And" || tag == "Or" || tag == "Xor" || tag == "Not" || tag == "SRLatch") {
            if (tag == "Not") {
                sceneNodes.emplace_back(new NotNode(270.0f, 165.0f));
                auto* b = new BoolNode(40.0f, 165.0f); b->state = false;
                sceneNodes.emplace_back(b);
                sceneNodes.emplace_back(new InspectorNode(510.0f, 165.0f));
                dynNodeA = 1;
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({0, 0, 2, 0});
            } else if (tag == "SRLatch") {
                sceneNodes.emplace_back(new SRLatchNode(270.0f, 155.0f));
                auto* b1 = new BoolNode(40.0f, 125.0f); b1->state = false;
                auto* b2 = new BoolNode(40.0f, 205.0f); b2->state = false;
                sceneNodes.emplace_back(b1);
                sceneNodes.emplace_back(b2);
                sceneNodes.emplace_back(new InspectorNode(515.0f, 155.0f));
                dynNodeA = 1; dynNodeB = 2;
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({2, 0, 0, 1});
                sceneLinks.push_back({0, 0, 3, 0});
            } else {
                GateType gt = (tag == "And") ? GateType::And : (tag == "Or" ? GateType::Or : GateType::Xor);
                sceneNodes.emplace_back(new LogicGateNode(270.0f, 155.0f, gt));
                auto* b1 = new BoolNode(40.0f, 125.0f); b1->state = true;
                auto* b2 = new BoolNode(40.0f, 205.0f); b2->state = false;
                sceneNodes.emplace_back(b1);
                sceneNodes.emplace_back(b2);
                sceneNodes.emplace_back(new InspectorNode(515.0f, 155.0f));
                dynNodeA = 1; dynNodeB = 2;
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({2, 0, 0, 1});
                sceneLinks.push_back({0, 0, 3, 0});
            }

            std::string gDesc = (tag == "And") ? "Emits 1 only when BOTH A and B are 1."
                                : (tag == "Or")  ? "Emits 1 when AT LEAST ONE input is 1."
                                : (tag == "Xor") ? "Emits 1 when inputs are DIFFERENT."
                                : (tag == "Not") ? "Inverts boolean state (0->1, 1->0)."
                                                 : "1-bit memory cell (Set / Reset).";

            slides = {
                { "Overview", 4.0f, 1, 0, 1.0f, 0.0f, 0, 110, -15,
                 { "Boolean logic gate.", gDesc } },
                { "Connections", 4.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 1.0f, 0.0f, 0, 35, -115,
                 { "Connect Bool signals (0/1)", "to left input tabs.", "Read result on right tab." } },
                { "In Action", 5.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 1.0f, 1.0f, 0, 35, -115,
                 { "Red wires indicate active HIGH (1).", "Output updates instantaneously", "on every simulation tick." } },
                { "Applications", 4.5f, (int)sceneNodes.size(), (int)sceneLinks.size(), 1.0f, 1.0f, 0, 35, -115,
                 { "Build binary adders, safety", "interlocks, and gated clocks." } }
            };
        }
        else if (tag == "Clock" || tag == "Timer" || tag == "Counter" || tag == "Pulse") {
            if (tag == "Clock") {
                sceneNodes.emplace_back(new ClockNode(160.0f, 165.0f));
                sceneNodes.emplace_back(new CounterNode(420.0f, 140.0f));
                sceneLinks.push_back({0, 0, 1, 0});
            } else if (tag == "Counter") {
                sceneNodes.emplace_back(new CounterNode(270.0f, 140.0f));
                    sceneNodes.emplace_back(new ClockNode(40.0f, 130.0f));
                auto* rst = new BoolNode(40.0f, 225.0f); rst->state = false;
                sceneNodes.emplace_back(rst);
                sceneNodes.emplace_back(new InspectorNode(530.0f, 155.0f));
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({2, 0, 0, 2});
                sceneLinks.push_back({0, 0, 3, 0});
            } else if (tag == "Timer") {
                sceneNodes.emplace_back(new TimerNode(260.0f, 155.0f));
                auto* run = new BoolNode(40.0f, 155.0f); run->state = true;
                sceneNodes.emplace_back(run);
                sceneNodes.emplace_back(new InspectorNode(520.0f, 155.0f));
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({0, 0, 2, 0});
            } else {
                sceneNodes.emplace_back(new PulseNode(260.0f, 165.0f));
                sceneNodes.emplace_back(new ClockNode(40.0f, 165.0f));
                sceneNodes.emplace_back(new InspectorNode(500.0f, 165.0f));
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({0, 0, 2, 0});
            }
            std::string tDesc = (tag == "Clock")   ? "Periodic square-wave oscillator."
                                : (tag == "Counter") ? "Counts rising edges (0 -> 1)."
                                : (tag == "Timer")   ? "Delays TRUE signal by N seconds."
                                                     : "Emits single-tick pulse on 0->1.";
            slides = {
                { "Overview", 4.0f, 1, 0, 0.0f, 0.0f, 0, 110, -15,
                 { "Time-domain block.", tDesc } },
                { "Connections", 4.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 0.0f, 0.0f, 0, 35, -115,
                 { "Right-click node -> Settings", "to adjust period, step, or delay." } },
                { "In Action", 5.5f, (int)sceneNodes.size(), (int)sceneLinks.size(), 0.0f, 0.0f, 0, 35, -115,
                 { "Watch the live signal progression.", "Drag nodes or hover wires", "to inspect live values." } },
                { "Applications", 4.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 0.0f, 0.0f, 0, 35, -115,
                 { "Drives sequencers, animations,", "debouncers, and musical rhythms." } }
            };
        }
        else if (tag == "Add" || tag == "Sub" || tag == "Mul" || tag == "Div" || tag == "Sin" || tag == "Cos") {
            if (tag == "Sin" || tag == "Cos") {
                sceneNodes.emplace_back(new TrigNode(270.0f, 165.0f, tag == "Cos"));
                sceneNodes.emplace_back(new NumberInputNode(40.0f, 165.0f, 0.0f));
                sceneNodes.emplace_back(new InspectorNode(500.0f, 165.0f));
                dynNodeA = 1;
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({0, 0, 2, 0});
            } else {
                MathOp op = (tag == "Add") ? MathOp::Add : (tag == "Sub" ? MathOp::Sub : (tag == "Mul" ? MathOp::Mul : MathOp::Div));
                sceneNodes.emplace_back(new MathNode(270.0f, 155.0f, op));
                sceneNodes.emplace_back(new NumberInputNode(40.0f, 125.0f, 6.0f));
                sceneNodes.emplace_back(new NumberInputNode(40.0f, 205.0f, 2.0f));
                sceneNodes.emplace_back(new InspectorNode(500.0f, 155.0f));
                dynNodeA = 1; dynNodeB = 2;
                sceneLinks.push_back({1, 0, 0, 0});
                sceneLinks.push_back({2, 0, 0, 1});
                sceneLinks.push_back({0, 0, 3, 0});
            }
            slides = {
                { "Overview", 4.0f, 1, 0, 6.0f, 2.0f, 0, 105, -15,
                 { "Arithmetic / Math operator.", "Computes real-time floating-point", "results from input pins." } },
                { "Connections", 4.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 6.0f, 2.0f, 0, 35, -115,
                 { "Connect Numbers or Sliders", "to the left input pins." } },
                { "In Action", 5.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 12.0f, 3.0f, 0, 35, -115,
                 { "Try editing the Number boxes", "or dragging blocks around!", "Division by zero safely returns 0." } },
                { "Applications", 4.0f, (int)sceneNodes.size(), (int)sceneLinks.size(), 12.0f, 3.0f, 0, 35, -115,
                 { "Scale slider ranges, compute", "coordinates, or modulate audio." } }
            };
        }
        else if (tag == "Point" || tag == "Distance" || tag == "Circle" || tag == "Segment" ||
                 tag == "Vector" || tag == "Func" || tag == "Merge" || tag == "Plotter2D") {
            auto* ptA = new PointNode(30.0f, 70.0f);
            auto* ptB = new PointNode(30.0f, 205.0f);
            auto* nx = new NumberInputNode(30.0f, 325.0f, 4.0f);
            auto* dist = new DistanceNode(285.0f, 70.0f);
            auto* circ = new CircleNode(285.0f, 205.0f);
            auto* plot = new Plotter2DNode(535.0f, 55.0f);
            plot->range = 6.0f;
            sceneNodes.emplace_back(circ);
            sceneNodes.emplace_back(ptA);
            sceneNodes.emplace_back(ptB);
            sceneNodes.emplace_back(nx);
            sceneNodes.emplace_back(dist);
            sceneNodes.emplace_back(plot);
            dynNodeA = 3;
            sceneLinks.push_back({3, 0, 2, 0});
            sceneLinks.push_back({1, 0, 4, 0});
            sceneLinks.push_back({2, 0, 4, 1});
            sceneLinks.push_back({1, 0, 0, 0});
            sceneLinks.push_back({4, 0, 0, 1});
            sceneLinks.push_back({0, 0, 5, 0});
            slides = {
                { "Overview", 4.0f, 1, 0, 4.0f, 0.0f, 0, 125, -20,
                 { "Parametric 2D Geometry node.", "Constructs analytical shapes", "and outputs a visual Layer." } },
                { "Connections", 4.5f, 6, 6, 4.0f, 0.0f, 4, 120, -10,
                 { "Points feed DistanceTo to", "calculate radius dynamically.", "Layers render in 2D Plotter." } },
                { "In Action", 5.0f, 6, 6, 2.5f, 0.0f, 5, -260, -110,
                 { "Change the Number input (X)", "to resize the circle live", "inside the 2D Plotter." } },
                { "Applications", 4.5f, 6, 6, 5.0f, 0.0f, 5, -260, -110,
                 { "Combine multiple Layers with", "Merge to build complete", "coordinate geometry scenes." } }
            };
        }
        else if (tag == "NoteFreq" || tag == "Speaker") {
            sceneNodes.emplace_back(new SpeakerNode(475.0f, 145.0f));
            sceneNodes.emplace_back(new NumberInputNode(30.0f, 135.0f, 0.0f));
            sceneNodes.emplace_back(new NoteFreqNode(245.0f, 135.0f));
            auto* gate = new BoolNode(245.0f, 265.0f); gate->state = false;
            sceneNodes.emplace_back(gate);
            dynNodeA = 1; dynNodeB = 3;
            sceneLinks.push_back({1, 0, 2, 0});
            sceneLinks.push_back({2, 0, 0, 0});
            sceneLinks.push_back({3, 0, 0, 1});
            slides = {
                { "Overview", 4.0f, 1, 0, 0.0f, 0.0f, 0, -250, -20,
                 { "Real-time SDL Audio synthesizer.", "Generates Sine, Square, Triangle,", "or Saw waves at 44.1 kHz." } },
                { "Connections", 4.5f, 4, 3, 0.0f, 0.0f, 2, 15, -135,
                 { "Note -> Freq converts semitones", "(0 = C4, 9 = A4) into Hz.", "gate (Bool) enables sound." } },
                { "In Action", 5.0f, 4, 3, 9.0f, 1.0f, 0, -255, -145,
                 { "When gate is TRUE, Speaker", "renders the live waveform", "and outputs polyphonic audio." } },
                { "Applications", 4.5f, 4, 3, 12.0f, 1.0f, 0, -255, -145,
                 { "Try clicking T/F Bool or", "changing the note number", "to test frequencies live!" } }
            };
        }
        else {
            sceneNodes.emplace_back(new SliderNode(40.0f, 165.0f, 5.0f));
            sceneNodes.emplace_back(new InspectorNode(390.0f, 140.0f));
            dynNodeA = 0;
            sceneLinks.push_back({0, 0, 1, 0});
            slides = {
                { "Overview", 4.0f, 1, 0, 5.0f, 0.0f, 0, 155, -15,
                 { "Interactive source / display node.", "Generates or visualizes data", "across the node graph." } },
                { "Connections", 4.0f, 2, 1, 5.0f, 0.0f, 1, -180, -115,
                 { "Drag from right output tab", "to any compatible input tab." } },
                { "In Action", 5.0f, 2, 1, 16.0f, 0.0f, 0, 155, -15,
                 { "Drag the slider thumb directly", "inside this window to test", "real-time value updates!" } },
                { "Applications", 4.0f, 2, 1, 16.0f, 0.0f, 1, -180, -115,
                 { "Use Line/Bar Charts in 'On Change'", "mode to log discrete steps." } }
            };
        }
        for (auto& n : sceneNodes) n->animAlpha = 0.0f;
        totalDuration = 0.0f;
        for (const auto& s : slides) totalDuration += s.duration;
    }
    void Update(float dt) {
        if (!isOpen || slides.empty()) return;
        if (isPlaying) {
            timer += dt;
            if (timer >= totalDuration) {
                timer = totalDuration;
                isPlaying = false;
            }
        }
        int sIdx = GetCurrentSlideIndex();
        if (sIdx != lastSlideIdx) {
            userModifiedScene = false;
            lastSlideIdx = sIdx;
        }
        const auto& sl = slides.at(sIdx);
        if (!userModifiedScene) {
            if (dynNodeA >= 0 && dynNodeA < (int)sceneNodes.size()) {
                BaseNode* nA = sceneNodes.at(dynNodeA).get();
                if (auto* num = dynamic_cast<NumberInputNode*>(nA)) { if (!num->isEditing) num->value = sl.targetValA; }
                else if (auto* slN = dynamic_cast<SliderNode*>(nA)) { if (!slN->isDragging) slN->value = sl.targetValA; }
                else if (auto* bl = dynamic_cast<BoolNode*>(nA)) bl->state = (sl.targetValA > 0.5f);
            }
            if (dynNodeB >= 0 && dynNodeB < (int)sceneNodes.size()) {
                BaseNode* nB = sceneNodes.at(dynNodeB).get();
                if (auto* num = dynamic_cast<NumberInputNode*>(nB)) { if (!num->isEditing) num->value = sl.targetValB; }
                else if (auto* bl = dynamic_cast<BoolNode*>(nB)) bl->state = (sl.targetValB > 0.5f);
            }
        }
        int activeN = std::min(sl.visibleNodes, (int)sceneNodes.size());
        int activeL = std::min(sl.visibleLinks, (int)sceneLinks.size());
        for (int i = 0; i < (int)sceneNodes.size(); ++i) {
            if (i < activeN) {
                sceneNodes.at(i)->animAlpha = std::min(1.0f, sceneNodes.at(i)->animAlpha + dt * 5.0f);
            } else {
                sceneNodes.at(i)->animAlpha = std::max(0.0f, sceneNodes.at(i)->animAlpha - dt * 6.0f);
            }
        }
        for (int i = 0; i < activeN; ++i) {
            for (auto& inP : sceneNodes.at(i)->inputs) inP.data.clear();
        }
        for (int i = 0; i < activeL; ++i) {
            const auto& l = sceneLinks.at(i);
            if (l.fromNode < activeN && l.toNode < activeN) {
                sceneNodes.at(l.toNode)->inputs.at(l.toPin).data = sceneNodes.at(l.fromNode)->outputs.at(l.fromPin).data;
            }
        }
        for (int i = 0; i < activeN; ++i) {
            if (auto* sp = dynamic_cast<SpeakerNode*>(sceneNodes.at(i).get())) {
                sp->curFreq = sp->inputs.at(0).data.empty() ? 440.0f : sp->inputs.at(0).data.front();
                bool gate = (!sp->inputs.at(1).data.empty() && sp->inputs.at(1).data.front() > 0.5f);
                sp->isPlaying = gate;
                sp->animPhase = timer * 8.0f;
            } else {
                sceneNodes.at(i)->Process(timer);
            }
        }
    }
    void HandleMouseMove(int mx, int my, int screenW, int screenH) {
        curMouseX = mx;
        curMouseY = my;
        if (!isOpen) return;
        Camera pCam = GetStageCamera(screenW, screenH);
        float wx = pCam.ToWorldX(mx);
        float wy = pCam.ToWorldY(my);
        if (interactingIdx >= 0 && interactingIdx < (int)sceneNodes.size()) {
            sceneNodes.at(interactingIdx)->OnMouseDrag(wx - sceneNodes.at(interactingIdx)->x,
                                                       wy - sceneNodes.at(interactingIdx)->y);
        }
        if (draggedIdx >= 0 && draggedIdx < (int)sceneNodes.size()) {
            int winW = std::min(880, screenW - 80);
            int winH = std::min(500, screenH - 80);
            float maxWX = (winW - 32) / pCam.zoom - sceneNodes.at(draggedIdx)->w;
            float maxWY = (winH - 102) / pCam.zoom - sceneNodes.at(draggedIdx)->h;
            sceneNodes.at(draggedIdx)->x = std::clamp(wx - dragOffX, 4.0f, std::max(10.0f, maxWX));
            sceneNodes.at(draggedIdx)->y = std::clamp(wy - dragOffY, 4.0f, std::max(10.0f, maxWY));
        }
    }
    void HandleMouseUp() {
        if (interactingIdx >= 0 && interactingIdx < (int)sceneNodes.size()) {
            sceneNodes.at(interactingIdx)->OnMouseUp();
        }
        interactingIdx = -1;
        draggedIdx = -1;
    }
    void HandleTextInput(char ch) {
        if (isOpen && focusedIdx >= 0 && focusedIdx < (int)sceneNodes.size()) {
            sceneNodes.at(focusedIdx)->OnTextInput(ch);
            userModifiedScene = true;
        }
    }
    bool HandleKeyDown(SDL_Keycode key) {
        if (!isOpen) return false;
        if (focusedIdx >= 0 && focusedIdx < (int)sceneNodes.size()) {
            if (key == SDLK_BACKSPACE) {
                sceneNodes.at(focusedIdx)->OnBackspace();
                return true;
            } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_ESCAPE) {
                sceneNodes.at(focusedIdx)->OnFocusLost();
                focusedIdx = -1;
                return true;
            }
            return true;
        }
        if (key == SDLK_ESCAPE) Close();
        else if (key == SDLK_SPACE) isPlaying = !isPlaying;
        else if (key == SDLK_LEFT)  { JumpToSlide(GetCurrentSlideIndex() - 1); isPlaying = true; }
        else if (key == SDLK_RIGHT) { JumpToSlide(GetCurrentSlideIndex() + 1); isPlaying = true; }
        return true;
    }
    bool HandleMouseDown(int mx, int my, int screenW, int screenH) {
        if (!isOpen) return false;
        if (focusedIdx >= 0 && focusedIdx < (int)sceneNodes.size()) {
            sceneNodes.at(focusedIdx)->OnFocusLost();
            focusedIdx = -1;
        }
        int winW = std::min(880, screenW - 80);
        int winH = std::min(500, screenH - 80);
        int winX = (screenW - winW) / 2;
        int winY = (screenH - winH) / 2;
        if (mx < winX || mx > winX + winW || my < winY || my > winY + winH) {
            Close();
            return true;
        }
        if (mx >= winX + winW - 34 && mx <= winX + winW - 8 && my >= winY + 6 && my <= winY + 30) {
            Close();
            return true;
        }
        int sIdx = GetCurrentSlideIndex();
        int barY = winY + winH - 42;
        if (mx >= winX + 14 && mx <= winX + 42 && my >= barY + 12 && my <= barY + 36) {
            if (!isPlaying && timer >= totalDuration - 0.05f) timer = 0.0f;
            isPlaying = !isPlaying;
            return true;
        }
        if (mx >= winX + 46 && mx <= winX + 72 && my >= barY + 12 && my <= barY + 36) {
            timer = 0.0f;
            isPlaying = true;
            userModifiedScene = false;
            return true;
        }
        int midX = winX + winW / 2;
        if (mx >= midX - 135 && mx <= midX - 105 && my >= barY + 12 && my <= barY + 36) {
            JumpToSlide(sIdx - 1);
            isPlaying = true;
            return true;
        }
        if (mx >= midX + 105 && mx <= midX + 135 && my >= barY + 12 && my <= barY + 36) {
            JumpToSlide(sIdx + 1);
            isPlaying = true;
            return true;
        }
        int trackX = winX + 16;
        int trackW = winW - 32;
        if (mx >= trackX && mx <= trackX + trackW && my >= barY - 2 && my <= barY + 10) {
            float t = std::clamp((float)(mx - trackX) / trackW, 0.0f, 1.0f);
            timer = t * totalDuration;
            userModifiedScene = false;
            return true;
        }
        // Проверяем клик по нодам сцены для взаимодействия и перетаскивания
        Camera pCam = GetStageCamera(screenW, screenH);
        float wx = pCam.ToWorldX(mx);
        float wy = pCam.ToWorldY(my);
        int activeN = std::min(slides.at(sIdx).visibleNodes, (int)sceneNodes.size());
        for (int i = activeN - 1; i >= 0; --i) {
            auto& n = sceneNodes.at(i);
            if (n->animAlpha < 0.5f) continue;
            if (wx >= n->x && wx <= n->x + n->w && wy >= n->y && wy <= n->y + n->h) {
                if (n->OnMouseDown(wx - n->x, wy - n->y)) {
                    interactingIdx = i;
                    focusedIdx = i;
                    userModifiedScene = true;
                } else {
                    draggedIdx = i;
                    dragOffX = wx - n->x;
                    dragOffY = wy - n->y;
                }
                return true;
            }
        }
        return true;
    }
    void Draw(Canvas& c, int screenW, int screenH, bool isLightTheme) const {
        if (!isOpen || slides.empty()) return;
        for (size_t i = 0; i < c.pixels.size(); ++i) {
            uint32_t p = c.pixels.at(i);
            int r = ((p >> 16) & 0xFF) >> 1;
            int g = ((p >> 8) & 0xFF) >> 1;
            int b = (p & 0xFF) >> 1;
            c.pixels.at(i) = 0xFF000000 | (r << 16) | (g << 8) | b;
        }
        ThemePalette th = GetTheme(isLightTheme);
        int winW = std::min(880, screenW - 80);
        int winH = std::min(500, screenH - 80);
        int winX = (screenW - winW) / 2;
        int winY = (screenH - winH) / 2;
        c.FillRect(winX + 6, winY + 6, winW, winH, 0xFF050507);
        c.FillRect(winX, winY, winW, winH, th.canvasBg);
        c.FillRect(winX, winY, winW, 32, th.nodeHeader);
        c.FillCircle(winX + 16, winY + 16, 4, 0xFFFBBF24);
        c.DrawText(winX + 28, winY + 10, "Ponder: " + nodeTitle, 0xFFFFFFFF, 1);
        c.DrawText(winX + winW - 24, winY + 10, "X", 0xFF94A3B8, 1);
        int stageX = winX + 8;
        int stageY = winY + 36;
        int stageW = winW - 16;
        int stageH = winH - 86;
        c.FillRect(stageX, stageY, stageW, stageH, isLightTheme ? 0xFFEAE9E4 : 0xFF0E1014);
        c.DrawDotGrid((float)stageX, (float)stageY, 24.0f, th.gridDot);
        c.DrawRect(stageX, stageY, stageW, stageH, th.nodeBorder);
        int sIdx = GetCurrentSlideIndex();
        const auto& sl = slides.at(sIdx);
        Camera pCam = GetStageCamera(screenW, screenH);
        int activeN = std::min(sl.visibleNodes, (int)sceneNodes.size());
        int activeL = std::min(sl.visibleLinks, (int)sceneLinks.size());
        int hoveredLink = -1;
        for (int i = 0; i < activeL; ++i) {
            const auto& l = sceneLinks.at(i);
            if (l.fromNode >= activeN || l.toNode >= activeN) continue;
            if (sceneNodes.at(l.fromNode)->animAlpha < 0.35f || sceneNodes.at(l.toNode)->animAlpha < 0.35f) continue;
            float x0, y0, x1, y1;
            sceneNodes.at(l.fromNode)->GetOutputPos(l.fromPin, x0, y0);
            sceneNodes.at(l.toNode)->GetInputPos(l.toPin, x1, y1);
            float sx0 = (float)pCam.ToScreenX(x0), sy0 = (float)pCam.ToScreenY(y0);
            float sx1 = (float)pCam.ToScreenX(x1), sy1 = (float)pCam.ToScreenY(y1);
            if (IsNearWire(curMouseX, curMouseY, sx0, sy0, sx1, sy1)) hoveredLink = i;
            const auto& srcPin = sceneNodes.at(l.fromNode)->outputs.at(l.fromPin);
            uint32_t wCol = BaseNode::GetPinColor(srcPin.dataType, isLightTheme);
            if (srcPin.dataType == PinDataType::Bool) {
                bool hi = (!srcPin.data.empty() && srcPin.data.front() > 0.5f);
                wCol = hi ? 0xFFD71921 : th.nodeSubText;
            }
            c.DrawBezier(sx0, sy0, sx1, sy1, (hoveredLink == i) ? 0xFF3B82F6 : wCol, (hoveredLink == i) ? 3 : 2);
        }
        for (int i = 0; i < (int)sceneNodes.size(); ++i) {
            if (sceneNodes.at(i)->animAlpha <= 0.01f) continue;
            bool isFocused = (i == sl.focusNodeIdx) || (i == draggedIdx);
            sceneNodes.at(i)->Draw(c, pCam, isFocused, th, isLightTheme);
        }
        // Карточка-выноска с указателем на фокусируемый блок
        if (sl.focusNodeIdx >= 0 && sl.focusNodeIdx < activeN && !sl.lines.empty()) {
            float slideStart = 0.0f;
            for (int i = 0; i < sIdx; ++i) slideStart += slides.at(i).duration;
            float slideElapsed = std::max(0.0f, timer - slideStart);
            float calloutAnim = std::clamp(slideElapsed / 0.25f, 0.0f, 1.0f);
            int slideOffsetY = (int)((1.0f - calloutAnim) * 10.0f);
            const auto& fn = sceneNodes.at(sl.focusNodeIdx);
            int targetX = pCam.ToScreenX(fn->x + fn->w * 0.5f);
            int targetY = pCam.ToScreenY(fn->y + fn->h * 0.5f);
            int maxLineW = 0;
            for (const auto& ln : sl.lines) maxLineW = std::max(maxLineW, c.MeasureTextWidth(ln, 1));
            int boxW = maxLineW + 24;
            int boxH = (int)sl.lines.size() * 18 + 16;
            int boxX = std::clamp(targetX + sl.calloutOffsetX, stageX + 12, stageX + stageW - boxW - 12);
            int boxY = std::clamp(targetY + sl.calloutOffsetY + slideOffsetY, stageY + 12, stageY + stageH - boxH - 12);
            int anchorX = (boxX > targetX) ? boxX : (boxX + boxW);
            int anchorY = boxY + boxH / 2;
            c.DrawLine(targetX, targetY, anchorX, anchorY, 0xFFFBBF24, 2);
            c.FillCircle(targetX, targetY, 4, 0xFFFBBF24);
            c.FillRect(boxX + 4, boxY + 4, boxW, boxH, 0xFF050507);
            c.FillRect(boxX, boxY, boxW, boxH, 0xFF181A20);
            c.DrawRect(boxX, boxY, boxW, boxH, 0xFFFBBF24);
            for (int k = 0; k < (int)sl.lines.size(); ++k) {
                c.DrawText(boxX + 12, boxY + 9 + k * 18, sl.lines.at(k), 0xFFFFFFFF, 1);
            }
        }
        // Всплывающая подсказка значения при наведении на провод внутри Ponder
        if (hoveredLink != -1 && draggedIdx == -1) {
            const auto& l = sceneLinks.at(hoveredLink);
            const auto& outData = sceneNodes.at(l.fromNode)->outputs.at(l.fromPin).data;
            std::string tip = outData.empty() ? "0" : FormatNum(outData.front());
            int tw = c.MeasureTextWidth(tip, 1) + 16;
            c.FillRect(curMouseX + 12, curMouseY - 24, tw, 22, th.uiPanelBg);
            c.DrawRect(curMouseX + 12, curMouseY - 24, tw, 22, th.uiBorder);
            c.DrawText(curMouseX + 20, curMouseY - 19, tip, th.uiText, 1);
        }
        int barY = winY + winH - 42;
        int trackX = winX + 16;
        int trackW = winW - 32;
        c.FillRect(trackX, barY + 2, trackW, 4, th.nodeBorder);
        float prog = (totalDuration > 0.0f) ? std::clamp(timer / totalDuration, 0.0f, 1.0f) : 0.0f;
        c.FillRect(trackX, barY + 2, (int)(trackW * prog), 4, 0xFFFBBF24);
        float acc = 0.0f;
        for (int i = 0; i < (int)slides.size(); ++i) {
            int tickX = trackX + (int)((acc / totalDuration) * trackW);
            c.FillRect(tickX, barY - 1, 2, 10, 0xFFFFFFFF);
            acc += slides.at(i).duration;
        }
        c.DrawText(winX + 22, barY + 18, isPlaying ? "II" : ">", th.uiText, 1);
        c.DrawText(winX + 52, barY + 18, "<<", th.uiText, 1);
        std::string navTxt = "<  " + std::to_string(sIdx + 1) + "/" + std::to_string((int)slides.size()) +
                             ": " + sl.stepTitle + "  >";
        int navW = c.MeasureTextWidth(navTxt, 1);
        c.DrawText(winX + (winW - navW) / 2, barY + 18, navTxt, th.uiText, 1);
        c.DrawRect(winX, winY, winW, winH, th.uiBorder);
    }
};