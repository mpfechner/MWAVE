/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The fader page (as on JD-NEIN and SCHULTZ): FADERS swaps the panel for it, at the same size, PANEL swaps back. Every
 * parameter straight to hand, no pages - faders for values (drag, Shift: fine, double-click: its default, the wheel), LEDs
 * for a few choices (a click), small windows for long lists (a click: the list; the wheel: the next). Right-click: the
 * host's menu. The sections flow into as many rows as the window's width needs, each row spread to fill it. In the
 * panel's finish (light or dark). */
#include "PluginEditor.h"
#include "Art.h"
#include <cmath>

using namespace dr_ui;
using juce::Colour;

namespace {
/* the panel's metal and ink (the finish chosen), the LEDs' green, the windows' LCD blue */
const Colour C_LED(0xff8fe04a), C_VFD(0xffdfe6ff);
Colour inkOf(int finish) { return finish ? Colour(0xffd2cec4) : Colour(0xff1f2230); }
Colour titleOf(int finish) { return finish ? Colour(0xffd8b77a) : Colour(0xff232a56); }
Colour C_INK = Colour(0xff1f2230);
constexpr float FW = 64.0f, LW = 104.0f, SW = 150.0f, DWC = 720.0f;   /* a fader's column, an LED list's, a window's, the display's */
constexpr float UTOP = 12.0f, HEADH = 112.0f, BOTTOM = 26.0f, SIDE = 40.0f, GAP = 0.0f, GAPV = 0.0f;
juce::uint32 hashOf(const juce::String &s, int x, int y) { return (juce::uint32)s.hashCode() * 2654435761u ^ (juce::uint32)(x * 73856093 ^ y * 19349663); }
}

/* --------------------------------------------------------------------------------- controls --- */
void PFader::paint(juce::Graphics &g)
{
    auto t = track();
    float y = t.getBottom() - norm() * t.getHeight();
    float sc = juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    const juce::uint32 hs = hashOf(label, getX(), getY());
    if (bare) {
        /* the stem without its cap: a flat steel tab, a bit of grime at its foot */
        juce::Rectangle<float> st(t.getCentreX() - 4.5f, y - 13.0f, 9.0f, 26.0f);
        g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(st.translated(1.6f, 2.2f).expanded(1.0f), 1.5f);
        juce::ColourGradient m(Colour(0xff6c6f72), st.getX(), 0, Colour(0xff2a2c2e), st.getRight(), 0, false);
        m.addColour(0.35, Colour(0xffc9cdd0)); m.addColour(0.55, Colour(0xff8d9195));
        g.setGradientFill(m); g.fillRoundedRectangle(st, 1.2f);
        g.setColour(Colour(0x60000000)); g.drawRoundedRectangle(st, 1.2f, 0.8f);
        g.setColour(Colour(0x30ffffff)); g.drawLine(st.getX() + 2.0f, st.getY() + 3.0f, st.getX() + 2.0f, st.getBottom() - 3.0f, 0.7f);
        g.setColour(Colour(0x40281e0a)); g.fillRect(st.getX() + 1.0f, st.getBottom() - 5.0f, st.getWidth() - 2.0f, 4.0f);
        return;
    }
    /* no two caps sit quite the same: each a hair to one side and a little turned on its stem, some more than others;
       each worn its own way (how much it was used: a thumb's shine, grime in the grip, a chip) */
    juce::Random cr0((juce::int64)hs);
    const float jx = (cr0.nextFloat() - 0.5f) * 3.0f, jy = (cr0.nextFloat() - 0.5f) * 1.6f;
    const float tilt = (cr0.nextFloat() - 0.5f) * (cr0.nextFloat() < 0.25f ? 0.09f : 0.035f);
    const float use = std::pow(cr0.nextFloat(), 0.8f);
    auto img = dr_art::cap(hs, sc, (float)getX() + t.getCentreX(), (float)getY() + t.getCentreY());
    juce::Rectangle<float> cr(t.getCentreX() - dr_art::CAP_CX + jx, y - dr_art::CAP_CY + jy, dr_art::CAP_W, dr_art::CAP_H);
    juce::Graphics::ScopedSaveState ss(g);
    if (tilt != 0.0f) g.addTransform(juce::AffineTransform::rotation(tilt, cr.getCentreX(), cr.getCentreY()));
    g.drawImage(img, cr, juce::RectanglePlacement::stretchToFit);
    {
        /* a thumb's polish on the grip, as much as it was used; grime pressed into the grip's lower edge */
        const float tx = cr.getCentreX() + (cr0.nextFloat() - 0.5f) * 6.0f;
        juce::ColourGradient p(Colour(0xffffffff).withAlpha(0.03f + 0.12f * use), tx, cr.getY() + 18.0f, Colour(0x00ffffff), tx + 12.0f, cr.getY() + 18.0f, true);
        g.setGradientFill(p); g.fillEllipse(tx - 12.0f, cr.getY() + 13.0f, 24.0f, 10.0f);
        g.setColour(Colour(0xff2a2216).withAlpha(0.06f + 0.16f * use));
        g.fillRoundedRectangle(cr.getX() + dr_art::CAP_CX - 16.0f, cr.getY() + dr_art::CAP_CY + 7.0f, 32.0f, 2.2f, 1.0f);
        for (int i = 0; i < 3 + (int)(use * 6.0f); i++) {              /* (dust in the grip) */
            g.setColour(Colour(0xffd8d2c4).withAlpha(0.12f + 0.2f * cr0.nextFloat()));
            g.fillEllipse(cr.getX() + dr_art::CAP_CX - 16.0f + cr0.nextFloat() * 32.0f, cr.getY() + dr_art::CAP_CY - 6.0f + cr0.nextFloat() * 14.0f, 0.9f, 0.7f);
        }
        if (cr0.nextFloat() < 0.18f) {                                  /* (a small chip at a corner) */
            const float cx = cr0.nextFloat() < 0.5f ? cr.getX() + dr_art::CAP_CX - 17.5f : cr.getX() + dr_art::CAP_CX + 16.0f;
            g.setColour(Colour(0x50d0d0d0)); g.fillEllipse(cx, cr.getY() + dr_art::CAP_CY - 9.0f, 1.6f, 1.2f);
        }
    }
}
void PFader::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = norm(); begin(); }
void PFader::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick) return;
    float sens = track().getHeight() * (e.mods.isShiftDown() ? 5.0f : 1.0f);
    setNorm(startV - (float)e.getDistanceFromDragStartY() / sens);
}
void PFader::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void PFader::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void PFader::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    int i = index();
    auto k = dr_param_info(i)->kind;
    float step = (k == PK_CHOICE || k == PK_SWITCH) ? 1.0f / juce::jmax(1.0f, dr_param_max(i)) : 1.0f / 127.0f;
    begin(); setNorm(norm() + (w.deltaY > 0 ? step : -step)); end();
}

void PLeds::paint(juce::Graphics &g)
{
    int sel = (int)std::lround(value());
    g.setFont(Fonts::get().print(21.0f));
    for (int i = 0; i < names.size(); i++) {
        float y = PAD + 9.0f + ROW * (float)i;
        dr_art::led(g, { PAD + 9.0f, y }, 4.0f, C_LED, i == sel ? 1.0f : 0.0f);
        g.setColour(i == sel ? C_INK : C_INK.withAlpha(0.6f));
        g.drawText(names[i], juce::Rectangle<float>(PAD + 20.0f, y - 9.0f, (float)getWidth() - PAD - 20.0f, 18.0f), juce::Justification::centredLeft);
    }
}
void PLeds::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int i = juce::jlimit(0, names.size() - 1, (int)((e.position.y - PAD) / ROW));
    begin(); setValue((float)i); end();
    repaint();
}

void PSelect::paint(juce::Graphics &g)
{
    /* a small VFD window, set into the lacquer (its bezel black, a hair of light along its lower edge) */
    auto r = getLocalBounds().toFloat().reduced(3.0f);
    g.setColour(Colour(0x55000000)); g.fillRoundedRectangle(r.expanded(2.5f).translated(0, -0.8f), 4.0f);
    g.setColour(Colour(0x40fffff0)); g.drawLine(r.getX() + 3, r.getBottom() + 2.6f, r.getRight() - 3, r.getBottom() + 2.6f, 0.8f);
    g.setColour(Colour(0xff050507)); g.fillRoundedRectangle(r, 3.0f);
    juce::ColourGradient gl(Colour(0xff0b0d18), r.getX(), r.getY(), Colour(0xff06070c), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f);
    juce::String t = index() >= 0 ? drValueText(index(), value()) : juce::String();
    g.setFont(Fonts::get().text(19.0f));
    g.setColour(C_VFD.withAlpha(0.25f)); g.drawFittedText(t, r.reduced(9, 0).toNearestInt().translated(0, 1), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour(C_VFD); g.drawFittedText(t, r.reduced(9, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    juce::Path p; float x = r.getRight() - 12, y = r.getCentreY();
    p.addTriangle(x - 4, y - 2, x + 4, y - 2, x, y + 3);
    g.setColour(C_VFD.withAlpha(0.45f)); g.fillPath(p);
    juce::ColourGradient refl(Colour(0x14ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX(), r.getCentreY(), false);
    g.setGradientFill(refl); g.fillRoundedRectangle(r.reduced(2.0f), 2.0f);
}
void PSelect::mouseDown(const juce::MouseEvent &e)
{
    juce::PopupMenu m;
    if (hostMenu(e)) return;
    int p = index();
    if (p < 0) return;
    auto *d = dr_param_info(p);
    int cur = (int)std::lround(value());
    for (int i = 0; i < d->count; i++) m.addItem(i + 1, drValueText(p, (float)i), true, i == cur);
    juce::Component::SafePointer<PSelect> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [self](int r) {
        if (r <= 0 || !self) return;
        self->begin(); self->setValue((float)(r - 1)); self->end();
        self->repaint();
    });
}
void PSelect::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY == 0.0f) return;
    int d = w.deltaY > 0 ? -1 : 1;
    begin(); setValue(value() + (float)d); end();
    repaint();
}

/* ----------------------------------------------------------------------------------- layout --- */
Palette::Palette(Shell &s) : lcd(s), back("panel"), shell(s)
{
    addAndMakeVisible(lcd);
    back.onPress = [&s] { s.setPalette(false); };
    back.lit = [] { return 0.0f; };
    back.ledAt = {};
    addAndMakeVisible(back);
}

void Palette::layout(float width, float height)
{
    ctrls.clear(); bands.clear(); labels.clear(); slots.clear();
    bg = {}; bgScale = 0;
    w = width; h = height;
    /* the head: the name, the display (the same as the rack's: click for the programs, the wheel steps), PANEL, 4:3 */
    head = { SIDE, UTOP + 12.0f, w - 2 * SIDE, HEADH - 8.0f };
    {
        float bx = head.getRight() - 70.0f, by = head.getCentreY() - 12.0f;
        back.setBounds((int)(bx - 50), (int)(by - 50), 100, 100);
    }
    struct Col { int kind; std::function<int()> p; juce::String l; juce::StringArray names; std::function<int()> p2; juce::String l2; juce::StringArray names2;
        /* (an LED list with long names gets the room for them, instead of cutting them short) */
        float w() const {
            if (kind != 1) return kind == 0 ? FW : kind == 3 ? DWC : SW;
            int n = 0; for (auto &s : names) n = std::max(n, s.length()); for (auto &s : names2) n = std::max(n, s.length());
            return LW + 15.0f * (float)std::max(0, n - 7);
        } };
    auto F = [](int p, const char *l) { return Col{ 0, [p] { return p; }, l, {}, {}, {} }; };
    auto L = [](int p, const char *l, juce::StringArray n) { return Col{ 1, [p] { return p; }, l, std::move(n), {}, {} }; };
    /* two LED lists in one column, one under the other (the space under a short list was empty) */
    auto L2 = [](int p, const char *l, juce::StringArray n, int p2, const char *l2, juce::StringArray n2) {
        return Col{ 1, [p] { return p; }, l, std::move(n), [p2] { return p2; }, l2, std::move(n2) }; };
    const Col D{ 3, {}, {}, {}, {}, {} };                /* the display: as large as on the rack */
    auto Sl = [](int p, const char *l, int p2 = -1, const char *l2 = "") {
        return Col{ 2, [p] { return p; }, l, {}, p2 >= 0 ? std::function<int()>([p2] { return p2; }) : std::function<int()>(), l2 };
    };
    struct Sec { juce::String title; std::vector<Col> cols; float width() const {
        float x = 14.0f; for (auto &c : cols) x += c.w(); return x; } };
    std::vector<Sec> secs;
    const juce::StringArray OFFON{ "off", "on" };
    for (int o = 0; o < 2; o++) {
        const int b = o ? P_O2_SQR : P_O1_SQR;
        secs.push_back({ o ? "OSC 2" : "OSC 1", { L2(b, "sqr", OFFON, b + 2, "tri", OFFON), L2(b + 1, "saw", OFFON, b + 3, "sine", OFFON),
                         Sl(b + 6, "semitone"), F(b + 7, "cents"), F(b + 8, "fine"), F(b + 4, "width"), F(b + 5, "pwm"),
                         o ? F(P_O2_ENV1, "env 1") : F(P_O1_FM, "fm") } });
    }
    secs.insert(secs.begin(), Sec{ "DISPLAY", { D } });
    secs.push_back({ "SYNC / ENV 1", { L(P_SYNC, "sync", { "off", "hard", "soft" }), L(P_ENV1_DEST, "env 1 to", { "osc 1", "osc 2", "both" }) } });
    secs.push_back({ "SOURCES", { F(P_MX_O1, "osc 1"), F(P_MX_SUB1, "sub 1"), F(P_MX_RING, "ring"), F(P_MX_NOISE, "noise"),
                     L(P_NOISE_COLOR, "color", { "white", "pink", "red" }), F(P_MX_O2, "osc 2"), F(P_MX_O3, "osc3"), F(P_MX_SUB2, "sub 2"), F(P_FEEDBACK, "feedback") } });
    for (int f = 0; f < 2; f++) {
        const int b = f ? P_F2_FREQ : P_F1_FREQ;
        std::vector<Col> c = { F(b, "freq"), F(b + 1, "reso"), F(b + 2, "env 2"), F(b + 3, "key") };
        if (f) { c.push_back(L(P_F2_INPUT, "input", { "mix", "notch", "bp", "off" })); c.push_back(L(P_F_BYPASS, "bypass", OFFON)); }
        secs.push_back({ f ? "FILTER 2  24 dB" : "FILTER 1  12 dB", c });
    }
    secs.push_back({ "OUTPUT", { F(P_PF_F1LP, "f1 lp"), F(P_PF_F1HP, "f1 hp"), F(P_PF_F1BP, "f1 bp"), L(P_BP_INVERT, "bp inv", OFFON),
                     F(P_PF_F2LP, "f2 lp"), F(P_PF_PRE, "pre"), Sl(P_PF_SRC, "pre source") } });
    const char *EN[3] = { "ENV 1  PITCH", "ENV 2  FILTER", "ENV 3  AMP" };
    for (int e = 0; e < 3; e++) {
        const int b = P_E1_DELAY + DR_ENVP * e;
        secs.push_back({ EN[e], { F(b, "delay"), F(b + 1, "attack"), F(b + 2, "decay 1"), F(b + 3, "d2 lvl"), F(b + 4, "decay 2"), F(b + 5, "sustain"),
                         F(b + 6, "rel 1"), F(b + 7, "r2 lvl"), F(b + 8, "rel 2"), L(b + 9, "loop", OFFON), F(b + 10, "dynamics") } });
    }
    const int LB[3] = { P_L1_SHAPE, P_L2_SHAPE, P_L3_SHAPE };
    for (int l = 0; l < 3; l++) {
        std::vector<Col> c = { Sl(LB[l], "shape", LB[l] + 5, "target"), F(LB[l] + 1, "rate"), F(LB[l] + 4, "amount"), Sl(LB[l] + 2, "sync", LB[l] + 3, "trig") };
        if (l == 0) c.push_back(F(P_L1_DELAY, "delay"));
        secs.push_back({ "LFO " + juce::String(l + 1), c });
    }
    secs.push_back({ "S & H", { F(P_SH_RATE, "rate"), F(P_SH_SMOOTH, "smooth"), F(P_SH_AMT, "amount"), Sl(P_SH_DST, "target", P_SH_SYNC, "sync") } });
    std::vector<Col> mc;
    for (int k = 0; k < DR_NSLOT; k++) {
        mc.push_back(Sl(P_M1_SRC + 3 * k, ("mod " + juce::String(k + 1) + " from").toRawUTF8(), P_M1_DST + 3 * k, "to"));
        mc.push_back(F(P_M1_AMT + 3 * k, "amount"));
    }
    secs.push_back({ "MOD MATRIX", mc });
    secs.push_back({ "VOICE", { L(P_KBD_MODE, "mode", { "poly", "mono", "unison" }), Sl(P_UNI_VOICES, "unison voices", P_VOICES, "voices"), F(P_UNI_DETUNE, "detune"),
                     L2(P_PORTA_ON, "porta", OFFON, P_PORTA_MODE, "porta mode", { "always", "legato" }), F(P_PORTA_TIME, "time"),
                     F(P_LEVEL, "level"), F(P_PAN, "pan"), F(P_SPREAD, "spread") } });
    secs.push_back({ "ARPEGGIATOR", { L(P_ARP_ON, "arp", OFFON), Sl(P_ARP_MODE, "mode", P_ARP_PATTERN, "pattern"), Sl(P_ARP_DIV, "division", P_ARP_RANGE, "range"),
                     F(P_ARP_GATE, "gate"), F(P_ARP_TEMPO, "tempo"), L2(P_ARP_SYNC, "host", OFFON, P_ARP_HOLD, "hold", OFFON) } });
    secs.push_back({ "EFFECTS", { L(P_FX_ON, "effects", OFFON), Sl(P_DST_TYPE, "distortion", P_CH_MODE, "chorus"), F(P_DST_DRIVE, "drive"), F(P_DST_MIX, "dist"),
                     F(P_PH_RATE, "ph rate"), F(P_PH_MIX, "phaser"), F(P_CH_RATE, "ch rate"), F(P_CH_MIX, "chorus"), Sl(P_DL_SYNC, "delay sync", P_DL_RTIME, "r time"),
                     L2(P_DL_PING, "delay mode", { "stereo", "ping-pong", "pong-ping" }, P_DL_MONO, "mono", OFFON),
                     F(P_DL_TIME, "time"), F(P_DL_FB, "fdbk"), F(P_DL_MIX, "delay"), F(P_RV_SIZE, "size"), F(P_RV_DAMP, "damp"), F(P_RV_MIX, "reverb") } });

    /* the sections into rows (each as wide as the window lets it), each row spread to fill its width */
    const float avail = w - 2 * SIDE;
    std::vector<std::vector<size_t>> rows(1);
    float used = 0;
    for (size_t i = 0; i < secs.size(); i++) {
        float sw = secs[i].width();
        if (!rows.back().empty() && used + GAP + sw > avail) { rows.emplace_back(); used = 0; }
        used += (rows.back().empty() ? 0 : GAP) + sw;
        rows.back().push_back(i);
    }
    /* the rows share what the head leaves; in each: the title, the controls, their names at the bottom */
    float y = head.getBottom();
    const float rowH = (h - BOTTOM - y) / (float)rows.size();
    const float fh = juce::jlimit(100.0f, 300.0f, rowH - 104.0f);   /* (the faders take the height there is: long throws) */
    for (auto &row : rows) {
        float total = -GAP;
        for (auto i : row) total += secs[i].width() + GAP;
        float stretch = (avail - (float)(row.size() - 1) * GAP) / (total - (float)(row.size() - 1) * GAP);
        float x = SIDE;
        for (auto i : row) {
            auto &sc = secs[i];
            float sw = sc.width() * stretch;
            bands.push_back({ { x, y, sw, rowH }, sc.title });
            float cx = x + 7.0f * stretch, cy = y + 46.0f;
            for (auto &c : sc.cols) {
                float cw = c.w() * stretch;
                if (c.kind == 0) {
                    auto f = std::make_unique<PFader>(shell, c.p, c.l);
                    /* two caps went missing over the years */
                    f->bare = (sc.title == "OSC 2" && c.l == "fine") || (sc.title == "EFFECTS" && c.l == "ph rate");
                    f->setBounds((int)std::lround(cx + cw * 0.5f - FW * 0.5f), (int)cy, (int)FW, (int)fh);
                    slots.push_back(f->track().translated((float)f->getX(), (float)f->getY()).expanded(0.0f, 6.0f));
                    labels.push_back({ { cx + cw * 0.5f, cy + fh + 36.0f }, c.l });
                    addAndMakeVisible(*f); ctrls.push_back(std::move(f));
                } else if (c.kind == 1) {
                    auto l = std::make_unique<PLeds>(shell, c.p(), c.l, c.names);
                    l->setBounds((int)(cx + 4 - PLeds::PAD), (int)(cy + 32 - PLeds::PAD), (int)(cw - 6 + PLeds::PAD), (int)(PLeds::ROW * (float)c.names.size() + 4 + 2 * PLeds::PAD));
                    labels.push_back({ { cx + cw * 0.5f, cy + 16.0f }, c.l });
                    const int below = l->getBottom();
                    addAndMakeVisible(*l); ctrls.push_back(std::move(l));
                    if (c.p2) {
                        auto l2 = std::make_unique<PLeds>(shell, c.p2(), c.l2, c.names2);
                        l2->setBounds((int)(cx + 4 - PLeds::PAD), below + 40 - (int)PLeds::PAD, (int)(cw - 6 + PLeds::PAD), (int)(PLeds::ROW * (float)c.names2.size() + 4 + 2 * PLeds::PAD));
                        labels.push_back({ { cx + cw * 0.5f, (float)below + 26.0f }, c.l2 });
                        addAndMakeVisible(*l2); ctrls.push_back(std::move(l2));
                    }
                } else if (c.kind == 3) {
                    /* the display, centred in its band: the width there is, at the LCD's own proportions */
                    float vw = cw - 60.0f, vh = vw * (float)Lcd::DH / (float)Lcd::DW;
                    if (vh > rowH - 80.0f) { vh = rowH - 80.0f; vw = vh * (float)Lcd::DW / (float)Lcd::DH; }
                    lcd.setBounds((int)std::lround(cx + cw * 0.5f - vw * 0.5f), (int)std::lround(y + 44.0f + (rowH - 44.0f - vh) * 0.5f), (int)vw, (int)vh);
                } else if (c.kind == 2) {
                    auto s1 = std::make_unique<PSelect>(shell, c.p, c.l);
                    s1->setBounds((int)(cx + 6), (int)(cy + 30), (int)(cw - 14), 44);
                    labels.push_back({ { cx + cw * 0.5f, cy + 16.0f }, c.l });
                    addAndMakeVisible(*s1); ctrls.push_back(std::move(s1));
                    if (c.p2) {
                        auto s2 = std::make_unique<PSelect>(shell, c.p2, c.l2);
                        s2->setBounds((int)(cx + 6), (int)(cy + 124), (int)(cw - 14), 44);
                        labels.push_back({ { cx + cw * 0.5f, cy + 110.0f }, c.l2 });
                        addAndMakeVisible(*s2); ctrls.push_back(std::move(s2));
                    }
                }
                cx += cw;
            }
            x += sw + GAP;
        }
        y += rowH + GAPV;
    }
    setSize((int)w, (int)h);
}

void Palette::paint(juce::Graphics &g)
{
    float sc = juce::jlimit(1.0f, 2.5f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f);
    const int fin = shell.finish();
    C_INK = inkOf(fin);
    if (!bg.isValid() || bgScale < sc - 0.01f || bgFinish != fin) {
        bgFinish = fin;
        /* a second rack unit under the first: the same lime lacquer with its metal flake, the lamp further away; where
           hands go to the faders, a little polish and a fingerprint or two (never on a cap: the caps are drawn on top) */
        const float top = UTOP;
        auto L = dr_art::LAMP; L.ly -= top; L.vy -= top;
        std::vector<juce::Rectangle<float>> wear;
        std::vector<dr_art::Print> prints;
        for (size_t k = 0; k < bands.size(); k += 3) wear.push_back(bands[k].r.reduced(bands[k].r.getWidth() * 0.3f, 60.0f).translated(0.0f, -top));
        for (size_t k = 1; k < bands.size(); k += 4)
            prints.push_back({ { bands[k].r.getCentreX() + 30.0f, bands[k].r.getBottom() - 30.0f - top }, 8.5f, 0.3f * (float)k, (juce::uint32)(40 + k) });
        const float uh = h - top;
        auto coat = dr_art::coat((int)w, (int)uh, sc, fin, 0x7B3u, L, wear, prints, {}, nullptr);
        bg = juce::Image(juce::Image::RGB, (int)std::lround(w * sc), (int)std::lround(h * sc), false);
        juce::Graphics b(bg);
        b.addTransform(juce::AffineTransform::scale(sc));
        b.fillAll(Colour(0xff0a0a0b));
        juce::Path unit;
        unit.addRoundedRectangle(2.0f, top, w - 4.0f, uh - 6.0f, 7.0f);
        {
            juce::Graphics::ScopedSaveState ss(b);
            b.reduceClipRegion(unit);
            b.drawImage(coat, { 0, top, w, uh });
        }
        b.setColour(Colour(0x55fffff0)); b.drawLine(10, top + 1.2f, w - 10, top + 1.2f, 1.2f);
        b.setColour(Colour(0x90000000)); b.strokePath(unit, juce::PathStrokeType(1.6f));
        dr_art::scratch(b, { w - 72, top + uh - 92 }, 0.3f, 20, 0.2f, 0.45f, 0x61u);
        /* years of use: the lacquer chipped at a few frame corners, a scratch here and there where a cap was pushed past */
        juce::Random rnd(0x5EEDu);
        for (size_t k = 0; k < bands.size(); k++) {
            if (k % 3 == 1) {
                /* (a small bite at a frame's corner, under the frame's black line) */
                const int cn = (int)((k / 3) % 4);
                auto r = bands[k].r;
                float cw = 16.0f + 10.0f * rnd.nextFloat(), chh = 12.0f + 8.0f * rnd.nextFloat();
                juce::Rectangle<float> cr(cn & 1 ? r.getRight() - cw : r.getX(), cn & 2 ? r.getBottom() - chh : r.getY(), cw, chh);
                dr_art::chip(b, cr, cn, (juce::uint32)(0xC10u + k));
            }
            if (k % 4 == 2) dr_art::scratch(b, { bands[k].r.getX() + bands[k].r.getWidth() * (0.25f + 0.5f * rnd.nextFloat()), bands[k].r.getBottom() - 40.0f },
                                             -0.2f + 0.4f * rnd.nextFloat(), 18.0f + 30.0f * rnd.nextFloat(), 0.15f, 0.35f, (juce::uint32)(0x5C0u + k));
        }
        /* years on the whole surface: fine scratches mostly along the grain, dull scuffs, and a light dust (between the
           parts: the faders are drawn over this; the display's glass is kept clean of it) */
        {
            juce::Random wr(0x0A5E7u);
            const auto keep = lcd.getBounds().toFloat().expanded(14.0f);
            for (int i = 0; i < 90; i++) {
                const float x = wr.nextFloat() * w, y = top + wr.nextFloat() * (h - top);
                if (keep.contains(x, y)) continue;
                const float len = 6.0f + 50.0f * wr.nextFloat() * wr.nextFloat(), ang = (wr.nextFloat() - 0.5f) * (wr.nextFloat() < 0.75f ? 0.3f : 2.6f);
                const float dx = std::cos(ang) * len, dy = std::sin(ang) * len;
                b.setColour(juce::Colours::white.withAlpha((fin ? 0.03f : 0.06f) + 0.05f * wr.nextFloat()));
                b.drawLine(x, y, x + dx, y + dy, 0.5f + 0.5f * wr.nextFloat());
                b.setColour(juce::Colours::black.withAlpha(0.03f + 0.03f * wr.nextFloat()));
                b.drawLine(x + 0.5f, y + 0.8f, x + dx + 0.5f, y + dy + 0.8f, 0.5f);
            }
            for (int i = 0; i < 9; i++) {
                const float cx = wr.nextFloat() * w, cy = top + wr.nextFloat() * (h - top), rx = 50.0f + 90.0f * wr.nextFloat(), ry = rx * (0.3f + 0.3f * wr.nextFloat());
                juce::ColourGradient rub(juce::Colours::black.withAlpha(fin ? 0.03f : 0.022f), cx, cy, juce::Colours::transparentBlack, cx + rx, cy, true);
                b.setGradientFill(rub); b.fillEllipse(cx - rx, cy - ry, rx * 2.0f, ry * 2.0f);
            }
            for (int i = 0; i < 1400; i++) {
                const float x = wr.nextFloat() * w, y = top + wr.nextFloat() * (h - top);
                if (keep.contains(x, y)) continue;
                const float s = wr.nextFloat() < 0.92f ? 0.5f + 0.6f * wr.nextFloat() : 1.1f + 1.0f * wr.nextFloat();
                b.setColour((wr.nextFloat() < 0.75f ? Colour(0xffe8e2d4) : Colour(0xff4a4236)).withAlpha(0.10f + 0.18f * wr.nextFloat()));
                b.fillEllipse(x, y, s, s * (0.6f + 0.6f * wr.nextFloat()));
            }
        }
        /* the sections: framed in black like the rack's, their names in their colour */
        for (auto &bd : bands) {
            auto r = bd.r;
            b.setColour(C_INK.withAlpha(0.7f)); b.drawRoundedRectangle(r.reduced(4.0f), 14.0f, 2.0f);
            b.setColour(Colour(0x1effffe0)); b.drawLine(r.getX() + 3, r.getBottom() + 1.8f, r.getRight() - 3, r.getBottom() + 1.8f, 0.6f);
            auto f = Fonts::get().heading(30.0f);
            b.setFont(f);
            b.setColour(Colour(0x22000000)); b.drawSingleLineText(bd.title, (int)(r.getX() + 18.5f), (int)(r.getY() + 37.6f));
            b.setColour(fin ? titleOf(fin) : C_INK); b.drawSingleLineText(bd.title, (int)(r.getX() + 18), (int)(r.getY() + 37));
        }
        /* the head: framed like a section; the name left, the display's bezel, the buttons' names */
        {
            auto r = head;
            b.setColour(C_INK.withAlpha(0.7f)); b.drawRoundedRectangle(r.reduced(4.0f), 14.0f, 2.0f);
            auto hf = Fonts::get().heading(40.0f);
            b.setFont(hf);
            b.setColour(Colour(0x22000000)); b.drawSingleLineText("MWave", (int)(r.getX() + 30.6f), (int)(r.getCentreY() + 6.6f));
            b.setColour(C_INK); b.drawSingleLineText("MWave", (int)(r.getX() + 30), (int)(r.getCentreY() + 6));
            auto pf = Fonts::get().print(17.0f);
            b.setFont(pf);
            b.setColour(C_INK.withAlpha(0.8f));
            b.drawSingleLineText("fader page", (int)(r.getX() + 32), (int)(r.getCentreY() + 32));
            dr_art::recess(b, lcd.getBounds().toFloat().expanded(9.0f, 8.0f), 6.0f, 5.0f);
            b.setColour(Colour(0xff0b0c0a)); b.fillRoundedRectangle(lcd.getBounds().toFloat().expanded(5.0f, 4.0f), 3.0f);
            for (auto *bt : { &back }) {
                auto c = bt->getBounds().toFloat().getCentre();
                float tw = juce::GlyphArrangement::getStringWidth(pf, bt->name);
                b.setColour(C_INK); b.drawSingleLineText(bt->name, (int)std::lround(c.x - tw * 0.5f), (int)std::lround(c.y + 44.0f));
            }
        }
        if (!bands.empty()) {
            auto all = bands.front().r;
            for (auto &bd : bands) all = all.getUnion(bd.r);
            juce::ignoreUnused(all);
        }
        /* each fader's slot: cut into the lacquer, its scale printed beside it in the section's colour, rubbed thin
           where the thumbs go (the middle) and the lacquer by the slot's ends dulled */
        for (size_t k = 0; k < slots.size(); k++) {
            auto s = slots[k];
            dr_art::recess(b, s.expanded(2.5f, 1.5f), 3.0f, 3.0f);
            dr_art::sliderSlot(b, s);
            Colour c = C_INK;
            const float worn = 0.55f + 0.45f * rnd.nextFloat();
            for (int q = 0; q <= 10; q++) {
                float yy = s.getY() + 6.0f + (s.getHeight() - 12.0f) * (float)q / 10.0f;
                float len = (q % 5 == 0) ? 10.0f : 6.0f;
                float a = (q >= 3 && q <= 7) ? worn * (0.75f + 0.25f * rnd.nextFloat()) : 0.9f + 0.1f * rnd.nextFloat();
                b.setColour(Colour(0x22000000).withMultipliedAlpha(a)); b.drawLine(s.getX() - 6.0f - len + 0.4f, yy + 0.6f, s.getX() - 6.0f + 0.4f, yy + 0.6f, 1.4f);
                b.setColour(c.withAlpha(a)); b.drawLine(s.getX() - 6.0f - len, yy, s.getX() - 6.0f, yy, (q % 5 == 0) ? 1.8f : 1.2f);
            }
            if (k % 5 == 3) {
                /* a cap's edge dragged over the lacquer beside the slot */
                float yy = s.getY() + s.getHeight() * (0.3f + 0.4f * rnd.nextFloat());
                b.setColour(Colour(0x16ffffff)); b.drawLine(s.getRight() + 5.0f, yy, s.getRight() + 13.0f, yy + 2.0f, 0.8f);
                b.setColour(Colour(0x12000000)); b.drawLine(s.getRight() + 5.0f, yy + 0.8f, s.getRight() + 13.0f, yy + 2.8f, 0.6f);
            }
            /* grime in the slot's ends */
            b.setColour(Colour(0x24301e08));
            b.fillEllipse(s.getCentreX() - 4.0f, s.getBottom() - 6.0f, 8.0f, 5.0f);
        }
        /* the print */
        auto f = Fonts::get().print(17.0f);
        b.setFont(f);
        for (auto &l : labels) {
            float tw = juce::GlyphArrangement::getStringWidth(f, l.s);
            b.setColour(Colour(0x22000000)); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f + 0.5f), (int)std::lround(l.at.y + 0.6f));
            b.setColour(C_INK); b.drawSingleLineText(l.s, (int)std::lround(l.at.x - tw * 0.5f), (int)std::lround(l.at.y));
        }
        bgScale = sc;
    }
    g.drawImage(bg, { 0, 0, w, h });
}

void Palette::tick()
{
    lcd.refresh();
    back.refresh();
    for (auto &c : ctrls) {
        if (c->changed()) c->repaint();
    }
}
