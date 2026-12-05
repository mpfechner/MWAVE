/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The panel: the long top (4000 x 960 units) - or, compact, in three rows: the top band up to FILTER 1, then the
 * LFOs, SOURCES, EFFECTS and FILTER 2, then the envelopes and OUTPUT (2690 x 1425). The metal, the fields printed into it, the print, the
 * knobs' scales, the faders' slots, the LCD's window and the ribbon's channel are one picture (made again only when the
 * window grows or the finish changes; under a section zoom the section is made again on its own, sharp); the knobs,
 * faders, keys, LEDs and the LCD are drawn as they change. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>

using namespace dr_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
constexpr float LS = 21.0f;                      /* the print under the knobs (bold): ~10 px at 1080p */
constexpr float KB = 112.0f, KM = 60.0f, KS = 46.0f, KD = 52.0f;   /* the knobs: big, middle, small, the display's */
/* the blocks (the long top): a top band (the name, OSC 1, OSC 2, the display, FILTER 1, FILTER 2, OUTPUT) and a
   bottom band (the LFOs, SOURCES, the envelopes' faders, EFFECTS) */
constexpr float Y0 = 30.0f, Y1 = 930.0f;
constexpr float X_BRAND = 30, X_OSC1 = 425, X_OSC2 = 930, X_DISP = 1435, X_F1 = 2210, X_F2 = 2655, X_OUT = 3100;
constexpr float X_LFO = 30, X_SRC = 845, X_ENV = 1410, X_FX = 3015;
/* compact (three rows): row 1 the top band up to FILTER 1; row 2 the LFOs, SOURCES, EFFECTS and FILTER 2 under FILTER 1;
   row 3 the envelopes and OUTPUT */
const juce::Point<float> C_F2(X_F1 - X_F2, 460.0f), C_FX(1410.0f - X_FX, 0.0f), C_ENV(30.0f - X_ENV, 460.0f), C_OUT(1635.0f - X_OUT, 920.0f);
juce::Image *coatImg[2][2] = { { nullptr, nullptr }, { nullptr, nullptr } };   /* [compact][finish] */
float coatScale[2][2] = { { 0, 0 }, { 0, 0 } };
const Colour FIELD_LIGHT(0xffa8573c), FIELD_DARK(0xff9a6a3e), SLAB_LIGHT(0xff27282c), SLAB_DARK(0xff111214);   /* (terracotta; ochre on graphite) */
} // namespace

void dr_ui::releasePanelImages()
{
    for (auto &a : coatImg) for (auto *&p : a) { delete p; p = nullptr; }
    for (auto &a : coatScale) for (auto &s : a) s = 0;
}

/* ten years, an hour a week: how much each knob and key was used (the rest: a little) */
static float usageOf(const juce::String &what)
{
    static const std::pair<const char *, float> U[] = {
        { "freq", 1.0f }, { "volume", 0.85f }, { "resonance", 0.8f }, { "semitone", 0.7f }, { "env 2 amount", 0.55f }, { "attack", 0.5f },
        { "decay 1", 0.5f }, { "release 1", 0.45f }, { "sustain", 0.4f }, { "rate", 0.5f }, { "amount", 0.45f }, { "cents", 0.45f },
        { "pulse width", 0.35f }, { "osc 1", 0.35f }, { "osc 2", 0.35f }, { "tempo", 0.4f }, { "f1 low pass", 0.3f }, { "f2 low pass", 0.4f },
        { "time", 0.35f }, { "level", 0.3f }, { "detune", 0.3f }, { "noise", 0.2f }, { "ring mod", 0.25f }, { "feedback", 0.2f },
        { "key track", 0.12f }, { "fine", 0.08f }, { "delay", 0.08f }, { "dynamics", 0.06f }, { "d2 level", 0.1f }, { "r2 level", 0.06f },
        { "pan", 0.05f }, { "spread", 0.08f }, { "tune", 0.04f }, { "pwm", 0.15f }, { "osc 2 fm", 0.3f }, { "env 1 amount", 0.25f },
        { "sub 1", 0.2f }, { "sub 2", 0.1f }, { "soft", 0.45f },
        /* keys */
        { "saw", 0.6f }, { "sqr", 0.45f }, { "tri", 0.25f }, { "sine", 0.2f }, { "sync", 0.3f }, { "global", 0.4f }, { "matrix", 0.35f },
        { "dec", 0.8f }, { "inc", 0.9f }, { "store", 0.25f }, { "compare", 0.15f }, { "arp", 0.45f }, { "hold", 0.2f }, { "view", 0.3f },
        { "fx on", 0.2f }, { "reverb", 0.4f }, { "delay fx", 0.35f }, { "chorus", 0.3f }, { "loop", 0.15f }, { "f2 input", 0.3f },
    };
    for (auto &u : U) if (what.equalsIgnoreCase(u.first)) return u.second;
    return 0.1f;
}

PanelView::PanelView(Shell &s) : lcd(s), shell(s)
{
    setSize((int)W, (int)H);
    build();
    tag = juce::ImageCache::getFromMemory(BinaryData::swtdr34mztag_png, BinaryData::swtdr34mztag_pngSize);
}
PanelView::~PanelView()
{
    abortUpgrade.store(true);
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
}

Colour PanelView::ink(int k) const
{
    const bool dark = finish == 1;
    switch (k) {
    case 0: return dark ? Colour(0xffe9e3d4) : Colour(0xff3a2a22);
    case 3: return Colour(0xffe4e0d4);
    default: return dark ? Colour(0xffe6e1d3) : Colour(0xfff1ebdc);
    }
}

void PanelView::place(juce::Component *c, juce::Rectangle<int> r)
{
    placed.push_back({ c, { r, r.translated((int)std::lround(off.x), (int)std::lround(off.y)) } });
    c->setBounds(r);
}

Knob *PanelView::knob(std::function<int()> t, const juce::String &label, float x, float y, float d, bool centreDot, int ink, float labelDy)
{
    auto *k = new Knob(shell, std::move(t), label, d);
    owned.emplace_back(k); addAndMakeVisible(k); controls.push_back(k);
    int size = (int)(d + 34);
    place(k, { (int)std::lround(x - (float)size * 0.5f), (int)std::lround(y - (float)size * 0.5f), size, size });
    k->wear = usageOf(label);
    k->big = d >= KB - 1.0f;
    k->reseed((juce::uint32)label.hashCode() * 2654435761u ^ (juce::uint32)(x * 73.0f) * 19349663u ^ (juce::uint32)(y * 31.0f));
    dots.push_back({ { { x, y }, c2(x, y) }, d * 0.5f + 11.0f, centreDot, ink });
    wearAt.push_back({ { { x, y }, c2(x, y) }, k->wear, d * 0.5f });
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 30.0f + labelDy, label, LS, ink, 1, true, d + 56.0f);
    return k;
}

Button *PanelView::button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                          std::function<float()> lit, int ink, int labelPos)
{
    auto *b = new Button(name);
    owned.emplace_back(b); addAndMakeVisible(b); buttons.push_back(b);
    place(b, { (int)std::lround(x - 50), (int)std::lround(y - 50), 100, 100 });
    b->onPress = std::move(press);
    b->lit = std::move(lit);
    b->wear = usageOf(name);
    b->seed ^= (juce::uint32)(x * 97.0f) * 2246822519u;
    wearAt.push_back({ { { x, y }, c2(x, y) }, b->wear, 18.0f });
    if (label.isNotEmpty()) {
        /* 0: under it, 1: to its right (past the LED), 2: to its left, 3: over it */
        if (labelPos == 0) text(x, y + 44.0f, label, LS - 2.0f, ink, 1, true, 96.0f);
        else if (labelPos == 1) text(x + 52.0f, y + 7.0f, label, LS - 2.0f, ink, 0);
        else if (labelPos == 2) text(x - 26.0f, y + 7.0f, label, LS - 2.0f, ink, 2);
        else text(x, y - 40.0f, label, LS - 2.0f, ink, 1, true, 96.0f);
    }
    return b;
}

LedList *PanelView::leds(std::function<int()> p, juce::StringArray names, float x, float y, bool across, float step, int ink)
{
    auto *l = new LedList(shell, std::move(p), std::move(names), across, step);
    l->ink = this->ink(ink);
    owned.emplace_back(l); addAndMakeVisible(l); controls.push_back(l);
    float w = across ? step * (float)l->names.size() : 110.0f, h = across ? 48.0f : step * (float)l->names.size();
    place(l, { (int)std::lround(x), (int)std::lround(y), (int)std::lround(w), (int)std::lround(h) });
    return l;
}

/* a name in a small rounded frame; zoomable: a click on it shows its section (area) large */
void PanelView::tab(float cx, float cy, const juce::String &s, int ink, bool zoomable, juce::Rectangle<float> area)
{
    auto f = Fonts::get().heading(24.0f);
    float w = juce::GlyphArrangement::getStringWidth(f, s) + 30.0f, h = 36.0f;
    juce::Rectangle<float> r(cx - w * 0.5f, cy - h * 0.5f, w, h);
    tabs.push_back({ { r, r + off }, s, ink });
    if (zoomable) {
        auto t = szoom::tabFor(s, f, r.getX() + 15.0f, r.getY() + 6.0f, 26.0f);
        sections.push_back({ { area, area + off }, { t, t + off }, s });
    }
}

std::vector<szoom::Section> PanelView::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &x : sections) v.push_back({ x.r.at(compact), x.title.at(compact) });
    return v;
}

juce::Rectangle<float> PanelView::sectionArea(const juce::String &name) const
{
    for (auto &x : sections) if (x.name.equalsIgnoreCase(name)) return x.r.at(compact);
    return {};
}

void PanelView::setLayout(bool k)
{
    compact = k;
    for (auto &p : placed) p.c->setBounds(p.r.at(k));
    setSize((int)width(), (int)height());
    face = {};
    faceScale = 0;
    repaint();
}

void PanelView::setFinish(int f)
{
    finish = juce::jlimit(0, 1, f);
    for (auto *c : controls) if (auto *l = dynamic_cast<LedList *>(c)) {
        /* (an LED list's names: the ink of where it sits) */
        l->ink = ink(l->getProperties()["ink"].isVoid() ? 1 : (int)l->getProperties()["ink"]);
        l->repaint();
    }
    face = {};
    faceScale = 0;
    repaint();
}

std::vector<PanelView::Box> PanelView::boxes() const
{
    std::vector<Box> v;
    auto &F = Fonts::get();
    for (auto &t : texts) {
        auto font = F.print(t.size);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        if (t.room > 0 && w > t.room) w = t.room;
        auto at = t.at.at(compact);
        float x = t.just == 1 ? at.x - w * 0.5f : t.just == 2 ? at.x - w : at.x;
        v.push_back({ { x, at.y - t.size * 0.78f, w, t.size * 0.95f }, t.s, 0 });
    }
    for (auto &p : placed) {
        auto r = p.r.at(compact).toFloat();
        if (auto *k = dynamic_cast<Knob *>(p.c)) v.push_back({ juce::Rectangle<float>(k->diameter, k->diameter).withCentre(r.getCentre()), "knob " + k->label, 1 });
        else if (dynamic_cast<Button *>(p.c)) v.push_back({ juce::Rectangle<float>(34, 34).withCentre(r.getCentre()), "key " + dynamic_cast<Button *>(p.c)->name, 1 });
    }
    return v;
}

/* ----------------------------------------------------------------------------------- layout --- */
PFader *PanelView::fader(std::function<int()> t, const juce::String &label, float x, float y, float h, float labelDy)
{
    auto *f = new PFader(shell, std::move(t), label);
    owned.emplace_back(f); addAndMakeVisible(f); controls.push_back(f);
    place(f, { (int)std::lround(x - 27.0f), (int)std::lround(y - 16.0f), 54, (int)std::lround(h + 32.0f) });
    auto s = juce::Rectangle<float>(x - 2.5f, y, 5.0f, h).expanded(4.0f, 8.0f);
    faderSlots.push_back({ s, s + off });
    if (label.isNotEmpty()) text(x, y + h + 40.0f + labelDy, label, LS - 2.0f, 1, 1, true, 92.0f);
    return f;
}

void PanelView::title(float x, float y, const juce::String &s, int ink, float lineTo, juce::Rectangle<float> zoomArea)
{
    auto f = Fonts::get().heading(26.0f);
    float w = juce::GlyphArrangement::getStringWidth(f, s);
    juce::Rectangle<float> r(x, y - 26.0f, w, 32.0f);
    tabs.push_back({ { r, r + off }, s, ink });
    if (lineTo > x + w + 20.0f) line(x + w + 14.0f, y - 8.0f, lineTo, y - 8.0f, 1.4f, ink);
    if (!zoomArea.isEmpty()) {
        auto tb = szoom::tabFor(s, f, x, y - 26.0f * 0.82f, 26.0f * 1.05f);
        sections.push_back({ { zoomArea, zoomArea + off }, { tb, tb + off }, s });
    }
}

void PanelView::build()
{
    auto &S = shell;
    auto &P = S.proc;
    auto fixed = [](int p) { return std::function<int()>([p] { return p; }); };
    auto onoff = [&P](int p) { return [&P, p] { return P.value(p) > 0.5f ? 1.0f : 0.0f; }; };
    auto toggle = [&S, &P](int p) {
        return [&S, &P, p] {
            auto *par = P.param(p);
            par->beginChangeGesture(); P.setValue(p, P.value(p) > 0.5f ? 0.0f : 1.0f); par->endChangeGesture();
            S.touched(p);
        };
    };
    auto cycle = [&S, &P](int p) {
        return [&S, &P, p] {
            auto *par = P.param(p);
            int n = (int)dr_param_max(p) + 1, v = ((int)std::lround(P.value(p)) + 1) % n;
            par->beginChangeGesture(); P.setValue(p, (float)v); par->endChangeGesture();
            S.touched(p);
        };
    };
    auto isPage = [&S](Page pg) { return [&S, pg] { return S.page == pg ? 1.0f : 0.0f; }; };
    auto withParam = [](Button *b, int p) { b->param = [p] { return p; }; return b; };
    auto ledsInk = [this](LedList *l, int k) { l->getProperties().set("ink", k); l->ink = ink(k); return l; };
    const float T0 = Y0, T1 = 475.0f, B0 = 490.0f, B1 = Y1;     /* the two bands */

    /* ================================================================ top band: the name, the plugin's keys, MASTER */
    off = {};
    {
        const float x = X_BRAND;
        brandR = { { x + 10, T0 + 6, 360, 130 }, { x + 10, T0 + 6, 360, 130 } };
        const char *nm[5] = { "phone", "faders", "compact", "graphite", "blue lcd" };
        for (int k = 0; k < 5; k++) {
            float bx = x + 40 + 70.0f * (float)k, by = T0 + 190;
            Button *b;
            if (k == 0) { b = button("phone", bx, by, nm[k], {}, [&S] { return S.proc.remote.isEnabled() ? 1.0f : 0.0f; }, 0); b->onPress = [&S, b] { S.proc.remote.showPanel(*b); }; }
            else if (k == 1) b = button("faders", bx, by, nm[k], [&S] { S.setPalette(true); }, [] { return 0.0f; }, 0);
            else if (k == 2) b = button("view", bx, by, nm[k], [&S] { S.setLayout(!S.panel.isCompact()); }, [&S] { return S.panel.isCompact() ? 1.0f : 0.0f; }, 0);
            else if (k == 3) b = button("finish", bx, by, nm[k], [&S] { S.setFinish(S.finish() ? 0 : 1); }, [&S] { return S.finish() ? 1.0f : 0.0f; }, 0);
            else b = button("lcd", bx, by, nm[k], [&S, &P] { S.setLcd(P.uiLcd.load() ? 0 : 1); }, [&P] { return P.uiLcd.load() ? 1.0f : 0.0f; }, 0);
            b->ledAt = { 0, -27 };
        }
        title(x + 14, T0 + 300, "MASTER", 0, x + 370, { x, T0 + 262, 380, T1 - T0 - 262 });
        knob(fixed(P_VOLUME), "volume", x + 110, T0 + 375, 70, false, 0);
        knob(fixed(P_TUNE), "tune", x + 290, T0 + 375, KM, true, 0);
    }

    /* ================================================================ OSC 1, OSC 2: side by side */
    for (int o = 0; o < 2; o++) {
        const float x = o ? X_OSC2 : X_OSC1, w = 490, y = T0;
        field({ x, y, w, T1 - T0 }, 20.0f);
        title(x + 24, y + 48, o ? "OSC 2" : "OSC 1", 1, x + w - 24, { x, y, w, T1 - T0 });
        const int base = o ? P_O2_SQR : P_O1_SQR;
        const char *wn[4] = { "sqr", "saw", "tri", "sine" };
        for (int k = 0; k < 4; k++)
            withParam(button(wn[k], x + 52 + 66.0f * (float)k, y + 112, wn[k], toggle(base + k), onoff(base + k), 1, 0), base + k)->ledAt = { 0, -26 };
        knob(fixed(base + 6), "semitone", x + 392, y + 150, KB, true, 1);
        knob(fixed(base + 7), "cents", x + 66, y + 268, KM, true, 1);
        knob(fixed(base + 8), "fine", x + 178, y + 268, KM, true, 1);
        knob(fixed(base + 4), "pulse width", x + 292, y + 268, KM, false, 1);
        knob(fixed(base + 5), "pwm", x + 66, y + 380, KS, false, 1, -6.0f);
        if (o == 0) {
            knob(fixed(P_O1_FM), "osc 2 fm", x + 178, y + 380, KS, false, 1, -6.0f);
            withParam(button("sync", x + 290, y + 372, "", cycle(P_SYNC), [] { return 0.0f; }, 1), P_SYNC)->ledAt = {};
            text(x + 290, y + 418, "sync", LS - 2.0f, 1);
            auto *sl = ledsInk(leds(fixed(P_SYNC), { "hard", "soft" }, x + 330, y + 352, true, 62.0f, 1), 1);
            sl->map = [](float i) { return (int)i + 1; };
        } else {
            knob(fixed(P_O2_ENV1), "env 1 amount", x + 178, y + 380, KS, true, 1, -6.0f);
            ledsInk(leds(fixed(P_ENV1_DEST), { "osc 1", "osc 2", "both" }, x + 262, y + 352, true, 70.0f, 1), 1);
        }
    }

    /* ================================================================ the display, its eight knobs, the programs */
    {
        const float x = X_DISP, w = 760, y = T0;
        sections.push_back({ { { x, y, w, T1 - T0 }, { x, y, w, T1 - T0 } }, { { x + w * 0.5f - 60, y + 2, 120, 22 }, { x + w * 0.5f - 60, y + 2, 120, 22 } }, "DISPLAY" });
        const juce::Rectangle<float> win(x + 40, y + 20, w - 80, 210);
        lcdWin = { win, win + off };
        addAndMakeVisible(lcd);
        place(&lcd, win.reduced(14.0f, 12.0f).toNearestInt());
        const float cw = (win.getWidth() - 28.0f) / 8.0f;
        for (int k = 0; k < 8; k++) {
            float kx = win.getX() + 14.0f + cw * ((float)k + 0.5f), ky = y + 315;
            text(kx, win.getBottom() + 25.0f, juce::String(k + 1), LS - 2.0f, 0);
            auto *sk = knob([&S, k] { return S.softParam(k); }, "", kx, ky, KD, false, 0);
            sk->wear = 0.35f;
            softKnobs.push_back(sk);
        }
        const float by = y + 412;
        button("global", x + 70, by, "global", [&S] { S.openPage(PG_GLOBAL); }, isPage(PG_GLOBAL), 0)->ledAt = { 0, -27 };
        button("matrix", x + 175, by, "matrix", [&S] { S.openPage(S.page == PG_MSRC ? PG_MDST : S.page == PG_MDST ? PG_MAMT : PG_MSRC); },
               [&S] { return S.page >= PG_MSRC && S.page <= PG_MAMT ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        button("dec", x + 330, by, "prog -", [&S] { S.stepPatch(-1); }, [] { return 0.0f; }, 0)->ledAt = {};
        button("inc", x + 430, by, "prog +", [&S] { S.stepPatch(1); }, [] { return 0.0f; }, 0)->ledAt = {};
        button("compare", x + 585, by, "compare", [&S, &P] { P.toggleCompare(); S.lastTouched = -1; }, [&P] { return P.comparing ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        auto *st = button("store", x + 690, by, "store", [&S] { S.startWrite(); }, [] { return 0.0f; }, 0);
        st->red = true; st->ledAt = {};
    }

    /* ================================================================ FILTER 1, FILTER 2: side by side (compact: FILTER 2 under FILTER 1) */
    for (int f = 0; f < 2; f++) {
        off = f ? C_F2 : juce::Point<float>();
        const float x = f ? X_F2 : X_F1, w = 430, y = T0;
        field({ x, y, w, T1 - T0 }, 20.0f);
        title(x + 24, y + 48, f ? "FILTER 2  24 dB" : "FILTER 1  12 dB", 1, x + w - 24, { x, y, w, T1 - T0 });
        const int b = f ? P_F2_FREQ : P_F1_FREQ;
        knob(fixed(b), "freq", x + 145, y + 180, KB, false, 1);
        knob(fixed(b + 1), "resonance", x + 335, y + 130, KM, false, 1);
        knob(fixed(b + 2), "env 2 amount", x + 335, y + 285, KM, true, 1);
        knob(fixed(b + 3), "key track", x + 80, y + 380, KS, false, 1, -6.0f);
        if (f == 0) withParam(button("bypass", x + 205, y + 380, "bypass", toggle(P_F_BYPASS), onoff(P_F_BYPASS), 1, 0), P_F_BYPASS)->ledAt = { 0, -27 };
        else {
            withParam(button("f2 feed", x + 205, y + 380, "", cycle(P_F2_INPUT), [] { return 0.0f; }, 1), P_F2_INPUT)->ledAt = {};
            text(x + 205, y + 426, "feed", LS - 2.0f, 1);
            ledsInk(leds(fixed(P_F2_INPUT), { "mix", "notch", "bp" }, x + 250, y + 355, true, 58.0f, 1), 1);
        }
    }

    /* ================================================================ OUTPUT: the filters' outputs, the voice */
    off = C_OUT;
    {
        const float x = X_OUT, w = 880, y = T0;
        field({ x, y, w, T1 - T0 }, 20.0f);
        title(x + 24, y + 48, "OUTPUT", 1, x + w - 24, { x, y, w, T1 - T0 });
        knob(fixed(P_PF_F1LP), "f1 low", x + 75, y + 150, KM, false, 1);
        knob(fixed(P_PF_F1HP), "f1 high", x + 195, y + 150, KM, false, 1);
        knob(fixed(P_PF_F1BP), "f1 band", x + 315, y + 150, KM, false, 1);
        withParam(button("bp invert", x + 400, y + 150, "invert", toggle(P_BP_INVERT), onoff(P_BP_INVERT), 1, 0), P_BP_INVERT)->ledAt = { 0, -27 };
        knob(fixed(P_PF_F2LP), "f2 low", x + 490, y + 150, KM, false, 1);
        knob(fixed(P_PF_PRE), "direct", x + 610, y + 150, KM, false, 1);
        ledsInk(leds(fixed(P_PF_SRC), { "sine 1", "sine 2", "ring", "mix" }, x + 660, y + 92, false, 28.0f, 1), 1);
        title(x + 24, y + 290, "VOICE", 1, x + 540);
        knob(fixed(P_PAN), "pan", x + 100, y + 365, KM, true, 1, -4.0f);
        knob(fixed(P_SPREAD), "spread", x + 230, y + 365, KM, false, 1, -4.0f);
        knob(fixed(P_LEVEL), "level", x + 380, y + 355, 80, false, 1, -8.0f);
    }

    /* ================================================================ bottom band: LFOs (compact: the second row) */
    off = {};
    {
        const float x = X_LFO, w = 800, y = B0;
        field({ x, y, w, B1 - B0 }, 20.0f);
        const Page pg[4] = { PG_LFO1, PG_LFO2, PG_LFO3, PG_SH };
        const int rate[4] = { P_L1_RATE, P_L2_RATE, P_L3_RATE, P_SH_RATE }, amt[4] = { P_L1_AMT, P_L2_AMT, P_L3_AMT, P_SH_AMT };
        const char *nm[4] = { "LFO 1", "LFO 2", "LFO 3", "S & H" };
        for (int k = 0; k < 4; k++) {
            const float cx = x + 200.0f * (float)k;
            title(cx + 24, y + 48, nm[k], 1, cx + 186, k == 0 ? juce::Rectangle<float>(x, y, w, B1 - B0) : juce::Rectangle<float>());
            knob(fixed(rate[k]), "rate", cx + 62, y + 160, KM, false, 1);
            knob(fixed(amt[k]), "amount", cx + 152, y + 160, KS, true, 1);
            button("view", cx + 105, y + 320, "view", [&S, p = pg[k]] { S.openPage(p); },
                   [&S, &P, p = pg[k], k] {
                       if (S.page == p) return 1.0f;
                       float v = P.lfoShown[k].load();
                       return v > 0.0f ? 0.12f + 0.2f * v : 0.0f;
                   }, 1, 0)->ledAt = { 0, -27 };
        }
    }

    /* ================================================================ SOURCES: what goes into the filters */
    {
        const float x = X_SRC, w = 550, y = B0;
        field({ x, y, w, B1 - B0 }, 20.0f);
        title(x + 24, y + 48, "SOURCES", 1, x + w - 24, { x, y, w, B1 - B0 });
        knob(fixed(P_MX_O1), "osc 1", x + 70, y + 160, KM, false, 1);
        knob(fixed(P_MX_SUB1), "sub 1", x + 180, y + 160, KS, false, 1);
        knob(fixed(P_MX_RING), "ring mod", x + 290, y + 160, KM, false, 1);
        knob(fixed(P_MX_NOISE), "noise", x + 400, y + 160, KM, false, 1);
        ledsInk(leds(fixed(P_NOISE_COLOR), { "white", "pink", "red" }, x + 445, y + 92, false, 28.0f, 1), 1);
        knob(fixed(P_MX_O2), "osc 2", x + 70, y + 330, KM, false, 1, -4.0f);
        knob(fixed(P_MX_SUB2), "sub 2", x + 180, y + 330, KS, false, 1, -4.0f);
        knob(fixed(P_FEEDBACK), "feedback", x + 290, y + 330, KM, false, 1, -4.0f);
    }

    /* ================================================================ EFFECTS, the ribbon, the keyboard, the clock (compact: beside SOURCES) */
    off = C_FX;
    {
        const float x = X_FX, w = 785, y = B0;
        field({ x, y, w, B1 - B0 }, 20.0f);
        title(x + 24, y + 48, "EFFECTS", 1, x + 640, { x, y, w, B1 - B0 });
        const char *fx[6] = { "on/off", "dist", "phaser", "chorus", "delay", "reverb" };
        const Page fp[6] = { PG_GLOBAL, PG_DIST, PG_PHASER, PG_CHORUS, PG_DELAY, PG_REVERB };
        const int mixp[6] = { P_FX_ON, P_DST_MIX, P_PH_MIX, P_CH_MIX, P_DL_MIX, P_RV_MIX };
        for (int k = 0; k < 6; k++) {
            float bx = x + 55 + 95.0f * (float)k;
            Button *b;
            if (k == 0) b = withParam(button("fx on", bx, y + 112, fx[k], toggle(P_FX_ON), onoff(P_FX_ON), 1), P_FX_ON);
            else {   /* the LED: that effect is on (its MIX up, the effects on); the key held down: its page is open */
                b = button(k == 4 ? "delay fx" : fx[k], bx, y + 112, fx[k], [&S, p = fp[k]] { S.openPage(p); },
                           [&P, m = mixp[k]] { return P.value(m) > 0.001f && P.value(P_FX_ON) > 0.5f ? 1.0f : 0.0f; }, 1);
                b->latched = [&S, p = fp[k]] { return S.page == p; };
            }
            b->ledAt = { 0, -27 };
        }
        const juce::Rectangle<float> rib(x + 30, y + 214, 520, 60);
        ribbonR = { rib, rib + off };
        auto *rb = new Ribbon(S, P_RIBBON);
        owned.emplace_back(rb); addAndMakeVisible(rb); controls.push_back(rb);
        place(rb, rib.expanded(0, 6).toNearestInt());
        text(rib.getX() + 4, rib.getY() - 14, "ribbon", LS - 2.0f, 1, 0);
        button("hold", x + 600, y + 244, "hold", [rb] { rb->hold = !rb->hold; if (!rb->hold) rb->setValue(0.0f); }, [rb] { return rb->hold ? 1.0f : 0.0f; }, 1)->ledAt = { 0, -27 };
        /* the keyboard: poly / mono / unison, the unison's detune, portamento */
        text(x + 24, y + 318, "keys", LS - 2.0f, 1, 0);
        withParam(button("kbd", x + 48, y + 360, "", cycle(P_KBD_MODE), [] { return 0.0f; }, 1), P_KBD_MODE)->ledAt = {};
        ledsInk(leds(fixed(P_KBD_MODE), { "poly", "mono", "unison" }, x + 80, y + 336, true, 72.0f, 1), 1);
        knob(fixed(P_UNI_DETUNE), "detune", x + 340, y + 362, KS, false, 1, -8.0f);
        knob(fixed(P_PORTA_TIME), "glide", x + 445, y + 362, KS, false, 1, -8.0f);
        withParam(button("porta", x + 540, y + 362, "glide on", toggle(P_PORTA_ON), onoff(P_PORTA_ON), 1, 0), P_PORTA_ON)->ledAt = { 0, -27 };
        withParam(button("legato", x + 620, y + 362, "legato", cycle(P_PORTA_MODE), [&P] { return P.value(P_PORTA_MODE) > 0.5f ? 1.0f : 0.0f; }, 1, 0), P_PORTA_MODE)->ledAt = { 0, -27 };
        /* the clock and the arpeggiator */
        title(x + 664, y + 48, "CLOCK", 1, x + w - 16);
        knob(fixed(P_ARP_TEMPO), "tempo", x + 725, y + 145, 64, false, 1);
        withParam(button("arp", x + 690, y + 262, "arp", toggle(P_ARP_ON), onoff(P_ARP_ON), 1, 0), P_ARP_ON)->ledAt = { 0, -27 };
        button("view", x + 755, y + 262, "view", [&S] { S.openPage(PG_ARP); }, isPage(PG_ARP), 1, 0)->ledAt = { 0, -27 };
        withParam(button("hold", x + 690, y + 362, "hold", toggle(P_ARP_HOLD), onoff(P_ARP_HOLD), 1, 0), P_ARP_HOLD)->ledAt = { 0, -27 };
        withParam(button("sync", x + 755, y + 362, "host", toggle(P_ARP_SYNC), onoff(P_ARP_SYNC), 1, 0), P_ARP_SYNC)->ledAt = { 0, -27 };
        plaque = { { 3890, 890 }, { 2595, 1385 } };
    }

    /* ================================================================ ENV 1, 2, 3: fader banks (compact: the third row, OUTPUT beside them) */
    off = C_ENV;
    {
        const float x0 = X_ENV, y = B0, bw = 520;
        const char *nm[3] = { "ENV 1  PITCH", "ENV 2  FILTER", "ENV 3  AMP" };
        const char *fn[9] = { "delay", "attack", "decay 1", "d2 level", "decay 2", "sustain", "release 1", "r2 level", "release 2" };
        for (int e = 0; e < 3; e++) {
            const float x = x0 + (bw + 15.0f) * (float)e;
            const int b = P_E1_DELAY + DR_ENVP * e;
            field({ x, y, bw, B1 - B0 }, 20.0f);
            title(x + 24, y + 48, nm[e], 1, x + bw - 24, { x, y, bw, B1 - B0 });
            for (int k = 0; k < 9; k++)
                fader(fixed(b + k), fn[k], x + 38 + 46.0f * (float)k, y + 92, 216, (k & 1) ? 30.0f : 0.0f);
            withParam(button("loop", x + 480, y + 140, "loop", toggle(b + 9), onoff(b + 9), 1, 0), b + 9)->ledAt = { 0, -27 };
            auto *dk = knob(fixed(b + 10), "", x + 480, y + 290, 40, false, 1);
            dk->label = "dynamics";
            text(x + 480, y + 340, "dyn", LS - 2.0f, 1);
        }
    }
    off = {};
}

/* --------------------------------------------------------------------------------- the face --- */
juce::Image PanelView::makeCoat(bool k, int fin, float s, const std::atomic<bool> *abort, juce::Rectangle<float> part) const
{
    std::vector<juce::Rectangle<float>> wear;
    for (auto &wa : wearAt)
        if (wa.w > 0.4f) wear.push_back(juce::Rectangle<float>(wa.r * 2.0f, wa.r * 2.0f).withCentre(wa.c.at(k)));
    /* fingerprints where hands go (never on a knob): by the filters, the volume, the display's knobs, the ribbon */
    std::vector<dr_art::Print> prints;
    auto pr = [&](float x, float y, float sz, float a, juce::uint32 sd) {
        juce::Point<float> p(x, y);
        if (k) p += y < 480.0f ? (x >= X_OUT - 10.0f ? C_OUT : x >= X_F2 - 10.0f ? C_F2 : juce::Point<float>())
                                : x >= X_ENV - 10.0f && x < X_FX - 5.0f ? C_ENV : x >= X_FX - 5.0f ? C_FX : juce::Point<float>();
        prints.push_back({ p, sz, a, sd });
    };
    pr(2205, 300, 8.5f, 0.4f, 11); pr(1418, 700, 8.0f, -0.3f, 12); pr(200, 250, 8.0f, 1.2f, 13);
    pr(1800, 482, 8.5f, 0.1f, 14); pr(3008, 760, 9.0f, 0.8f, 15); pr(3960, 900, 8.0f, -0.6f, 16);
    pr(838, 600, 8.5f, 0.3f, 17); pr(3095, 120, 8.0f, 0.9f, 18);
    std::vector<dr_art::Zone> zones;
    const Colour fc = fin ? FIELD_DARK : FIELD_LIGHT, sc = fin ? SLAB_DARK : SLAB_LIGHT;
    for (auto &f : fields) zones.push_back({ f.r.at(k), f.radius, f.slab ? sc : fc, f.blend, f.group });
    int w = (int)(k ? WC : W), h = (int)(k ? HC : H);
    return dr_art::coat(w, h, s, fin, 0xD60u, dr_art::LAMP, wear, prints, zones, abort, part);
}

void PanelView::composeFace(float s)
{
    faceScale = s;
    faceCompact = compact;
    faceFinish = finish;
    face = juce::Image(juce::Image::ARGB, (int)std::lround(width() * s), (int)std::lround(height() * s), true);
    juce::Graphics fg(face);
    fg.addTransform(juce::AffineTransform::scale(s));
    paintFace(fg, *coatImg[compact ? 1 : 0][finish], { 0, 0, width(), height() });
}

void PanelView::renderFaceNow(float s)
{
    int k = compact ? 1 : 0;
    auto *&img = coatImg[k][finish];
    if (img == nullptr || coatScale[k][finish] < s - 0.01f) { delete img; img = new juce::Image(makeCoat(compact, finish, s, nullptr)); coatScale[k][finish] = s; }
    composeFace(s);
}

void PanelView::startUpgrade(float s)
{
    if (upgrader.joinable()) upgrader.join();
    delete upgraded.exchange(nullptr);
    upgrading = true;
    upgradedScale = s; upgradedCompact = compact; upgradedFinish = finish;
    bool k = compact; int f = finish;
    upgrader = std::thread([this, s, k, f] {
        auto *im = new juce::Image(makeCoat(k, f, s, &abortUpgrade));
        if (abortUpgrade.load() || !im->isValid()) { delete im; return; }
        delete upgraded.exchange(im);
    });
}

void PanelView::takeUpgrade()
{
    auto *im = upgraded.exchange(nullptr);
    if (im == nullptr) return;
    if (upgrader.joinable()) upgrader.join();
    const int i = upgradedCompact ? 1 : 0, f = upgradedFinish;
    const float s = upgradedScale;
    if (s > coatScale[i][f]) { delete coatImg[i][f]; coatImg[i][f] = new juce::Image(*im); coatScale[i][f] = s; }
    delete im;
    upgrading = false;
    if (compact == upgradedCompact && finish == f) composeFace(coatScale[i][f]);
    repaint();
}

void PanelView::paintFace(juce::Graphics &g, const juce::Image &coat, juce::Rectangle<float> coatArea)
{
    auto &F = Fonts::get();
    const bool k = compact, dark = finish == 1;
    const float Wd = width(), Hd = height();
    g.fillAll(Colour(0xff0a0a0b));
    juce::Path shape;
    shape.addRoundedRectangle(2.0f, 2.0f, Wd - 4.0f, Hd - 6.0f, 9.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(shape);
        g.drawImage(coat, coatArea, juce::RectanglePlacement::stretchToFit);
    }
    /* the panel's edge: a chamfer catching the light along the top, dark under */
    g.setColour(dark ? Colour(0x40fffff0) : Colour(0x80fffff8)); g.drawLine(12, 3.4f, Wd - 12, 3.4f, 1.3f);
    g.setColour(Colour(0x90000000)); g.strokePath(shape, juce::PathStrokeType(1.6f));
    g.setColour(Colour(0x45000000)); g.drawLine(12, Hd - 5.0f, Wd - 12, Hd - 5.0f, 2.0f);
    /* the fields' edges: the ink's own fine edge, a hair lighter on the side toward the lamp */
    /* (drawn in the coat; nothing to add here) */
    /* the LCD's window: a recess, its bezel */
    {
        auto r = lcdWin.at(k);
        dr_art::recess(g, r, 6.0f, 6.0f);
        juce::ColourGradient bz(Colour(0xff1a1b1e), r.getX(), r.getY(), Colour(0xff050506), r.getX(), r.getBottom(), false);
        g.setGradientFill(bz); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Colour(0x40ffffff)); g.drawRoundedRectangle(r.expanded(1.2f), 7.0f, 0.9f);
    }
    for (auto &l : lines) { g.setColour(ink(l.ink).withAlpha(0.75f)); g.drawLine(l.l.at(k), l.w); }
    /* the knobs' scales: eleven dots (a bigger one at the middle of a bipolar knob) */
    for (auto &d : dots)
        for (int q = 0; q <= 10; q++) {
            auto c = d.c.at(k);
            float a = (-0.75f + 0.15f * (float)q) * PI;
            float x = c.x + std::sin(a) * d.r, y = c.y - std::cos(a) * d.r;
            float rr = (d.centre && q == 5) ? 3.4f : (q == 0 || q == 10) ? 2.8f : 2.1f;
            g.setColour(ink(d.ink).withAlpha(0.85f)); g.fillEllipse(x - rr, y - rr, rr * 2, rr * 2);
        }
    /* the sections' names: a heading, the line after it is drawn with the lines */
    for (auto &tb : tabs) {
        auto r = tb.r.at(k);
        g.setFont(F.heading(26.0f));
        g.setColour(ink(tb.ink));
        g.drawSingleLineText(tb.s, (int)std::lround(r.getX()), (int)std::lround(r.getBottom() - 6.0f));
    }
    /* the faders' slots: a dark cut in the field, ticks beside it */
    for (auto &fs : faderSlots) {
        auto r = fs.at(k);
        dr_art::recess(g, r, r.getWidth() * 0.5f, 3.0f);
        g.setColour(Colour(0xff0b0b0c)); g.fillRoundedRectangle(r.reduced(1.5f), r.getWidth() * 0.4f);
        const float x0 = r.getRight() + 5.0f, top = r.getY() + 8.0f, len = r.getHeight() - 16.0f;
        g.setColour(ink(1).withAlpha(0.55f));
        for (int q = 0; q <= 10; q++) {
            float y = top + len * (float)q / 10.0f;
            g.drawLine(x0, y, x0 + (q % 5 == 0 ? 9.0f : 5.0f), y, q % 5 == 0 ? 1.6f : 1.1f);
        }
    }
    /* the print */
    for (auto &t : texts) {
        auto font = t.bold ? F.print(t.size) : F.text(t.size);
        auto at = t.at.at(k);
        float w = juce::GlyphArrangement::getStringWidth(font, t.s);
        if (t.room > 0.0f && w > t.room) { font = font.withHorizontalScale(juce::jmax(0.72f, t.room / w)); w = juce::GlyphArrangement::getStringWidth(font, t.s); }
        float x = t.just == 1 ? at.x - w * 0.5f : t.just == 2 ? at.x - w : at.x;
        g.setFont(font);
        g.setColour(ink(t.ink));
        g.drawSingleLineText(t.s, (int)std::lround(x), (int)std::lround(at.y));
    }
    /* the ribbon's channel (the strip itself is drawn as it is played) */
    {
        auto r = ribbonR.at(k);
        dr_art::recess(g, r.expanded(8.0f, 6.0f), 12.0f, 4.0f);
    }
    /* the name: OASE, spaced wide, a small sun and a wave line under it, what it is */
    {
        auto r = brandR.at(k);
        const float x0 = r.getX() + 8.0f, by = r.getY() + 70.0f;
        auto bf = F.heading(76.0f).withExtraKerningFactor(0.3f);
        float bw = juce::GlyphArrangement::getStringWidth(bf, "OASE");
        g.setColour(ink(0));
        g.setFont(bf);
        g.drawSingleLineText("OASE", (int)std::lround(x0), (int)std::lround(by + 4.0f));
        /* the sun over the water: a ring at the name's end, the water a gentle wave under it */
        const float sx = x0 + bw + 34.0f, sy = by - 26.0f;
        g.drawEllipse(sx - 15.0f, sy - 15.0f, 30.0f, 30.0f, 3.0f);
        g.fillEllipse(sx - 6.0f, sy - 6.0f, 12.0f, 12.0f);
        juce::Path wv;
        const float wy = by + 20.0f, wx1 = sx + 22.0f;
        wv.startNewSubPath(x0, wy);
        for (float xx = x0; xx <= wx1; xx += 4.0f) wv.lineTo(xx, wy + 3.2f * std::sin((xx - x0) * 0.09f));
        g.strokePath(wv, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        auto sf = F.print(17.0f).withExtraKerningFactor(0.2f);
        g.setFont(sf);
        g.drawSingleLineText("POLYPHONIC SYNTHESIZER", (int)std::lround(x0), (int)std::lround(by + 50.0f));
    }
    /* the maker's tag, bottom right */
    if (tag.isValid()) {
        float pw = 150.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre(plaque.at(k));
        dr_art::recess(g, r.expanded(3), 3.0f, 3.0f);
        g.setColour(Colour(0xff050506)); g.fillRoundedRectangle(r.expanded(3), 3.0f);
        g.drawImage(tag, r);
        g.setColour(Colour(0x16ffffff)); g.fillRect(r.withHeight(r.getHeight() * 0.3f));
    }
    /* use, honestly: a few scratches through the finish, a chipped corner, screws at the ends */
    dr_art::scratch(g, { 520, Hd - 20 }, 0.05f, 30, 0.1f, 0.4f, 0x51u);
    dr_art::scratch(g, { k ? 1600.0f : 3420.0f, k ? Hd - 40.0f : 18.0f }, -0.15f, 22, -0.2f, 0.35f, 0x52u);
    dr_art::scratch(g, { 1220, 948 > Hd ? Hd - 30 : 935 }, 0.4f, 18, 0.2f, 0.3f, 0x53u);
    dr_art::chip(g, { Wd - 46, Hd - 40, 42, 34 }, 3, 0xC41u);
    for (float sx : { 14.0f, Wd - 14.0f })
        for (float sy : { 18.0f, Hd - 22.0f }) dr_art::screw(g, { sx, sy }, 6.5f, (juce::uint32)(sx * 7 + sy), !dark ? false : true);
}

void PanelView::paint(juce::Graphics &g)
{
    const float density = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float full = sharp.fullCapped(density, width(), height(), 24.0f);
    const float need = juce::jlimit(0.5f, 2.5f, std::ceil(full * 4.0f) / 4.0f);
    const int k = compact ? 1 : 0;
    if (!face.isValid() || faceCompact != compact || faceFinish != finish) {
        float s0 = juce::jmin(need, 0.75f);
        auto *&img = coatImg[k][finish];
        if (img == nullptr || coatScale[k][finish] < s0 - 0.01f) { delete img; img = new juce::Image(makeCoat(compact, finish, s0, nullptr)); coatScale[k][finish] = s0; }
        composeFace(coatScale[k][finish]);
    }
    if (need > faceScale + 0.01f && !upgrading && !sharp.moving) {
        if (coatScale[k][finish] >= need - 0.01f) composeFace(coatScale[k][finish]);
        else startUpgrade(need);
    }
    g.drawImage(face, juce::Rectangle<float>(0, 0, width(), height()), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, density, faceScale, [this](juce::Graphics &zg, float zd) {
        auto part = sharp.r.expanded(4.0f).getIntersection({ 0, 0, width(), height() });
        auto coat = makeCoat(compact, finish, juce::jmin(zd, 3.5f), nullptr, part);
        paintFace(zg, coat, part);
    });
}

void PanelView::tick()
{
    takeUpgrade();
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *b : buttons) b->refresh();
    lcd.refresh();
}
