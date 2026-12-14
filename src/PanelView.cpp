/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The panel: the long top (4000 x 960 units) - or, in two rows, FILTERS, OUTPUT, the envelopes and the VOICE
 * MIX under the left half (2240 x 1890). The metal, the fields printed into it, the print, the knobs' scales, the
 * LCD's window and the ribbon's channel are one picture (made again only when the window grows or the finish changes;
 * under a section zoom the section is made again on its own, sharp); the knobs, keys, LEDs and the LCD are drawn as
 * they change. Our own artwork: the fields flow into each other through a soft waist where two belong together
 * (OSC 1 and OSC 2, FILTER 1 and FILTER 2), the names sit in small rounded frames, the brand rides on two dunes. */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>
#include <algorithm>

using namespace dr_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
constexpr float LS = 27.0f;                      /* the print under the knobs (bold): ~16 px at 1080p - readable at a glance */
constexpr float KB = 112.0f, KM = 60.0f, KS = 46.0f, KD = 52.0f;   /* the knobs: big, middle, small, the display's */
/* the blocks (the long top) */
constexpr float Y0 = 30.0f, Y1 = 930.0f;
constexpr float X_CTRL = 30, X_LFO = 445, X_OSC = 690, X_PRE = 1305, X_MID = 1540, X_FILT = 2215, X_POST = 2660, X_ENV = 2885, X_VOICE = 3790;
/* the two rows: the right half moves under the left */
const juce::Point<float> ROW2(0.0f, 0.0f);      /* (one format: everything where it is built) */
/* the second row: the envelopes in a grid of two, VOICE in the fourth place, the brand at the right; the ribbon along
   the bottom, long */
constexpr float Y2 = 945.0f, RH = 290.0f, X_C2 = 950.0f, Y_RIB = 1570.0f;
juce::Image *coatImg[2][2] = { { nullptr, nullptr }, { nullptr, nullptr } };   /* [compact][finish] */
float coatScale[2][2] = { { 0, 0 }, { 0, 0 } };
/* the fields: the SWTD cyan, printed into the metal */
const Colour SLAB_LIGHT(0xff27282c), SLAB_DARK(0xff111214);
/* the fields' neon: [tint][finish] - NEON CYAN or NEON ORANGE (the ORANGE key), on light or dark metal */
const Colour FIELD[2][2] = { { Colour(0xff00f2ff), Colour(0xff00dcec) }, { Colour(0xffff6a00), Colour(0xffff5c00) } };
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
    case 0: return dark ? Colour(0xffd2cec4) : Colour(0xff1f2230);
    case 1: return Colour(0xff0b1a1d);               /* (on the cyan fields: dark) */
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
    if (label.isNotEmpty()) text(x, y + d * 0.5f + 40.0f + labelDy, label, LS, ink, 1, true, d + 56.0f);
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
    auto f = Fonts::get().heading(28.0f);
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

void PanelView::setTint(int t)
{
    t = juce::jlimit(0, 1, t);
    if (t == tint) return;
    tint = t;
    dr_ui::releasePanelImages();                      /* (the metal's pictures made again in the new neon) */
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

    /* ================================================================ CONTROL: the dark slab at the left */
    {
        off = {};
        const float x = X_CTRL, w = 400;
        field({ x, Y0, w, Y1 - Y0 }, 18.0f, 0.0f, true);
        sections.push_back({ { { x, Y0, w, Y1 - Y0 }, { x, Y0, w, Y1 - Y0 } }, { { x + 20, Y0 + 8, 120, 30 }, { x + 20, Y0 + 8, 120, 30 } }, "CONTROL" });
        /* the plugin's own keys: PHONE, FADERS, FINISH (dark), LCD (blue) */
        auto *ph = button("phone", x + 55, Y0 + 72, "phone", {}, [&S] { return S.proc.remote.isEnabled() ? 1.0f : 0.0f; }, 3);
        ph->onPress = [&S, ph] { S.proc.remote.showPanel(*ph); };
        ph->ledAt = { 0, -27 };
        button("faders", x + 125, Y0 + 72, "faders", [&S] { S.setPalette(true); }, [] { return 0.0f; }, 3)->ledAt = { 0, -27 };
        button("finish", x + 195, Y0 + 72, "dark", [&S] { S.setFinish(S.finish() ? 0 : 1); }, [&S] { return S.finish() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        button("tint", x + 340, Y0 + 72, "orange", [&S, &P] { S.setTint(P.uiTint.load() ? 0 : 1); }, [&P] { return P.uiTint.load() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        button("lcd", x + 268, Y0 + 72, "lcd", [&S, &P] { S.setLcd(P.uiLcd.load() ? 0 : 1); }, [&P] { return P.uiLcd.load() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        line(x + 20, Y0 + 150, x + w - 20, Y0 + 150, 1.2f, 3);

        /* CLOCK: the tempo, the arpeggiator */
        tab(x + 200, Y0 + 180, "CLOCK", 3);
        knob(fixed(P_ARP_TEMPO), "tempo", x + 200, Y0 + 285, 84, false, 3);
        withParam(button("arp", x + 62, Y0 + 250, "arp", toggle(P_ARP_ON), onoff(P_ARP_ON), 3), P_ARP_ON)->ledAt = { 0, -27 };
        withParam(button("hold", x + 62, Y0 + 345, "hold", toggle(P_ARP_HOLD), onoff(P_ARP_HOLD), 3), P_ARP_HOLD)->ledAt = { 0, -27 };
        button("view", x + 338, Y0 + 250, "view", [&S] { S.openPage(PG_ARP); }, isPage(PG_ARP), 3)->ledAt = { 0, -27 };
        withParam(button("sync", x + 338, Y0 + 345, "host", toggle(P_ARP_SYNC), onoff(P_ARP_SYNC), 3), P_ARP_SYNC)->ledAt = { 0, -27 };
        line(x + 20, Y0 + 410, x + w - 20, Y0 + 410, 1.2f, 3);

        /* MASTER */
        tab(x + 200, Y0 + 438, "MASTER", 3);
        knob(fixed(P_VOLUME), "volume", x + 115, Y0 + 518, 76, false, 3);
        knob(fixed(P_TUNE), "tune", x + 290, Y0 + 518, KM, true, 3);
        line(x + 20, Y0 + 612, x + w - 20, Y0 + 612, 1.2f, 3);

        /* KBD MODE, PORTAMENTO */
        tab(x + 105, Y0 + 640, "KBD MODE", 3);
        tab(x + 300, Y0 + 640, "PORTA", 3);
        withParam(button("kbd", x + 50, Y0 + 708, "", cycle(P_KBD_MODE), [] { return 0.0f; }, 3), P_KBD_MODE)->ledAt = {};
        ledsInk(leds(fixed(P_KBD_MODE), { "poly", "mono", "unison" }, x + 80, Y0 + 678, false, 30.0f, 3), 3);
        knob(fixed(P_UNI_DETUNE), "detune", x + 105, Y0 + 806, KS, false, 3, -6.0f);
        knob(fixed(P_PORTA_TIME), "time", x + 300, Y0 + 730, KM, false, 3);
        withParam(button("porta", x + 250, Y0 + 812, "on", toggle(P_PORTA_ON), onoff(P_PORTA_ON), 3, 0), P_PORTA_ON)->ledAt = { 0, -26 };
        withParam(button("legato", x + 350, Y0 + 812, "legato", cycle(P_PORTA_MODE), [&P] { return P.value(P_PORTA_MODE) > 0.5f ? 1.0f : 0.0f; }, 3, 0), P_PORTA_MODE)->ledAt = { 0, -26 };
    }

    /* ================================================================ LFOs */
    {
        const float x = X_LFO, w = 230;
        field({ x, Y0, w, Y1 - Y0 }, 22.0f);
        const Page pg[4] = { PG_LFO1, PG_LFO2, PG_LFO3, PG_SH };
        const int rate[4] = { P_L1_RATE, P_L2_RATE, P_L3_RATE, P_SH_RATE }, amt[4] = { P_L1_AMT, P_L2_AMT, P_L3_AMT, P_SH_AMT };
        const char *nm[4] = { "LFO 1", "LFO 2", "LFO 3", "S & H" };
        for (int k = 0; k < 4; k++) {
            float y = Y0 + 10 + 225.0f * (float)k;
            tab(x + 62, y + 30, nm[k], 1, k == 0, { x, Y0, w, Y1 - Y0 });
            knob(fixed(rate[k]), "rate", x + 62, y + 118, KM, false, 1);
            knob(fixed(amt[k]), "amount", x + 172, y + 100, KS, true, 1);
            button("view", x + 172, y + 182, "view", [&S, p = pg[k]] { S.openPage(p); },
                   [&S, &P, p = pg[k], k] {
                       if (S.page == p) return 1.0f;
                       float v = P.lfoShown[k].load();     /* (it glows with its wave) */
                       return v > 0.0f ? 0.12f + 0.2f * v : 0.0f;
                   }, 1, 2)->ledAt = { 26, -14 };
        }
    }

    /* ================================================================ OSC 1, OSC 2 */
    {
        const float x = X_OSC, w = 600, half = 440;
        groupNow = 1;
        field({ x, Y0, w, half }, 34.0f, 70.0f);
        field({ x, Y1 - half, w, half }, 34.0f, 70.0f);
        field({ x + 250, Y0 + half - 60, 100, 140 }, 40.0f, 70.0f);    /* (the waist between them, SYNC in it) */
        for (int o = 0; o < 2; o++) {
            const float y0 = o ? Y1 - half : Y0;
            const int base = o ? P_O2_SQR : P_O1_SQR;
            tab(x + 300, y0 + 34, o ? "OSC 2" : "OSC 1", 1, true, { x, y0, w, half });
            const char *wn[4] = { "sqr", "saw", "tri", "sine" };
            for (int k = 0; k < 4; k++)
                withParam(button(wn[k], x + 50, y0 + 115 + 72.0f * (float)k, wn[k], toggle(base + k), onoff(base + k), 1, 1), base + k)->ledAt = { 27, 0 };
            knob(fixed(base + 6), "semitone", x + 300, y0 + 215, KB, true, 1);
            knob(fixed(base + 4), "pulse width", x + 215, y0 + 92, KS, false, 1, -4.0f);
            knob(fixed(base + 5), "pwm", x + 172, y0 + 245, KS, false, 1, -4.0f);
            knob(fixed(base + 7), "cents", x + 205, y0 + 352, KM, true, 1);
            knob(fixed(base + 8), "fine", x + 400, y0 + 352, KM, true, 1);
            if (o == 0) knob(fixed(P_O1_FM), "osc 2 fm", x + 400, y0 + 92, KS, false, 1, -4.0f);
            else {
                knob(fixed(P_O2_ENV1), "env 1 amount", x + 400, y0 + 92, KS, true, 1, -4.0f);
                ledsInk(leds(fixed(P_ENV1_DEST), { "osc 1", "osc 2", "both" }, x + 478, y0 + 58, false, 28.0f, 1), 1);
            }
        }
        /* SYNC in the waist: the key steps OFF, HARD, SOFT */
        withParam(button("sync", x + 300, Y0 + half + 10, "", cycle(P_SYNC), [] { return 0.0f; }, 1), P_SYNC)->ledAt = {};
        text(x + 300, Y0 + half - 26, "sync", LS - 2.0f, 1);
        auto *sl = ledsInk(leds(fixed(P_SYNC), { "hard", "soft" }, x + 350, Y0 + half - 14, true, 62.0f, 1), 1);
        sl->map = [](float i) { return (int)i + 1; };
    }

    /* ================================================================ SOURCES */
    {
        const float x = X_PRE, w = 220;
        field({ x, Y0, w, Y1 - Y0 }, 22.0f);
        tab(x + w * 0.5f, Y0 + 34, "SOURCES", 1, true, { x, Y0, w, Y1 - Y0 });
        knob(fixed(P_MX_O1), "osc 1", x + 70, Y0 + 140, 56, false, 1);
        knob(fixed(P_MX_SUB1), "sub 1", x + 162, Y0 + 205, KS, false, 1, -4.0f);
        knob(fixed(P_MX_RING), "ring mod", x + 70, Y0 + 310, 56, false, 1);
        knob(fixed(P_MX_NOISE), "noise", x + 70, Y0 + 470, 56, false, 1);
        ledsInk(leds(fixed(P_NOISE_COLOR), { "white", "pink", "red" }, x + 120, Y0 + 418, false, 28.0f, 1), 1);
        knob(fixed(P_MX_O3), "osc3", x + 163, Y0 + 540, 56, false, 1);
        button("osc3 edit", x + 162, Y0 + 304, "osc3 edit", [&S] { S.openPage(PG_OSC3); },
               isPage(PG_OSC3), 1)->ledAt = { 0, -27 };
        knob(fixed(P_MX_O2), "osc 2", x + 70, Y0 + 630, 56, false, 1);
        knob(fixed(P_MX_SUB2), "sub 2", x + 162, Y0 + 695, KS, false, 1, -4.0f);
        knob(fixed(P_FEEDBACK), "feedback", x + 110, Y0 + 815, KS, false, 1, -4.0f);
    }

    /* ================================================================ the middle: EFFECTS, the LCD, its knobs, the programs, the ribbon */
    {
        off = { 0.0f, 85.0f };                          /* (the ribbon gone below: the middle centred in its height) */
        const float x = X_MID, w = 660;
        sections.push_back({ { { x, Y0, w, Y1 - Y0 }, juce::Rectangle<float>(x, Y0, w, Y1 - Y0) + off }, { { x + w * 0.5f - 70, Y0 + 12, 140, 30 }, juce::Rectangle<float>(x + w * 0.5f - 70, Y0 + 12, 140, 30) + off }, "EFFECTS" });
        tab(x + w * 0.5f, Y0 + 30, "EFFECTS", 0);
        const char *fx[6] = { "on/off", "dist", "phaser", "chorus", "delay", "reverb" };
        const Page fp[6] = { PG_GLOBAL, PG_DIST, PG_PHASER, PG_CHORUS, PG_DELAY, PG_REVERB };
        const int mixp[6] = { P_FX_ON, P_DST_MIX, P_PH_MIX, P_CH_MIX, P_DL_MIX, P_RV_MIX };
        for (int k = 0; k < 6; k++) {
            float bx = x + 70 + 104.0f * (float)k;
            Button *b;
            if (k == 0) b = withParam(button("fx on", bx, Y0 + 100, fx[k], toggle(P_FX_ON), onoff(P_FX_ON), 0), P_FX_ON);
            else {   /* the LED: that effect is on (its MIX up, the effects on); the key held down: its page is open */
                b = button(k == 4 ? "delay fx" : fx[k], bx, Y0 + 100, fx[k], [&S, p = fp[k]] { S.openPage(p); },
                           [&P, m = mixp[k]] { return P.value(m) > 0.001f && P.value(P_FX_ON) > 0.5f ? 1.0f : 0.0f; }, 0);
                b->latched = [&S, p = fp[k]] { return S.page == p; };
            }
            b->ledAt = { 0, -27 };
        }
        /* the LCD in its window, the numbers of the soft knobs, their lines */
        const juce::Rectangle<float> win(x + 30, Y0 + 165, w - 60, 200);
        lcdWin = { win, win + off };
        addAndMakeVisible(lcd);
        place(&lcd, win.reduced(14.0f, 12.0f).toNearestInt());
        const float cw = (win.getWidth() - 28.0f) / 8.0f;
        for (int k = 0; k < 8; k++) {
            float kx = win.getX() + 14.0f + cw * ((float)k + 0.5f), ky = Y0 + (k % 2 ? 515.0f : 448.0f);
            text(kx, win.getBottom() + 26.0f, juce::String(k + 1), LS - 2.0f, 0);
            line(kx, win.getBottom() + 34.0f, kx, ky - KD * 0.5f - 12.0f, 1.0f, 0);
            auto *sk = knob([&S, k] { return S.softParam(k); }, "", kx, ky, KD, false, 0);
            sk->wear = 0.35f;
            softKnobs.push_back(sk);
        }
        /* the display's pages, the programs */
        const float by = Y0 + 615;
        button("global", x + 62, by, "global", [&S] { S.openPage(PG_GLOBAL); }, isPage(PG_GLOBAL), 0)->ledAt = { 0, -27 };
        button("matrix", x + 152, by, "matrix", [&S] { S.openPage(S.page == PG_MSRC ? PG_MDST : S.page == PG_MDST ? PG_MAMT : PG_MSRC); },
               [&S] { return S.page >= PG_MSRC && S.page <= PG_MAMT ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        button("dec", x + 282, by, "prog -", [&S] { S.stepPatch(-1); }, [] { return 0.0f; }, 0)->ledAt = {};
        button("inc", x + 372, by, "prog +", [&S] { S.stepPatch(1); }, [] { return 0.0f; }, 0)->ledAt = {};
        button("compare", x + 502, by, "compare", [&S, &P] { P.toggleCompare(); S.lastTouched = -1; }, [&P] { return P.comparing ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        auto *st = button("store", x + 592, by, "store", [&S] { S.startWrite(); }, [] { return 0.0f; }, 0);
        st->red = true; st->ledAt = {};
        off = {};
        /* the ribbon and its HOLD: along the panel's bottom, long */
        const juce::Rectangle<float> rib(150.0f, Y_RIB, 2500.0f, 70.0f);
        ribbonR = { rib, rib + off };
        auto *rb = new Ribbon(S, P_RIBBON);
        owned.emplace_back(rb); addAndMakeVisible(rb); controls.push_back(rb);
        place(rb, rib.expanded(0, 6).toNearestInt());
        text(rib.getX() + 4, rib.getY() - 8, "ribbon", LS - 2.0f, 0, 0);
        button("hold", 2730.0f, Y_RIB + 35.0f, "hold", [rb] { rb->hold = !rb->hold; if (!rb->hold) rb->setValue(0.0f); }, [rb] { return rb->hold ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        /* the brand: over two dunes */
        brandR = { { 2050.0f, 1090.0f, 660.0f, 242.0f }, { 2050.0f, 1090.0f, 660.0f, 242.0f } };   /* (smaller: it should not shout) */
    }

    /* ================================================================ FILTER 1, FILTER 2 (from here: under the left half in two rows) */
    off = ROW2;
    {
        const float x = X_FILT, w = 430, half = 440;
        auto build = [&] {
            groupNow = 2;
            field({ x, Y0, w, half }, 34.0f, 70.0f);
            field({ x, Y1 - half, w, half }, 34.0f, 70.0f);
            field({ x + 165, Y0 + half - 60, 100, 140 }, 40.0f, 70.0f);
            const char *nm[2] = { "FILTER 1  12 dB", "FILTER 2  24 dB" };
            for (int f = 0; f < 2; f++) {
                const float y0 = f ? Y1 - half : Y0;
                const int b = f ? P_F2_FREQ : P_F1_FREQ;
                tab(x + w * 0.5f, y0 + 34, nm[f], 1, true, { x, y0, w, half });
                knob(fixed(b), "freq", x + 195, y0 + 205, KB, false, 1);
                knob(fixed(b + 1), "resonance", x + 355, y0 + 140, KM, false, 1);
                knob(fixed(b + 2), "env 2 amount", x + 85, y0 + 345, KM, true, 1);
                knob(fixed(b + 3), "key track", x + 345, y0 + 345, KM, false, 1);
            }
            withParam(button("bypass", x + 72, Y1 - half + 120, "bypass", toggle(P_F_BYPASS), onoff(P_F_BYPASS), 1, 0), P_F_BYPASS)->ledAt = { 0, -27 };
            /* F2 INPUT in the waist: MIX, NOTCH, BP (none lit: off) */
            withParam(button("f2 input", x + 215, Y0 + half + 10, "", cycle(P_F2_INPUT), [] { return 0.0f; }, 1), P_F2_INPUT)->ledAt = {};
            text(x + 215, Y0 + half - 26, "f2 input", LS - 2.0f, 1);
            ledsInk(leds(fixed(P_F2_INPUT), { "mix", "notch", "bp" }, x + 262, Y0 + half - 14, true, 55.0f, 1), 1);
        };
        build();
    }

    /* ================================================================ OUTPUT */
    {
        const float x = X_POST, w = 210;
        field({ x, Y0, w, Y1 - Y0 }, 22.0f);
        tab(x + w * 0.5f, Y0 + 34, "OUTPUT", 1, true, { x, Y0, w, Y1 - Y0 });
        knob(fixed(P_PF_F1LP), "f1 low pass", x + 70, Y0 + 140, 56, false, 1);
        knob(fixed(P_PF_F1HP), "f1 high pass", x + 70, Y0 + 290, 56, false, 1);
        knob(fixed(P_PF_F1BP), "f1 band pass", x + 70, Y0 + 440, 56, false, 1);
        withParam(button("bp invert", x + 165, Y0 + 430, "invert", toggle(P_BP_INVERT), onoff(P_BP_INVERT), 1, 0), P_BP_INVERT)->ledAt = { 0, -27 };
        knob(fixed(P_PF_F2LP), "f2 low pass", x + 70, Y0 + 600, 56, false, 1);
        knob(fixed(P_PF_PRE), "pre filter", x + 70, Y0 + 770, 56, false, 1);
        ledsInk(leds(fixed(P_PF_SRC), { "sine 1", "sine 2", "ring", "mix" }, x + 118, Y0 + 700, false, 28.0f, 1), 1);
    }

    /* ================================================================ ENV 1, 2, 3 */
    {
        off = {};
        const float w = 890, rh = RH;
        const char *nm[3] = { "ENV 1  PITCH", "ENV 2  FILTER", "ENV 3  AMP" };
        for (int e = 0; e < 3; e++) {
            const float x = e == 1 ? X_C2 : 30.0f, y0 = Y2 + (e == 2 ? rh + 15.0f : 0.0f);
            const int b = P_E1_DELAY + DR_ENVP * e;
            field({ x, y0, w, rh }, 26.0f);
            tab(x + 115, y0 + 34, nm[e], 1, true, { x, y0, w, rh });
            const char *big[6] = { "attack", "decay 1", "decay 2", "sustain", "release 1", "release 2" };
            const int bp[6] = { 1, 2, 4, 5, 6, 8 };
            for (int k = 0; k < 6; k++) knob(fixed(b + bp[k]), big[k], x + 115 + 130.0f * (float)k, y0 + 185, 62, false, 1);
            /* the small ones on the upper line, their names beside them */
            const int sp[4] = { b + 0, b + 3, b + 10, b + 7 };
            const char *sn[4] = { "delay", "d2 level", "dynamics", "r2 level" };
            const float sx[4] = { 250, 400, 565, 745 };
            for (int q = 0; q < 4; q++) {
                auto *sk = knob(fixed(sp[q]), "", x + sx[q], y0 + 80, 40, false, 1);
                sk->label = sn[q];
                sk->wear = usageOf(sn[q]);
                text(x + sx[q] + 36, y0 + 88, sn[q], LS - 2.0f, 1, 0);
            }
            withParam(button("loop", x + 840, y0 + 185, "loop", toggle(b + 9), onoff(b + 9), 1, 0), b + 9)->ledAt = { 0, -27 };
        }
    }

    /* ================================================================ VOICE */
    {
        /* (a row of its own, beside ENV 3) */
        const float x = X_C2, y0 = Y2 + RH + 15.0f, w = 890;
        field({ x, y0, w, RH }, 26.0f);
        tab(x + 115, y0 + 34, "VOICE", 1, true, { x, y0, w, RH });
        knob(fixed(P_PAN), "pan", x + 245, y0 + 175, KM, true, 1);
        knob(fixed(P_SPREAD), "spread", x + 445, y0 + 175, KM, false, 1);
        knob(fixed(P_LEVEL), "level", x + 680, y0 + 165, 84, false, 1);
        plaque = { { X_MID + 330.0f, Y0 + 62.0f }, { X_MID + 330.0f, Y0 + 62.0f } };   /* (the maker's tag: over the EFFECTS, centred in the room the middle leaves at the top) */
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
    auto pr = [&](float x, float y, float sz, float a, juce::uint32 sd, bool right) {
        juce::Point<float> p(x, y);
        if (k && right) p += ROW2;
        prints.push_back({ p, sz, a, sd });
    };
    pr(2300, 300, 8.5f, 0.4f, 11, true); pr(2290, 760, 8.0f, -0.3f, 12, true); pr(150, 600, 8.0f, 1.2f, 13, false);
    pr(1620, 590, 8.5f, 0.1f, 14, false); pr(1900, 680, 9.0f, 0.8f, 15, false); pr(3030, 870, 8.0f, -0.6f, 16, true);
    pr(1010, 470, 8.5f, 0.3f, 17, false); pr(3860, 600, 8.0f, 0.9f, 18, true);
    std::vector<dr_art::Zone> zones;
    const Colour fc = FIELD[tint][fin ? 1 : 0], sc = fin ? SLAB_DARK : SLAB_LIGHT;
    /* the fields as the original prints them: not boxes but shapes grown round the controls - a spine through the
     * section's main knobs (down a column, or along a row), a round pad under each knob, bridges to the spine, a big
     * disc round OSC's and FILTER's big knob with spokes to the keys and knobs round it; all one flowing shape */
    auto circle = [](juce::Point<float> c, float r) { return juce::Rectangle<float>(c.x - r, c.y - r, 2 * r, 2 * r); };
    auto chain = [&](std::vector<dr_art::Zone> &zs, juce::Point<float> a, juce::Point<float> b2, float r, juce::Colour c, int g) {
        const float len = a.getDistanceFrom(b2);
        const int n = juce::jmax(1, (int)(len / (r * 0.8f)));
        for (int i = 0; i <= n; i++) {
            auto p = a + (b2 - a) * ((float)i / (float)n);
            zs.push_back({ circle(p, r), r, c, 30.0f, g });
        }
    };
    std::vector<bool> done(fields.size(), false);
    int nextGroup = 1;
    for (size_t i = 0; i < fields.size(); i++) {
        auto &f = fields[i];
        if (done[i]) continue;
        if (f.slab) { zones.push_back({ f.r.at(k), f.radius, sc, 0.0f, 15 }); continue; }
        /* the section: this field, with the others of its blob group (OSC 1 + 2, FILTER 1 + 2) */
        juce::Rectangle<float> area = f.r.at(k);
        std::vector<size_t> members { i };
        if (f.blend > 0.0f)
            for (size_t j = i + 1; j < fields.size(); j++)
                if (!done[j] && fields[j].blend > 0.0f && fields[j].group == f.group) { members.push_back(j); area = area.getUnion(fields[j].r.at(k)); }
        for (auto m : members) done[m] = true;
        const int g = juce::jmin(14, nextGroup++);
        std::vector<std::pair<juce::Point<float>, float>> kn;      /* (the knobs in it: centre, radius) */
        for (auto &d : dots) if (area.contains(d.c.at(k))) kn.push_back({ d.c.at(k), d.r - 11.0f });
        std::vector<juce::Point<float>> keys;
        for (auto &pl : placed)
            if (dynamic_cast<Button *>(pl.c) != nullptr && area.contains(pl.r.at(k).toFloat().getCentre()))
                keys.push_back(pl.r.at(k).toFloat().getCentre());
        std::vector<juce::Point<float>> tabAt;
        for (auto &tb : tabs)                         /* the section's name sits on the shape */
            if (area.contains(tb.r.at(k).getCentre())) {
                zones.push_back({ tb.r.at(k).expanded(14.0f, 10.0f), 22.0f, fc, 30.0f, g });
                tabAt.push_back(tb.r.at(k).getCentre());
            }
        if (f.blend > 0.0f) {
            /* OSC / FILTER: a disc round each big knob, spokes out to the knobs and keys round it; the waist kept */
            for (auto m : members)
                if (fields[m].r.at(k).getHeight() < 200.0f) zones.push_back({ fields[m].r.at(k), fields[m].radius, fc, 40.0f, g });
            std::vector<juce::Point<float>> hubs;
            for (auto &q : kn) if (q.second >= KB * 0.5f - 1.0f) { hubs.push_back(q.first); zones.push_back({ circle(q.first, q.second + 62.0f), q.second + 62.0f, fc, 40.0f, g }); }
            auto hubOf = [&](juce::Point<float> p) { juce::Point<float> best = hubs.empty() ? p : hubs[0];
                for (auto &h : hubs) if (h.getDistanceFrom(p) < best.getDistanceFrom(p)) best = h; return best; };
            for (auto &q : kn) {
                if (q.second >= KB * 0.5f - 1.0f) continue;
                zones.push_back({ circle(q.first, q.second + 22.0f), q.second + 22.0f, fc, 40.0f, g });
                chain(zones, q.first, hubOf(q.first), 17.0f, fc, g);
            }
            for (auto &p : keys) { zones.push_back({ circle(p, 25.0f), 25.0f, fc, 30.0f, g }); chain(zones, p, hubOf(p), 11.0f, fc, g); }
            for (auto &p : tabAt) chain(zones, p, hubOf(p), 24.0f, fc, g);   /* (the name held on a stem: no hole beside it) */
            continue;
        }
        if (kn.empty()) { zones.push_back({ area, f.radius, fc, 0.0f, g }); continue; }
        /* a column or a row: the spine through the biggest knobs */
        const bool down = area.getHeight() > area.getWidth() * 1.4f;
        float big = 0.0f;
        for (auto &q : kn) big = juce::jmax(big, q.second);
        const float mainR = down ? big - 1.0f : big * 0.7f;   /* (a row: its middle-sized knobs on it too) */
        std::vector<juce::Point<float>> on;
        for (auto &q : kn) if (q.second >= mainR) on.push_back(q.first);
        float lo = 1e9f, hi = -1e9f, at = 0.0f;
        for (auto &p : on) { lo = juce::jmin(lo, down ? p.y : p.x); hi = juce::jmax(hi, down ? p.y : p.x); at += down ? p.x : p.y; }
        at /= (float)on.size();
        const float sw = juce::jmin(60.0f, big * 1.3f);
        if (down) {
            lo = juce::jmin(lo, area.getY() + 70.0f);
            zones.push_back({ { at - sw * 0.5f, lo, sw, hi - lo + big + 18.0f }, sw * 0.5f, fc, 36.0f, g });
        } else {
            zones.push_back({ { area.getX() + 20.0f, at - sw * 0.5f, area.getWidth() - 40.0f, sw }, sw * 0.5f, fc, 36.0f, g });
            for (auto &p : tabAt) chain(zones, p, { p.x, at }, 20.0f, fc, g);   /* (the name on a stem down to its band) */
        }
        for (auto &q : kn) {
            const bool main = q.second >= mainR;
            if (!down && !main) continue;              /* (a row's small knobs stay on the metal, as on the original) */
            zones.push_back({ circle(q.first, q.second + (main ? 24.0f : 18.0f)), q.second + (main ? 24.0f : 18.0f), fc, 36.0f, g });
            if (!main) chain(zones, q.first, down ? juce::Point<float>(at, q.first.y) : juce::Point<float>(q.first.x, at), 15.0f, fc, g);
        }
    }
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
    /* the knobs' shadows: a softbox up on the left - long, soft, falling down to the right, under the print */
    for (auto &d : dots) {
        auto c = d.c.at(k);
        const float R = d.r - 11.0f;
        for (int i = 0; i < 16; i++) {
            float t = (float)i / 15.0f, rr = R + 1.0f + t * R * 0.55f;
            g.setColour(Colour::fromFloatRGBA(0, 0, 0, (dark ? 0.05f : 0.042f) * (1 - t) * (1 - t)));
            g.fillEllipse(c.x - rr + R * (0.06f + 0.16f * t), c.y - rr + R * (0.28f + 0.22f * t), rr * 2, rr * 2);
        }
    }
    /* the knobs' scales: eleven dots (a bigger one at the middle of a bipolar knob) */
    for (auto &d : dots)
        for (int q = 0; q <= 10; q++) {
            auto c = d.c.at(k);
            float a = (-0.75f + 0.15f * (float)q) * PI;
            float x = c.x + std::sin(a) * d.r, y = c.y - std::cos(a) * d.r;
            float rr = (d.centre && q == 5) ? 3.4f : (q == 0 || q == 10) ? 2.8f : 2.1f;
            g.setColour(ink(d.ink).withAlpha(0.85f)); g.fillEllipse(x - rr, y - rr, rr * 2, rr * 2);
        }
    /* the names in their frames */
    for (auto &t : tabs) {
        auto r = t.r.at(k);
        auto c = ink(t.ink);
        g.setColour(c.withAlpha(0.9f)); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 2.0f);
        g.setFont(F.heading(28.0f));
        g.setColour(c);
        g.drawText(t.s, r.reduced(10.0f, 0.0f), juce::Justification::centred, false);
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
    /* the brand, 90s style: a big cyan "SD" with speed cuts through it, MWave across in chrome italics with a black rim -
       a sticker put on thirty years ago: the colours gone flat and a little grey, the chrome dull and yellowed, dirt in
       its edge, rubbed through where hands slid over it; round it the metal scuffed, fine scratches, nothing staged */
    {
        auto r = brandR.at(k);
        juce::Random rnd(0x0A5E90);
        const bool dark = finish == 1;
        const juce::Colour metal = dark ? juce::Colour(0xff1d1e21) : juce::Colour(0xffc4c1b8);
        const juce::Colour neon = FIELD[tint][dark ? 1 : 0].interpolatedWith(juce::Colour(0xff8c9496), 0.32f)
                                      .withMultipliedSaturation(0.78f).withMultipliedBrightness(0.86f);
        auto shape = [](const juce::String &s, juce::Font f, float stretch, float shear) {
            juce::GlyphArrangement ga;
            ga.addLineOfText(f, s, 0.0f, 0.0f);
            juce::Path p;
            ga.createPath(p);
            p.applyTransform(juce::AffineTransform::scale(stretch, 1.0f).followedBy(juce::AffineTransform::shear(shear, 0.0f)));
            return p;
        };
        /* the metal round it: scuffs and fine scratches, mostly along the brushing */
        {
            auto area = r.expanded(120.0f, 90.0f);
            for (int i = 0; i < 70; i++) {
                const float x = area.getX() + rnd.nextFloat() * area.getWidth(), y = area.getY() + rnd.nextFloat() * area.getHeight();
                const float len = 8.0f + 70.0f * rnd.nextFloat() * rnd.nextFloat(), ang = (rnd.nextFloat() - 0.5f) * (rnd.nextFloat() < 0.7f ? 0.25f : 2.4f);
                const float dx = std::cos(ang) * len, dy = std::sin(ang) * len;
                g.setColour(juce::Colours::white.withAlpha((dark ? 0.04f : 0.07f) + 0.06f * rnd.nextFloat()));
                g.drawLine(x, y, x + dx, y + dy, 0.6f + 0.6f * rnd.nextFloat());
                g.setColour(juce::Colours::black.withAlpha(0.03f + 0.03f * rnd.nextFloat()));
                g.drawLine(x + 0.6f, y + 0.9f, x + dx + 0.6f, y + dy + 0.9f, 0.6f);
            }
            for (int i = 0; i < 5; i++) {                             /* (a few dull rubbed patches: the shine taken off) */
                const float cx = area.getX() + rnd.nextFloat() * area.getWidth(), cy = area.getY() + rnd.nextFloat() * area.getHeight();
                const float rx = 40.0f + 70.0f * rnd.nextFloat(), ry = rx * (0.35f + 0.3f * rnd.nextFloat());
                juce::ColourGradient rub(juce::Colours::black.withAlpha(dark ? 0.035f : 0.025f), cx, cy, juce::Colours::transparentBlack, cx + rx, cy, true);
                g.setGradientFill(rub);
                g.fillEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
            }
        }
        juce::Path sd = shape("SD", F.heading(r.getHeight() * 1.25f), 1.12f, -0.30f);
        sd.scaleToFit(r.getX() + r.getWidth() * 0.16f, r.getY() - r.getHeight() * 0.12f, r.getWidth() * 0.74f, r.getHeight() * 1.12f, true);
        auto sb = sd.getBounds();
        juce::Path name = shape("MWave", F.heading(r.getHeight() * 0.42f).withExtraKerningFactor(0.06f), 1.6f, -0.30f);
        name.scaleToFit(r.getX(), r.getCentreY() - r.getHeight() * 0.2f, r.getWidth(), r.getHeight() * 0.38f, true);
        auto nb = name.getBounds();
        juce::Path both(sd);
        both.addPath(name);
        /* dirt in the sticker's edge: a soft grey rim just outside it */
        g.setColour(juce::Colour(0x12000000)); g.strokePath(both, juce::PathStrokeType(14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(juce::Colour(0x14000000)); g.strokePath(both, juce::PathStrokeType(6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        /* the logo: "SD" with three speed cuts, its printed shadow; a faint bevel left on its upper edges */
        {
            juce::Graphics::ScopedSaveState st(g);
            g.setColour(juce::Colour(0x30000000));
            g.fillPath(sd, juce::AffineTransform::translation(6.0f, 7.0f));
            juce::ColourGradient body(neon.brighter(0.08f), sb.getX(), sb.getY(), neon.darker(0.3f), sb.getX(), sb.getBottom(), false);
            body.addColour(0.5, neon.darker(0.08f));
            g.setGradientFill(body);
            g.fillPath(sd);
            for (int i = 0; i < 3; i++) {
                const float y = sb.getY() + sb.getHeight() * (0.58f + 0.1f * (float)i), h = 5.0f + 2.0f * (float)i;
                juce::Graphics::ScopedSaveState s2(g);
                g.reduceClipRegion(sd);
                g.setColour(metal);
                g.fillRect(sb.getX() - 40.0f, y, sb.getWidth() + 80.0f, h);
            }
            g.setColour(juce::Colour(0xb01a2224));
            g.strokePath(sd, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved));
            g.setColour(juce::Colours::white.withAlpha(0.1f));
            g.strokePath(sd, juce::PathStrokeType(1.2f), juce::AffineTransform::translation(-1.2f, -1.2f));
        }
        /* MWave: chrome print gone dull - its bands soft, the white yellowed, a black rim */
        g.setColour(juce::Colour(0x38000000));
        g.fillPath(name, juce::AffineTransform::translation(6.0f, 7.0f));
        g.setColour(juce::Colour(0xff15181a));
        g.strokePath(name, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::ColourGradient chrome(juce::Colour(0xffd8d5ca), nb.getX(), nb.getY(), juce::Colour(0xff9b9f9c), nb.getX(), nb.getBottom(), false);
        chrome.addColour(0.42, juce::Colour(0xffcdccc2));
        chrome.addColour(0.50, juce::Colour(0xff858a89));
        chrome.addColour(0.58, juce::Colour(0xffb5b8b2));
        chrome.addColour(0.80, juce::Colour(0xffd3d1c6));
        g.setGradientFill(chrome);
        g.fillPath(name);
        g.setColour(neon.withAlpha(0.4f));
        g.strokePath(name, juce::PathStrokeType(1.4f), juce::AffineTransform::translation(0.0f, 1.0f));
        /* thirty years on it: rubbed through to the metal where hands slid (the lower left, the corners), chipped at the
           edges, fine scratches across, the print's own fine cracks */
        {
            juce::Graphics::ScopedSaveState st(g);
            g.reduceClipRegion(both);
            auto all = sb.getUnion(nb);
            for (int p = 0; p < 7; p++) {                           /* (rubbed through: patches of fine specks) */
                const float cx = all.getX() + all.getWidth() * (p < 3 ? 0.05f + 0.35f * rnd.nextFloat() : rnd.nextFloat());
                const float cy = all.getY() + all.getHeight() * (p < 3 ? 0.55f + 0.4f * rnd.nextFloat() : rnd.nextFloat());
                const float pr = 14.0f + 26.0f * rnd.nextFloat();
                for (int i = 0; i < 90; i++) {
                    const float a = rnd.nextFloat() * 6.2832f, d = pr * std::sqrt(rnd.nextFloat());
                    const float sz = 0.8f + 2.2f * rnd.nextFloat() * (1.0f - d / pr);
                    g.setColour(metal.withAlpha(0.25f + 0.5f * rnd.nextFloat() * (1.0f - d / pr)));
                    g.fillEllipse(cx + std::cos(a) * d * 1.6f, cy + std::sin(a) * d, sz * 1.6f, sz);
                }
            }
            for (int i = 0; i < 140; i++) {                         /* (streaks along the brushing) */
                const float x = all.getX() + rnd.nextFloat() * all.getWidth(), y = all.getY() + rnd.nextFloat() * all.getHeight();
                g.setColour(metal.withAlpha(0.08f + 0.25f * rnd.nextFloat()));
                g.fillRect(x, y, 6.0f + 34.0f * rnd.nextFloat() * rnd.nextFloat(), 0.7f + 1.1f * rnd.nextFloat());
            }
            for (int i = 0; i < 30; i++) {                          /* (scratches) */
                const float x = all.getX() + rnd.nextFloat() * all.getWidth(), y = all.getY() + rnd.nextFloat() * all.getHeight();
                const float len = 20.0f + 90.0f * rnd.nextFloat(), ang = (rnd.nextFloat() - 0.5f) * 1.2f;
                g.setColour(metal.withAlpha(0.3f + 0.4f * rnd.nextFloat()));
                g.drawLine(x, y, x + std::cos(ang) * len, y + std::sin(ang) * len, 0.6f + 0.5f * rnd.nextFloat());
            }
            for (int i = 0; i < 220; i++) {                         /* (chips at the edge: specks just inside the outline) */
                auto pt = both.getPointAlongPath(rnd.nextFloat() * both.getLength());
                const float sz = 1.0f + 2.5f * rnd.nextFloat() * rnd.nextFloat();
                g.setColour(metal.withAlpha(0.4f + 0.5f * rnd.nextFloat()));
                g.fillEllipse(pt.x - sz * 0.5f + (rnd.nextFloat() - 0.5f) * 3.0f, pt.y - sz * 0.5f + (rnd.nextFloat() - 0.5f) * 3.0f, sz, sz);
            }
            g.setColour(juce::Colour(0x0e4a3a10));                  /* (the years: a warm film over all of it) */
            g.fillRect(all.expanded(10.0f));
        }
        auto sf = F.print(17.0f).withExtraKerningFactor(0.22f);
        juce::String sub = "POLYPHONIC SYNTHESIZER";
        float sw = juce::GlyphArrangement::getStringWidth(sf, sub);
        g.setFont(sf);
        g.setColour(ink(0).withAlpha(0.85f));
        g.drawSingleLineText(sub, (int)std::lround(r.getCentreX() - sw * 0.5f), (int)std::lround(r.getBottom() + 26.0f));
    }
    /* the maker's mark, over the EFFECTS: printed straight on the metal in the panel's ink (black on the light one) */
    if (tag.isValid()) {
        float pw = 360.0f, ph = pw * (float)tag.getHeight() / (float)juce::jmax(1, tag.getWidth());
        auto r = juce::Rectangle<float>(pw, ph).withCentre(plaque.at(k));
        g.setColour(finish == 1 ? ink(0).withAlpha(0.8f) : juce::Colour(0xf0101112));
        g.drawImage(tag, r, juce::RectanglePlacement::stretchToFit, true);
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
