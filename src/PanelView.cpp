/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROMEDAR) */
/* The panel: the long top (4000 x 960 units) - or, in two rows, FILTERS, POST FILTER MIX, the envelopes and the VOICE
 * MIX under the left half (2240 x 1890). The metal, the fields printed into it, the print, the knobs' scales, the
 * LCD's window and the ribbon's channel are one picture (made again only when the window grows or the finish changes;
 * under a section zoom the section is made again on its own, sharp); the knobs, keys, LEDs and the LCD are drawn as
 * they change. Our own artwork: the fields flow into each other through a soft waist where two belong together
 * (OSC 1 and OSC 2, FILTER 1 and FILTER 2), the names sit in small rounded frames, the brand rides on two humps. */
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
/* the blocks (the long top) */
constexpr float Y0 = 30.0f, Y1 = 930.0f;
constexpr float X_CTRL = 30, X_LFO = 445, X_OSC = 690, X_PRE = 1305, X_MID = 1540, X_FILT = 2215, X_POST = 2660, X_ENV = 2885, X_VOICE = 3790;
/* the two rows: the right half moves under the left */
const juce::Point<float> ROW2(30.0f - X_FILT, 930.0f);
juce::Image *coatImg[2][2] = { { nullptr, nullptr }, { nullptr, nullptr } };   /* [compact][finish] */
float coatScale[2][2] = { { 0, 0 }, { 0, 0 } };
const Colour FIELD_LIGHT(0xff232a56), FIELD_DARK(0xff20253a), SLAB_LIGHT(0xff27282c), SLAB_DARK(0xff111214);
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
        /* the plugin's own keys: PHONE, FADERS, VIEW (two rows), FINISH (dark), LCD (blue) */
        auto *ph = button("phone", x + 58, Y0 + 72, "phone", {}, [&S] { return S.proc.remote.isEnabled() ? 1.0f : 0.0f; }, 3);
        ph->onPress = [&S, ph] { S.proc.remote.showPanel(*ph); };
        ph->ledAt = { 0, -27 };
        button("faders", x + 130, Y0 + 72, "faders", [&S] { S.setPalette(true); }, [] { return 0.0f; }, 3)->ledAt = { 0, -27 };
        button("view", x + 202, Y0 + 72, "2 rows", [&S] { S.setLayout(!S.panel.isCompact()); }, [&S] { return S.panel.isCompact() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        button("finish", x + 274, Y0 + 72, "dark", [&S] { S.setFinish(S.finish() ? 0 : 1); }, [&S] { return S.finish() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        button("lcd", x + 346, Y0 + 72, "blue lcd", [&S, &P] { S.setLcd(P.uiLcd.load() ? 0 : 1); }, [&P] { return P.uiLcd.load() ? 1.0f : 0.0f; }, 3)->ledAt = { 0, -27 };
        line(x + 20, Y0 + 150, x + w - 20, Y0 + 150, 1.2f, 3);

        /* CLOCK: the tempo, the arpeggiator */
        tab(x + 200, Y0 + 180, "CLOCK", 3);
        knob(fixed(P_ARP_TEMPO), "tempo", x + 200, Y0 + 285, 84, false, 3);
        withParam(button("arp", x + 62, Y0 + 250, "arp", toggle(P_ARP_ON), onoff(P_ARP_ON), 3), P_ARP_ON)->ledAt = { 0, -27 };
        withParam(button("hold", x + 62, Y0 + 345, "hold", toggle(P_ARP_HOLD), onoff(P_ARP_HOLD), 3), P_ARP_HOLD)->ledAt = { 0, -27 };
        button("view", x + 338, Y0 + 250, "view", [&S] { S.openPage(PG_ARP); }, isPage(PG_ARP), 3)->ledAt = { 0, -27 };
        withParam(button("sync", x + 338, Y0 + 345, "host", toggle(P_ARP_SYNC), onoff(P_ARP_SYNC), 3), P_ARP_SYNC)->ledAt = { 0, -27 };
        line(x + 20, Y0 + 420, x + w - 20, Y0 + 420, 1.2f, 3);

        /* MASTER */
        tab(x + 200, Y0 + 450, "MASTER", 3);
        knob(fixed(P_VOLUME), "volume", x + 115, Y0 + 535, 76, false, 3);
        knob(fixed(P_TUNE), "tune", x + 290, Y0 + 535, KM, true, 3);
        line(x + 20, Y0 + 620, x + w - 20, Y0 + 620, 1.2f, 3);

        /* KBD MODE, PORTAMENTO */
        tab(x + 105, Y0 + 650, "KBD MODE", 3);
        tab(x + 300, Y0 + 650, "PORTA", 3);
        withParam(button("kbd", x + 50, Y0 + 720, "", cycle(P_KBD_MODE), [] { return 0.0f; }, 3), P_KBD_MODE)->ledAt = {};
        ledsInk(leds(fixed(P_KBD_MODE), { "poly", "mono", "unison" }, x + 80, Y0 + 690, false, 30.0f, 3), 3);
        knob(fixed(P_UNI_DETUNE), "detune", x + 105, Y0 + 840, KS, false, 3, -6.0f);
        knob(fixed(P_PORTA_TIME), "time", x + 300, Y0 + 745, KM, false, 3);
        withParam(button("porta", x + 250, Y0 + 850, "on", toggle(P_PORTA_ON), onoff(P_PORTA_ON), 3, 0), P_PORTA_ON)->ledAt = { 0, -26 };
        withParam(button("legato", x + 350, Y0 + 850, "legato", cycle(P_PORTA_MODE), [&P] { return P.value(P_PORTA_MODE) > 0.5f ? 1.0f : 0.0f; }, 3, 0), P_PORTA_MODE)->ledAt = { 0, -26 };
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
            knob(fixed(base + 7), "semitone", x + 300, y0 + 215, KB, true, 1);
            knob(fixed(base + 4), "pulse width", x + 215, y0 + 92, KS, false, 1, -4.0f);
            knob(fixed(base + 5), "pwm", x + 172, y0 + 245, KS, false, 1, -4.0f);
            knob(fixed(base + 8), "cents", x + 205, y0 + 352, KM, true, 1);
            knob(fixed(base + 9), "fine", x + 400, y0 + 352, KM, true, 1);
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

    /* ================================================================ PRE FILTER MIX */
    {
        const float x = X_PRE, w = 220;
        field({ x, Y0, w, Y1 - Y0 }, 22.0f);
        tab(x + w * 0.5f, Y0 + 34, "PRE FILTER MIX", 1, true, { x, Y0, w, Y1 - Y0 });
        knob(fixed(P_MX_O1), "osc 1", x + 70, Y0 + 140, 56, false, 1);
        knob(fixed(P_MX_SUB1), "sub 1", x + 162, Y0 + 205, KS, false, 1, -4.0f);
        knob(fixed(P_MX_RING), "ring mod", x + 70, Y0 + 310, 56, false, 1);
        knob(fixed(P_MX_NOISE), "noise", x + 70, Y0 + 470, 56, false, 1);
        ledsInk(leds(fixed(P_NOISE_COLOR), { "white", "pink", "red" }, x + 120, Y0 + 418, false, 28.0f, 1), 1);
        knob(fixed(P_MX_O2), "osc 2", x + 70, Y0 + 630, 56, false, 1);
        knob(fixed(P_MX_SUB2), "sub 2", x + 162, Y0 + 695, KS, false, 1, -4.0f);
        knob(fixed(P_FEEDBACK), "feedback", x + 110, Y0 + 815, KS, false, 1, -4.0f);
    }

    /* ================================================================ the middle: EFFECTS, the LCD, its knobs, the programs, the ribbon */
    {
        const float x = X_MID, w = 660;
        sections.push_back({ { { x, Y0, w, Y1 - Y0 }, { x, Y0, w, Y1 - Y0 } }, { { x + w * 0.5f - 70, Y0 + 12, 140, 30 }, { x + w * 0.5f - 70, Y0 + 12, 140, 30 } }, "EFFECTS" });
        tab(x + w * 0.5f, Y0 + 30, "EFFECTS", 0);
        const char *fx[6] = { "on/off", "dist", "phaser", "chorus", "delay", "reverb" };
        const Page fp[6] = { PG_GLOBAL, PG_DIST, PG_PHASER, PG_CHORUS, PG_DELAY, PG_REVERB };
        const int mixp[6] = { P_FX_ON, P_DST_MIX, P_PH_MIX, P_CH_MIX, P_DL_MIX, P_RV_MIX };
        for (int k = 0; k < 6; k++) {
            float bx = x + 70 + 104.0f * (float)k;
            Button *b;
            if (k == 0) b = withParam(button("fx on", bx, Y0 + 100, fx[k], toggle(P_FX_ON), onoff(P_FX_ON), 0), P_FX_ON);
            else b = button(k == 4 ? "delay fx" : fx[k], bx, Y0 + 100, fx[k], [&S, p = fp[k]] { S.openPage(p); },
                            [&S, &P, p = fp[k], m = mixp[k]] { return S.page == p ? 1.0f : P.value(m) > 0.001f ? 0.3f : 0.0f; }, 0);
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
        /* the ribbon and its HOLD */
        const juce::Rectangle<float> rib(x + 30, Y0 + 700, w - 150, 70);
        ribbonR = { rib, rib + off };
        auto *rb = new Ribbon(S, P_RIBBON);
        owned.emplace_back(rb); addAndMakeVisible(rb); controls.push_back(rb);
        place(rb, rib.expanded(0, 6).toNearestInt());
        text(rib.getX() + 4, rib.getY() - 8, "ribbon", LS - 2.0f, 0, 0);
        button("hold", x + w - 62, Y0 + 735, "hold", [rb] { rb->hold = !rb->hold; if (!rb->hold) rb->setValue(0.0f); }, [rb] { return rb->hold ? 1.0f : 0.0f; }, 0)->ledAt = { 0, -27 };
        /* the brand: on two humps */
        brandR = { { x + 40, Y0 + 800, w - 80, 100 }, juce::Rectangle<float>(x + 40, Y0 + 800, w - 80, 100) + off };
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

    /* ================================================================ POST FILTER MIX */
    {
        const float x = X_POST, w = 210;
        field({ x, Y0, w, Y1 - Y0 }, 22.0f);
        tab(x + w * 0.5f, Y0 + 34, "POST FILTER MIX", 1, true, { x, Y0, w, Y1 - Y0 });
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
        const float x = X_ENV, w = 890, rh = 290;
        const char *nm[3] = { "ENV 1  PITCH", "ENV 2  FILTER", "ENV 3  AMP" };
        for (int e = 0; e < 3; e++) {
            const float y0 = Y0 + (rh + 15.0f) * (float)e;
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

    /* ================================================================ VOICE MIX */
    {
        const float x = X_VOICE, w = 180;
        field({ x, Y0, w, 720 }, 22.0f);
        tab(x + w * 0.5f, Y0 + 34, "VOICE MIX", 1, true, { x, Y0, w, Y1 - Y0 });
        knob(fixed(P_PAN), "pan", x + 90, Y0 + 150, KM, true, 1);
        knob(fixed(P_SPREAD), "spread", x + 90, Y0 + 310, KS, false, 1);
        knob(fixed(P_LEVEL), "level", x + 90, Y0 + 490, 84, false, 1);
        plaque = { { x + 90, Y0 + 830 }, c2(x + 90, Y0 + 830) };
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
    /* the names in their frames */
    for (auto &t : tabs) {
        auto r = t.r.at(k);
        auto c = ink(t.ink);
        g.setColour(c.withAlpha(0.9f)); g.drawRoundedRectangle(r, r.getHeight() * 0.5f, 2.0f);
        g.setFont(F.heading(24.0f));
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
    /* the brand: DROMEDAR on two humps, a line under them, what it is */
    {
        auto r = brandR.at(k);
        if (k) r = juce::Rectangle<float>(1840.0f, 1650.0f, 360.0f, 120.0f);
        const float cx = r.getCentreX(), by = r.getY() + 66.0f;
        auto bf = F.heading(k ? 54.0f : 58.0f).withExtraKerningFactor(0.16f);
        float bw = juce::GlyphArrangement::getStringWidth(bf, "DROMEDAR");
        juce::Path hump;
        float x0 = cx - bw * 0.5f, x1 = cx + bw * 0.5f, hy = by - 52.0f;
        hump.startNewSubPath(x0, hy + 6.0f);
        hump.cubicTo(x0 + bw * 0.12f, hy + 6.0f, x0 + bw * 0.16f, hy - 16.0f, x0 + bw * 0.3f, hy - 16.0f);
        hump.cubicTo(x0 + bw * 0.42f, hy - 16.0f, x0 + bw * 0.44f, hy + 2.0f, cx, hy + 2.0f);
        hump.cubicTo(x0 + bw * 0.56f, hy + 2.0f, x0 + bw * 0.58f, hy - 22.0f, x0 + bw * 0.71f, hy - 22.0f);
        hump.cubicTo(x0 + bw * 0.86f, hy - 22.0f, x0 + bw * 0.88f, hy + 6.0f, x1, hy + 6.0f);
        g.setColour(ink(0)); g.strokePath(hump, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setFont(bf);
        g.drawSingleLineText("DROMEDAR", (int)std::lround(x0), (int)std::lround(by));
        auto sf = F.print(17.0f).withExtraKerningFactor(0.22f);
        juce::String sub = "ANALOG POLYPHONIC SYNTHESIZER";
        float sw = juce::GlyphArrangement::getStringWidth(sf, sub);
        g.setFont(sf);
        g.drawSingleLineText(sub, (int)std::lround(cx - sw * 0.5f), (int)std::lround(by + 30.0f));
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
