/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* What the panel's parts do: the fonts, the controls (knobs, keys with their LEDs, LED lists, the ribbon), the graphic
 * LCD and its pages, the programs (the list, stepping, STORE, COMPARE), the finishes, the window (its size kept). */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include <cmath>

using namespace dr_ui;
using juce::Colour;

namespace {
constexpr float PI = 3.14159265f;
/* the LCD's font: 5 x 7 dots, ASCII 32 .. 126, a column a byte, the top dot the lowest bit */
const uint8_t F57[95][5] = {
    { 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x5F, 0x00, 0x00 }, { 0x00, 0x07, 0x00, 0x07, 0x00 }, { 0x14, 0x7F, 0x14, 0x7F, 0x14 },
    { 0x24, 0x2A, 0x7F, 0x2A, 0x12 }, { 0x23, 0x13, 0x08, 0x64, 0x62 }, { 0x36, 0x49, 0x56, 0x20, 0x50 }, { 0x00, 0x08, 0x07, 0x03, 0x00 },
    { 0x00, 0x1C, 0x22, 0x41, 0x00 }, { 0x00, 0x41, 0x22, 0x1C, 0x00 }, { 0x2A, 0x1C, 0x7F, 0x1C, 0x2A }, { 0x08, 0x08, 0x3E, 0x08, 0x08 },
    { 0x00, 0x80, 0x70, 0x30, 0x00 }, { 0x08, 0x08, 0x08, 0x08, 0x08 }, { 0x00, 0x00, 0x60, 0x60, 0x00 }, { 0x20, 0x10, 0x08, 0x04, 0x02 },
    { 0x3E, 0x51, 0x49, 0x45, 0x3E }, { 0x00, 0x42, 0x7F, 0x40, 0x00 }, { 0x72, 0x49, 0x49, 0x49, 0x46 }, { 0x21, 0x41, 0x49, 0x4D, 0x33 },
    { 0x18, 0x14, 0x12, 0x7F, 0x10 }, { 0x27, 0x45, 0x45, 0x45, 0x39 }, { 0x3C, 0x4A, 0x49, 0x49, 0x31 }, { 0x41, 0x21, 0x11, 0x09, 0x07 },
    { 0x36, 0x49, 0x49, 0x49, 0x36 }, { 0x46, 0x49, 0x49, 0x29, 0x1E }, { 0x00, 0x00, 0x14, 0x00, 0x00 }, { 0x00, 0x40, 0x34, 0x00, 0x00 },
    { 0x00, 0x08, 0x14, 0x22, 0x41 }, { 0x14, 0x14, 0x14, 0x14, 0x14 }, { 0x00, 0x41, 0x22, 0x14, 0x08 }, { 0x02, 0x01, 0x59, 0x09, 0x06 },
    { 0x3E, 0x41, 0x5D, 0x59, 0x4E }, { 0x7C, 0x12, 0x11, 0x12, 0x7C }, { 0x7F, 0x49, 0x49, 0x49, 0x36 }, { 0x3E, 0x41, 0x41, 0x41, 0x22 },
    { 0x7F, 0x41, 0x41, 0x41, 0x3E }, { 0x7F, 0x49, 0x49, 0x49, 0x41 }, { 0x7F, 0x09, 0x09, 0x09, 0x01 }, { 0x3E, 0x41, 0x41, 0x51, 0x73 },
    { 0x7F, 0x08, 0x08, 0x08, 0x7F }, { 0x00, 0x41, 0x7F, 0x41, 0x00 }, { 0x20, 0x40, 0x41, 0x3F, 0x01 }, { 0x7F, 0x08, 0x14, 0x22, 0x41 },
    { 0x7F, 0x40, 0x40, 0x40, 0x40 }, { 0x7F, 0x02, 0x1C, 0x02, 0x7F }, { 0x7F, 0x04, 0x08, 0x10, 0x7F }, { 0x3E, 0x41, 0x41, 0x41, 0x3E },
    { 0x7F, 0x09, 0x09, 0x09, 0x06 }, { 0x3E, 0x41, 0x51, 0x21, 0x5E }, { 0x7F, 0x09, 0x19, 0x29, 0x46 }, { 0x26, 0x49, 0x49, 0x49, 0x32 },
    { 0x03, 0x01, 0x7F, 0x01, 0x03 }, { 0x3F, 0x40, 0x40, 0x40, 0x3F }, { 0x1F, 0x20, 0x40, 0x20, 0x1F }, { 0x3F, 0x40, 0x38, 0x40, 0x3F },
    { 0x63, 0x14, 0x08, 0x14, 0x63 }, { 0x03, 0x04, 0x78, 0x04, 0x03 }, { 0x61, 0x59, 0x49, 0x4D, 0x43 }, { 0x00, 0x7F, 0x41, 0x41, 0x41 },
    { 0x02, 0x04, 0x08, 0x10, 0x20 }, { 0x00, 0x41, 0x41, 0x41, 0x7F }, { 0x04, 0x02, 0x01, 0x02, 0x04 }, { 0x40, 0x40, 0x40, 0x40, 0x40 },
    { 0x00, 0x03, 0x07, 0x08, 0x00 }, { 0x20, 0x54, 0x54, 0x78, 0x40 }, { 0x7F, 0x28, 0x44, 0x44, 0x38 }, { 0x38, 0x44, 0x44, 0x44, 0x28 },
    { 0x38, 0x44, 0x44, 0x28, 0x7F }, { 0x38, 0x54, 0x54, 0x54, 0x18 }, { 0x00, 0x08, 0x7E, 0x09, 0x02 }, { 0x18, 0xA4, 0xA4, 0x9C, 0x78 },
    { 0x7F, 0x08, 0x04, 0x04, 0x78 }, { 0x00, 0x44, 0x7D, 0x40, 0x00 }, { 0x20, 0x40, 0x40, 0x3D, 0x00 }, { 0x7F, 0x10, 0x28, 0x44, 0x00 },
    { 0x00, 0x41, 0x7F, 0x40, 0x00 }, { 0x7C, 0x04, 0x78, 0x04, 0x78 }, { 0x7C, 0x08, 0x04, 0x04, 0x78 }, { 0x38, 0x44, 0x44, 0x44, 0x38 },
    { 0xFC, 0x18, 0x24, 0x24, 0x18 }, { 0x18, 0x24, 0x24, 0x18, 0xFC }, { 0x7C, 0x08, 0x04, 0x04, 0x08 }, { 0x48, 0x54, 0x54, 0x54, 0x24 },
    { 0x04, 0x04, 0x3F, 0x44, 0x24 }, { 0x3C, 0x40, 0x40, 0x20, 0x7C }, { 0x1C, 0x20, 0x40, 0x20, 0x1C }, { 0x3C, 0x40, 0x30, 0x40, 0x3C },
    { 0x44, 0x28, 0x10, 0x28, 0x44 }, { 0x4C, 0x90, 0x90, 0x90, 0x7C }, { 0x44, 0x64, 0x54, 0x4C, 0x44 }, { 0x00, 0x08, 0x36, 0x41, 0x00 },
    { 0x00, 0x00, 0x77, 0x00, 0x00 }, { 0x00, 0x41, 0x36, 0x08, 0x00 }, { 0x02, 0x01, 0x02, 0x04, 0x02 },
};
float physScale(juce::Graphics &g) { return juce::jlimit(1.0f, 3.0f, std::ceil(g.getInternalContext().getPhysicalPixelScaleFactor() * 2.0f) / 2.0f); }
const Colour LED_ON(0xff8fe04a);             /* (the keys' LEDs: a warm green) */
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->label = juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
        fonts->title = juce::Typeface::createSystemTypefaceFor(BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
        fonts->ui = juce::Typeface::createSystemTypefaceFor(BinaryData::BarlowCondensedSemiBold_ttf, BinaryData::BarlowCondensedSemiBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::AnonymousProBold_ttf, BinaryData::AnonymousProBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
UiResources::~UiResources() { Fonts::release(); dr_art::releaseCaches(); dr_art::releaseMaterialCaches(); releasePanelImages(); }
/* (one factor for all the panel's print: it has to read on a 1080p screen, the long top at about half its size) */
constexpr float PRINT = 1.0f;
juce::Font Fonts::print(float h) const { return juce::Font(juce::FontOptions(title).withHeight(h * PRINT)).withExtraKerningFactor(0.02f); }
juce::Font Fonts::heading(float h) const { return juce::Font(juce::FontOptions(title).withHeight(h)).withExtraKerningFactor(0.04f); }
juce::Font Fonts::text(float h) const { return juce::Font(juce::FontOptions(ui).withHeight(h)).withExtraKerningFactor(0.03f); }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Shell &s, std::function<int()> t, juce::String l) : label(std::move(l)), target(std::move(t)), shell(s) {}

float Control::value() const { int i = index(); return i >= 0 ? shell.proc.value(i) : 0.0f; }
float Control::norm() const
{
    int i = index();
    if (i < 0) return 0.0f;
    float m = dr_param_max(i);
    return m > 0 ? value() / m : 0.0f;
}
void Control::setValue(float v)
{
    int i = index();
    if (i < 0) return;
    shell.proc.setValue(i, v);
    shell.touched(i);
}
void Control::setNorm(float f)
{
    int i = index();
    if (i < 0) return;
    f = juce::jlimit(0.0f, 1.0f, f);
    float m = dr_param_max(i);
    auto k = dr_param_info(i)->kind;
    setValue(k == PK_CHOICE || k == PK_SWITCH ? std::round(f * m) : f * m);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    shell.showHostMenu(index());
    return true;
}
void Control::begin()
{
    gestureParam = index();
    if (gestureParam >= 0) {
        shell.proc.param(gestureParam)->beginChangeGesture();
        shell.touched(gestureParam);
    }
}
void Control::end()
{
    if (gestureParam >= 0) shell.proc.param(gestureParam)->endChangeGesture();
    gestureParam = -1;
}
bool Control::changed()
{
    float v = value();
    int i = index();
    if (v == drawn && i == drawnIndex) return false;
    drawn = v; drawnIndex = i;
    return true;
}
void Control::resetToDefault()
{
    int i = index();
    if (i < 0) return;
    auto *p = shell.proc.param(i);
    begin();
    setValue(p->convertFrom0to1(p->getDefaultValue()));
    end();
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Shell &s, std::function<int()> t, juce::String l, float d)
    : Control(s, std::move(t), std::move(l)), diameter(d), seed((juce::uint32)label.hashCode() * 2654435761u) {}

void Knob::paint(juce::Graphics &g)
{
    float sc = physScale(g);
    auto img = dr_art::capKnob(diameter, seed, sc, wear, big);
    float size = diameter + 34.0f;
    float ox = ((float)getWidth() - size) * 0.5f, oy = ((float)getHeight() - size) * 0.5f;
    g.drawImage(img, juce::Rectangle<float>(ox, oy, size, size));
    const bool dead = index() < 0;
    /* the line: white, on the skirt from the cap's edge to the rim (a little worn); a dot on the cap's edge */
    float c = (float)getWidth() * 0.5f, cy = (float)getHeight() * 0.5f, R = diameter * 0.5f, Rc = R * (big ? 0.6f : 0.64f);
    float a = (-0.75f + 1.5f * norm()) * PI;
    float sx = std::sin(a), syy = -std::cos(a);
    if (dead) return;
    /* the pointer as on the original: a small white dot on the skirt's top, just outside the cap (paint, a little
       worn, sunk into the flute's top) */
    const float pr = Rc + (R - Rc) * 0.32f, dot = juce::jmax(1.8f, R * (big ? 0.07f : 0.095f));
    const float px = c + sx * pr, py = cy + syy * pr;
    g.setColour(Colour(0x90000000));
    g.fillEllipse(px - dot + 0.4f, py - dot + 0.7f, dot * 2.0f, dot * 2.0f);
    g.setColour(Colour(0xfff3f1ea).withAlpha(0.95f - 0.3f * wear));
    g.fillEllipse(px - dot, py - dot, dot * 2.0f, dot * 2.0f);
    g.setColour(Colour(0x55ffffff));
    g.fillEllipse(px - dot * 0.55f, py - dot * 0.7f, dot * 0.7f, dot * 0.55f);
}
void Knob::mouseDown(const juce::MouseEvent &e)
{
    if (index() < 0) return;
    if (hostMenu(e)) return;
    startV = norm(); begin();
}
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (index() < 0 || menuClick) return;
    float range = e.mods.isShiftDown() ? 1400.0f : 300.0f;
    setNorm(startV + (float)(e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e) { if (!e.mods.isPopupMenu()) resetToDefault(); }
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    int i = index();
    if (i < 0) return;
    float m = dr_param_max(i);
    auto k = dr_param_info(i)->kind;
    float step = (k == PK_CHOICE || k == PK_SWITCH) ? 1.0f / juce::jmax(1.0f, m) : 1.0f / 127.0f;
    begin(); setNorm(norm() + (w.deltaY > 0 ? step : -step) * (std::abs(w.deltaY) > 0.3f ? 3.0f : 1.0f)); end();
}

/* ----------------------------------------------------------------------------------- button --- */
void Button::paint(juce::Graphics &g)
{
    auto b = getLocalBounds().toFloat();
    float l = lit ? lit() : 0.0f;
    shown = l; shownLatch = latched && latched();
    if (ledAt.x != 0.0f || ledAt.y != 0.0f) dr_art::led(g, b.getCentre() + ledAt, 4.6f, red ? Colour(0xffff3a24) : LED_ON, l);
    dr_art::roundKey(g, b.getCentre(), R, down || shownLatch, seed, grey, wear);
    if (shownLatch) {   /* (held down: sunk deeper, in the shade of its collar) */
        juce::ColourGradient sh(Colour(0x70000000), b.getCentreX(), b.getCentreY() - R, Colour(0x30000000), b.getCentreX(), b.getCentreY() + R, false);
        g.setGradientFill(sh); g.fillEllipse(b.getCentreX() - R + 1.0f, b.getCentreY() - R + 1.7f, R * 2 - 2, R * 2 - 2);
    }
    if (red) {
        /* (STORE: a red cap) */
        g.setColour(Colour(0x90a3140c)); g.fillEllipse(b.getCentreX() - R + 1.5f, b.getCentreY() - R + 1.5f + (down ? 0.7f : 0.0f), R * 2 - 3, R * 2 - 3);
    }
}
bool Button::refresh()
{
    float l = lit ? lit() : 0.0f;
    if (std::abs(l - shown) < 0.01f && (latched && latched()) == shownLatch) return false;
    repaint();
    return true;
}
void Button::mouseDown(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) {
        if (onRightClick) onRightClick(*this);
        else if (param) if (auto *sh = findParentComponentOfClass<Shell>()) sh->showHostMenu(param());
        return;
    }
    down = true; repaint();
    if (onPress) onPress();
}
void Button::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* ---------------------------------------------------------------------------------- LED list --- */
void LedList::paint(juce::Graphics &g)
{
    int sel = (int)std::lround(value());
    auto f = Fonts::get().print(21.0f);                 /* (readable at a glance, as the rest of the print) */
    g.setFont(f);
    for (int i = 0; i < names.size(); i++) {
        int v = map ? map((float)i) : i;
        bool on = v == sel;
        juce::Point<float> c = across ? juce::Point<float>(step * 0.5f + step * (float)i, 12.0f) : juce::Point<float>(12.0f, step * 0.5f + step * (float)i);
        dr_art::led(g, c, 4.6f, LED_ON, on ? 1.0f : 0.0f);
        g.setColour(ink.withAlpha(on ? 1.0f : 0.85f));
        if (across) g.drawText(names[i], juce::Rectangle<float>(c.x - step * 0.5f, 22.0f, step, 24.0f), juce::Justification::centredTop, false);
        else g.drawText(names[i], juce::Rectangle<float>(26.0f, c.y - 12.0f, (float)getWidth() - 26.0f, 24.0f), juce::Justification::centredLeft, false);
    }
}
void LedList::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    int i = across ? (int)((float)e.x / step) : (int)((float)e.y / step);
    if (i < 0 || i >= names.size()) return;
    begin(); setValue((float)(map ? map((float)i) : i)); end();
}

/* ------------------------------------------------------------------------------------ ribbon --- */
void Ribbon::paint(juce::Graphics &g) { dr_art::ribbon(g, getLocalBounds().toFloat().reduced(8.0f, 10.0f), norm(), touching || norm() > 0.002f); }
void Ribbon::at(const juce::MouseEvent &e)
{
    auto r = getLocalBounds().toFloat().reduced(48.0f, 0.0f);
    setNorm(((float)e.x - r.getX()) / r.getWidth());
}
void Ribbon::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; touching = true; begin(); at(e); }
void Ribbon::mouseDrag(const juce::MouseEvent &e) { if (!menuClick) at(e); }
void Ribbon::mouseUp(const juce::MouseEvent &)
{
    if (menuClick) { menuClick = false; return; }
    touching = false;
    if (!hold) setValue(0.0f);       /* (let go: back to the start, as a finger leaving the strip) */
    end();
    repaint();
}

/* -------------------------------------------------------------------------------------- LCD --- */
namespace {
/* the display's dots: one byte each (0 off, 1 on) */
struct Dots {
    uint8_t d[Lcd::DH][Lcd::DW] = {};
    void set(int x, int y, bool on = true) { if (x >= 0 && y >= 0 && x < Lcd::DW && y < Lcd::DH) d[y][x] = on ? 1 : 0; }
    void fill(int x, int y, int w, int h, bool on = true) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) set(x + i, y + j, on); }
    void hline(int x0, int x1, int y) { for (int x = x0; x <= x1; x++) set(x, y); }
    /* text in the 5 x 7 font (k: its size, 1 or 2); inv: dark dots on a lit bar */
    int text(int x, int y, const juce::String &s, int k = 1, bool inv = false)
    {
        for (int i = 0; i < s.length(); i++) {
            juce::juce_wchar ch = s[i];
            if (ch < 32 || ch > 126) ch = '?';
            const uint8_t *bits = F57[ch - 32];
            for (int cx = 0; cx < 5; cx++)
                for (int cy = 0; cy < 8; cy++) {
                    bool on = (bits[cx] >> cy) & 1;
                    if (cy == 7 && !on) continue;
                    for (int a = 0; a < k; a++) for (int b = 0; b < k; b++) set(x + cx * k + a, y + cy * k + b, inv ? !on : on);
                }
            if (inv) for (int b = 0; b < 8 * k; b++) for (int a = 0; a < k; a++) set(x + 5 * k + a, y + b, true);
            x += 6 * k;
        }
        return x;
    }
};
juce::String squeeze(juce::String s, int n)
{
    s = s.replace(" s", "s").replace(" ms", "ms").replace(" Hz", "Hz").replace(" cent", "c").replace(" %", "%").replace(" BPM", "").replace(" Oct", "oc");
    return s.substring(0, n);
}
}

bool Lcd::refresh()
{
    auto &sh = shell;
    auto &P = sh.proc;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    juce::String k = juce::String((int)sh.page) + "|" + juce::String(P.currentPatch()) + "|" + (P.edited() ? "*" : "") + (P.comparing ? "C" : "")
                   + "|" + juce::String(P.uiLcd.load());
    for (int i = 0; i < 8; i++) { int p = sh.softParam(i); k << "|" << (p >= 0 ? juce::String(P.value(p), 3) : "-"); }
    if (sh.message.isNotEmpty() && now - sh.messageAt < 2000) k << "|m" << sh.message << sh.message2;
    else if (sh.lastTouched >= 0 && now - sh.touchedAt < 2600) k << "|t" << sh.lastTouched << ":" << juce::String(P.value(sh.lastTouched), 4);
    if (k == shownKey) return false;
    shownKey = k;
    repaint();
    return true;
}

void Lcd::paint(juce::Graphics &g)
{
    auto &sh = shell;
    auto &P = sh.proc;
    juce::uint32 now = juce::Time::getMillisecondCounter();
    Dots D;
    const int prog = P.currentPatch();
    /* the head: the page's tab, the program's number, its state */
    D.fill(0, 0, DW, 10);
    D.text(3, 1, sh.page == PG_GLOBAL ? juce::String("PROGRAM") : sh.pageTitle().toUpperCase(), 1, true);
    juce::String st = P.comparing ? "COMPARE" : P.edited() ? "EDITED" : (P.arpStep.load() >= 0 ? "ARP" : "");
    juce::String num = sh.programNumber(prog);
    int nx = DW - 3 - 6 * num.length();
    D.text(nx, 1, num, 1, true);
    if (st.isNotEmpty()) D.text(nx - 10 - 6 * st.length(), 1, st, 1, true);
    if (sh.page == PG_GLOBAL) {
        /* the program: its name large, its kind under it */
        juce::String name = P.getProgramName(prog).toUpperCase();
        D.text(3, 14, "\"" + name.substring(0, 24) + "\"", 2);
        juce::String cat = prog < DR_NPRESETS ? juce::String(DR_PRESETS[prog].category) : juce::String("USER");
        D.text(3, 34, cat + "   " + juce::String(P.voices.load()) + " VOICES PLAYING", 1);
    } else if (sh.page == PG_MSRC || sh.page == PG_MDST || sh.page == PG_MAMT) {
        /* the matrix: all eight slots, the line the knobs set lit */
        const char *rows[3] = { "SRC", "DST", "AMT" };
        int on = sh.page - PG_MSRC;
        for (int r = 0; r < 3; r++) {
            int y = 13 + r * 10;
            if (r == on) D.fill(0, y - 1, DW, 10);
            for (int s = 0; s < DR_NSLOT; s++) {
                int p = P_M1_SRC + 3 * s + r;
                D.text(2 + s * 40, y, squeeze(drValueText(p, P.value(p)), 6).toUpperCase(), 1, r == on);
            }
        }
    } else if (sh.page == PG_OSC3) {
        const int sound = P.value(P_O3_MODE) == 0.0f ? P_O3_TABLE : P_O3_MODE;
        D.text(3, 14, drValueText(sound, P.value(sound)).toUpperCase(), 2);
        D.text(3, 34, "SOFT KNOBS 1-5", 1);
    } else {
        D.text(3, 14, sh.pageTitle().toUpperCase(), 2);
        D.text(3, 34, "SOFT KNOBS 1-8", 1);
    }
    D.hline(0, DW - 1, 44);
    /* the eight columns: the soft knobs' names and values, a bar */
    for (int i = 0; i < 8; i++) {
        int x = i * 40, p = sh.softParam(i);
        if (i > 0) for (int y = 47; y < 82; y += 2) D.set(x - 1, y);
        if (p < 0) {
            if (sh.page == PG_OSC3 && (i == 2 || i == 3)) {
                D.text(x + 2, 48, sh.softName(i).toUpperCase());
                D.text(x + 2, 59, "FIXED");
            } else D.text(x + 14, 52, "-");
            continue;
        }
        D.text(x + 2, 48, sh.softName(i).substring(0, 6).toUpperCase());
        D.text(x + 2, 59, squeeze(drValueText(p, P.value(p)), 6).toUpperCase());
        float m = dr_param_max(p), f = m > 0 ? P.value(p) / m : 0.0f;
        D.fill(x + 2, 71, 35, 1); D.fill(x + 2, 76, 35, 1); D.fill(x + 2, 71, 1, 6); D.fill(x + 36, 71, 1, 6);
        D.fill(x + 3, 73, (int)std::lround(f * 33.0f), 2);
    }
    /* the bottom line: a knob just turned, a message */
    if (sh.message.isNotEmpty() && now - sh.messageAt < 2000) {
        D.fill(0, 84, DW, 12);
        D.text(3, 86, (sh.message + "  " + sh.message2).toUpperCase().substring(0, 52), 1, true);
    } else if (sh.lastTouched >= 0 && now - sh.touchedAt < 2600) {
        int p = sh.lastTouched;
        D.fill(0, 84, DW, 12);
        juce::String v = drValueText(p, P.value(p)).toUpperCase();
        D.text(3, 86, juce::String(dr_param_info(p)->display).toUpperCase().substring(0, 30), 1, true);
        D.text(DW - 4 - 6 * v.length(), 86, v, 1, true);
    } else {
        D.text(3, 86, sh.page == PG_MSRC || sh.page == PG_MDST || sh.page == PG_MAMT
                          ? "CLICK A SLOT: SRC/DST LIST, AMT DRAG"
                          : "VALUE: TURN A KNOB      PROGRAMS: CLICK HERE", 1);
    }
    /* the glass: lit from behind, the dots in it */
    auto r = getLocalBounds().toFloat();
    const bool blue = P.uiLcd.load() == 1;
    const Colour bg0 = blue ? Colour(0xff2c35c4) : Colour(0xffc4d32a), bg1 = blue ? Colour(0xff1b2192) : Colour(0xff9eae12);
    const Colour on = blue ? Colour(0xfff4f6ff) : Colour(0xff1c2410), off = blue ? Colour(0x1effffff) : Colour(0x14102000);
    juce::ColourGradient back(bg0, r.getCentreX(), r.getCentreY() - r.getHeight() * 0.2f, bg1, r.getX(), r.getBottom(), true);
    g.setGradientFill(back); g.fillRect(r);
    /* the dots drawn on the screen's own pixels: every dot's edges on whole pixels, so no dot is thinner than its
       neighbour (at a scale between two pixel sizes the dots otherwise beat into stripes, a moire) */
    const float ps = juce::jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int iw = juce::jmax(DW, (int)std::lround(r.getWidth() * ps)), ih = juce::jmax(DH, (int)std::lround(r.getHeight() * ps));
    juce::Image dots(juce::Image::ARGB, iw, ih, true);
    {
        const float cw = (float)iw / (float)DW, chh = (float)ih / (float)DH;
        const int gx = cw >= 3.0f ? juce::jmax(1, (int)std::lround(cw * 0.16f)) : 0;
        const int gy = chh >= 3.0f ? juce::jmax(1, (int)std::lround(chh * 0.16f)) : 0;
        juce::Image::BitmapData bd(dots, juce::Image::BitmapData::writeOnly);
        const juce::PixelARGB pOn = (on.withAlpha(blue ? 0.96f : 0.86f)).getPixelARGB(), pOff = off.getPixelARGB();
        for (int y = 0; y < DH; y++) {
            const int y0 = (int)std::lround((float)y * chh), y1 = juce::jmax(y0 + 1, (int)std::lround((float)(y + 1) * chh) - gy);
            for (int x = 0; x < DW; x++) {
                const int x0 = (int)std::lround((float)x * cw), x1 = juce::jmax(x0 + 1, (int)std::lround((float)(x + 1) * cw) - gx);
                const auto px = D.d[y][x] ? pOn : pOff;
                for (int yy = y0; yy < y1 && yy < ih; yy++) {
                    auto *row = (juce::PixelARGB *)bd.getLinePointer(yy);
                    for (int xx = x0; xx < x1 && xx < iw; xx++) row[xx] = px;
                }
            }
        }
    }
    g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);   /* (one dot pixel on one screen pixel) */
    if (blue) {   /* (the blue's lit dots glow a little into the glass) */
        const float o = r.getWidth() / (float)DW * 0.35f;
        g.setOpacity(0.09f);
        for (auto d : { juce::Point<float>(o, 0), { -o, 0 }, { 0, o }, { 0, -o } }) g.drawImage(dots, r + d, juce::RectanglePlacement::stretchToFit);
        g.setOpacity(1.0f);
    }
    g.drawImage(dots, r, juce::RectanglePlacement::stretchToFit);
    /* (the backlight a little uneven, brighter in the middle) */
    juce::ColourGradient vign(Colour(0x00000000), r.getCentreX(), r.getCentreY(), Colour(0x30000000), r.getX(), r.getY(), true);
    g.setGradientFill(vign); g.fillRect(r);
    /* the glass over it (as on F1VE / PROBLEM 6): the room's window far out of focus, the softbox's wide soft band from
       the top left, the top a touch brighter, its lip lit, its foot in the bezel's shadow; a little dust, mostly at the edges */
    {
        juce::Graphics::ScopedSaveState gs(g);
        g.reduceClipRegion(r.toNearestInt());
        const float gw = r.getWidth(), gh = r.getHeight();
        {
            const float cx = r.getX() + gw * 0.78f, cy = r.getY() + gh * 0.05f;
            juce::ColourGradient win(Colour(0xffe6efff).withAlpha(0.08f), cx, cy, Colour(0xffe6efff).withAlpha(0.0f), cx + gw * 0.28f, cy, true);
            win.addColour(0.45, Colour(0xffe6efff).withAlpha(0.04f));
            g.setGradientFill(win);
            g.fillEllipse(juce::Rectangle<float>(gw * 0.56f, gh * 0.9f).withCentre({ cx, cy }));
        }
        {
            juce::Graphics::ScopedSaveState s2(g);
            g.addTransform(juce::AffineTransform::shear(-0.55f, 0.0f).translated(gh * 0.55f * 0.5f + r.getY() * 0.55f, 0.0f));
            const float bx = r.getX() + gw * 0.28f, bw = gw * 0.32f;
            juce::ColourGradient band(juce::Colours::white.withAlpha(0.0f), bx - bw * 0.5f, 0.0f, juce::Colours::white.withAlpha(0.0f), bx + bw * 0.5f, 0.0f, false);
            band.addColour(0.30, juce::Colours::white.withAlpha(0.025f));
            band.addColour(0.50, juce::Colours::white.withAlpha(0.065f));
            band.addColour(0.70, juce::Colours::white.withAlpha(0.025f));
            g.setGradientFill(band);
            g.fillRect(juce::Rectangle<float>(bx - bw * 0.5f, r.getY(), bw, gh));
        }
        g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.06f), 0.0f, r.getY(), juce::Colours::transparentWhite, 0.0f, r.getY() + gh * 0.5f, false));
        g.fillRect(r);
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colours::black.withAlpha(0.35f), 0.0f, r.getBottom(), juce::Colours::transparentBlack, 0.0f, r.getBottom() - 4.0f, false));
        g.fillRect(r.withTop(r.getBottom() - 4.0f));
        {   /* the studio's ceiling lamp, seen in the glass: a round shade far out of focus up on the left - a soft warm
               core, a wide halo, and the faint ghost the glass's back face throws a little lower */
            const float lx = r.getX() + gw * 0.20f, ly = r.getY() + gh * 0.16f, lr = gh * 0.30f;
            juce::ColourGradient halo(Colour(0xfffff3df).withAlpha(0.22f), lx, ly, Colour(0xfffff3df).withAlpha(0.0f), lx + lr * 2.2f, ly, true);
            halo.addColour(0.35, Colour(0xfffff3df).withAlpha(0.09f));
            g.setGradientFill(halo);
            g.fillEllipse(juce::Rectangle<float>(lr * 4.4f, lr * 3.4f).withCentre({ lx, ly }));
            juce::ColourGradient core(Colour(0xffffffff).withAlpha(0.62f), lx, ly, Colour(0xfffffaf0).withAlpha(0.0f), lx + lr, ly, true);
            core.addColour(0.30, Colour(0xfffffaf0).withAlpha(0.42f));
            core.addColour(0.65, Colour(0xfffffaf0).withAlpha(0.14f));
            g.setGradientFill(core);
            g.fillEllipse(juce::Rectangle<float>(lr * 2.0f, lr * 1.55f).withCentre({ lx, ly }));
            juce::ColourGradient ghost(Colour(0xfffff3df).withAlpha(0.10f), lx + lr * 0.25f, ly + lr * 0.5f, Colour(0x00fff3df), lx + lr * 0.25f + lr * 0.8f, ly + lr * 0.5f, true);
            g.setGradientFill(ghost);
            g.fillEllipse(juce::Rectangle<float>(lr * 1.6f, lr * 1.2f).withCentre({ lx + lr * 0.25f, ly + lr * 0.5f }));
        }
        juce::Random rnd(4711);
        const float gk = juce::jmax(1.0f, gw / 320.0f);
        for (int i = 0; i < 110; i++) {
            const float x = r.getX() + rnd.nextFloat() * gw, y = r.getY() + rnd.nextFloat() * gh;
            const float edge = juce::jmin(juce::jmin(x - r.getX(), r.getRight() - x), juce::jmin(y - r.getY(), r.getBottom() - y));
            if (edge > 18.0f * gk && rnd.nextFloat() < 0.45f) continue;
            /* (dust near the lamp's reflection catches its light) */
            const float lit = juce::jmax(0.0f, 1.0f - juce::Point<float>(x, y).getDistanceFrom({ r.getX() + gw * 0.20f, r.getY() + gh * 0.16f }) / (gh * 0.8f));
            const float s = (rnd.nextFloat() < 0.9f ? 0.6f + rnd.nextFloat() * 0.6f : 1.3f + rnd.nextFloat() * 0.8f) * juce::jmin(gk, 1.6f);
            g.setColour(juce::Colours::white.withAlpha(0.16f + rnd.nextFloat() * 0.18f + 0.3f * lit));
            g.fillEllipse(x, y, s, s * (0.7f + rnd.nextFloat() * 0.5f));
        }
    }
}

int Lcd::cellAt(juce::Point<int> p, int &row) const
{
    auto &sh = shell;
    if (sh.page != PG_MSRC && sh.page != PG_MDST && sh.page != PG_MAMT) return -1;
    const float x = (float)p.x * DW / (float)juce::jmax(1, getWidth()), y = (float)p.y * DH / (float)juce::jmax(1, getHeight());
    if (y < 11.0f || y >= 43.0f) return -1;
    row = juce::jlimit(0, 2, (int)((y - 12.0f) / 10.0f));
    return juce::jlimit(0, DR_NSLOT - 1, (int)(x / 40.0f));
}
void Lcd::mouseDown(const juce::MouseEvent &e)
{
    amtParam = -1;
    dragged = false;
    if (e.mods.isPopupMenu()) return;
    int row = 0, slot = cellAt(e.getPosition(), row);
    if (slot < 0) {
        /* (on the matrix pages only the head line opens the programs: the rest of the glass is the matrix) */
        if (shell.page == PG_MSRC || shell.page == PG_MDST || shell.page == PG_MAMT) {
            if ((float)e.getPosition().y * DH / (float)juce::jmax(1, getHeight()) < 11.0f) shell.choosePatch(this);
            return;
        }
        shell.choosePatch(this);
        return;
    }
    const int p = P_M1_SRC + 3 * slot + row;
    shell.openPage((Page)(PG_MSRC + row));   /* (the row in hand lit, the soft knobs on it) */
    if (row == 2) {                                  /* AMOUNT: a drag sets it */
        amtParam = p;
        amtFrom = shell.proc.value(p);
        dragY = e.getPosition().y;
        shell.proc.param(p)->beginChangeGesture();
        shell.touched(p);
        return;
    }
    /* SOURCE, DESTINATION: the list, the one set ticked */
    juce::PopupMenu m;
    const int n = (int)dr_param_max(p) + 1, cur = (int)std::lround(shell.proc.value(p));
    for (int i = 0; i < n; i++)
        m.addItem(i + 1, drValueText(p, (float)i), true, i == cur);
    juce::Component::SafePointer<Lcd> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(3), [self, p](int r) {
        if (self == nullptr || r <= 0) return;
        auto *prm = self->shell.proc.param(p);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1((float)(r - 1)));
        prm->endChangeGesture();
        self->shell.touched(p);
        self->repaint();
    });
}
void Lcd::mouseDrag(const juce::MouseEvent &e)
{
    if (amtParam < 0) return;
    const float span = e.mods.isShiftDown() ? 800.0f : 200.0f;   /* (the whole range: 200 px; shift: fine) */
    const float dy = (float)(dragY - e.getPosition().y);
    if (std::abs(dy) > 2.0f) dragged = true;
    auto *prm = shell.proc.param(amtParam);
    float v = juce::jlimit(0.0f, dr_param_max(amtParam), amtFrom + dy / span * dr_param_max(amtParam));
    prm->setValueNotifyingHost(prm->convertTo0to1(v));
    shell.touched(amtParam);
    repaint();
}
void Lcd::mouseUp(const juce::MouseEvent &)
{
    if (amtParam >= 0) shell.proc.param(amtParam)->endChangeGesture();
    amtParam = -1;
}
void Lcd::mouseDoubleClick(const juce::MouseEvent &e)
{
    int row = 0, slot = cellAt(e.getPosition(), row);
    if (slot < 0 || row != 2) return;
    const int p = P_M1_SRC + 3 * slot + 2;          /* AMOUNT: back to none */
    auto *prm = shell.proc.param(p);
    const auto *info = dr_param_info(p);
    prm->beginChangeGesture();
    prm->setValueNotifyingHost(prm->convertTo0to1(info && info->kind == PK_BI ? 0.5f * dr_param_max(p) : 0.0f));
    prm->endChangeGesture();
    shell.touched(p);
}
void Lcd::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    if (w.deltaY != 0) shell.stepPatch(w.deltaY > 0 ? -1 : 1);
}

/* ------------------------------------------------------------------------------------ shell --- */
Shell::Shell(DrProcessor &p) : proc(p), palette(*this), panel(*this)
{
    addChildComponent(palette);
    addAndMakeVisible(panel);
    panel.setFinish(proc.uiFinish.load());
    panel.setTint(proc.uiTint.load());
    panel.setLayout(true);                            /* (one format: the two rows) */
    proc.uiLayout.store(1);
    palette.layout(panel.width(), panel.height());
    palette.setVisible(paletteOpen());
    panel.setVisible(!paletteOpen());
    zoom.setPanelSize(panel.width(), panel.height());
    zoom.setSections(panel.zoomSections());
    setSize(layoutW(), layoutH());
    zoom.resized();
    startTimerHz(30);
}

void Shell::setLayout(bool compact)
{
    zoom.zoomTo(-1);
    compact = true;                                  /* (one format: the two rows) */
    panel.setLayout(compact);
    palette.layout(panel.width(), panel.height());
    proc.uiLayout.store(compact ? 1 : 0);
    zoom.setPanelSize(panel.width(), panel.height());
    zoom.setSections(panel.zoomSections());
    setSize(layoutW(), layoutH());
    zoom.resized();
    if (onLayout) onLayout();
}

void Shell::setPalette(bool open)
{
    zoom.zoomTo(-1);
    proc.uiPalette.store(open ? 1 : 0);
    palette.setVisible(open);
    panel.setVisible(!open);
    setSize(layoutW(), layoutH());
    resized();
    zoom.resized();
    if (onLayout) onLayout();
}

void Shell::setTint(int t)
{
    proc.uiTint.store(t);
    panel.setTint(t);
    DrProcessor::rememberTint(t);
    say(t ? "Colour: neon orange" : "Colour: neon cyan", "");
}
void Shell::setFinish(int f)
{
    proc.uiFinish.store(f);
    panel.setFinish(f);
    palette.repaint();
    DrProcessor::rememberLook(proc.uiFinish.load(), proc.uiLcd.load());
    say(f ? "Finish: dark" : "Finish: light", "");
}
void Shell::setLcd(int c)
{
    proc.uiLcd.store(c);
    DrProcessor::rememberLook(proc.uiFinish.load(), proc.uiLcd.load());
    panel.lcd.repaint(); palette.lcd.repaint();
}

void Shell::resized()
{
    panel.setBounds(panel.getBounds().withSize((int)panel.width(), (int)panel.height()));
    palette.setBounds(0, 0, (int)panel.width(), (int)panel.height());
    zoom.resized();
}
Shell::~Shell() { stopTimer(); }

/* the pages: what each soft knob sets, its short name */
namespace {
struct Soft { int p; const char *n; };
const Soft PAGES[NPAGE][8] = {
    /* GLOBAL */ { { P_VOICES, "Voices" }, { P_BEND, "Bend" }, { P_UNI_VOICES, "UniVcs" }, { P_PORTA_MODE, "PortaM" },
                   { P_NOISE_COLOR, "Noise" }, { P_ENV1_DEST, "E1Dest" }, { P_MPE, "MPE" }, { P_MPE_RANGE, "MPE Rg" } },
    /* MSRC */ { { P_M1_SRC, "1" }, { P_M2_SRC, "2" }, { P_M3_SRC, "3" }, { P_M4_SRC, "4" }, { P_M5_SRC, "5" }, { P_M6_SRC, "6" }, { P_M7_SRC, "7" }, { P_M8_SRC, "8" } },
    /* MDST */ { { P_M1_DST, "1" }, { P_M2_DST, "2" }, { P_M3_DST, "3" }, { P_M4_DST, "4" }, { P_M5_DST, "5" }, { P_M6_DST, "6" }, { P_M7_DST, "7" }, { P_M8_DST, "8" } },
    /* MAMT */ { { P_M1_AMT, "1" }, { P_M2_AMT, "2" }, { P_M3_AMT, "3" }, { P_M4_AMT, "4" }, { P_M5_AMT, "5" }, { P_M6_AMT, "6" }, { P_M7_AMT, "7" }, { P_M8_AMT, "8" } },
    /* ARP */ { { P_ARP_MODE, "Mode" }, { P_ARP_RANGE, "Range" }, { P_ARP_PATTERN, "Patt" }, { P_ARP_DIV, "Div" }, { P_ARP_GATE, "Gate" },
                { P_ARP_TEMPO, "Tempo" }, { P_ARP_SYNC, "Host" }, { P_ARP_HOLD, "Hold" } },
    /* LFO 1..3 */ { { P_L1_SHAPE, "Shape" }, { P_L1_RATE, "Rate" }, { P_L1_SYNC, "Sync" }, { P_L1_MODE, "Trig" }, { P_L1_AMT, "Amount" }, { P_L1_DST, "Target" }, { P_L1_DELAY, "Delay" }, { -1, "" } },
    { { P_L2_SHAPE, "Shape" }, { P_L2_RATE, "Rate" }, { P_L2_SYNC, "Sync" }, { P_L2_MODE, "Trig" }, { P_L2_AMT, "Amount" }, { P_L2_DST, "Target" }, { P_O1_PWM, "PWM 1" }, { P_O2_PWM, "PWM 2" } },
    { { P_L3_SHAPE, "Shape" }, { P_L3_RATE, "Rate" }, { P_L3_SYNC, "Sync" }, { P_L3_MODE, "Trig" }, { P_L3_AMT, "Amount" }, { P_L3_DST, "Target" }, { -1, "" }, { -1, "" } },
    /* S&H */ { { P_SH_RATE, "Rate" }, { P_SH_SYNC, "Sync" }, { P_SH_SMOOTH, "Smooth" }, { P_SH_AMT, "Amount" }, { P_SH_DST, "Target" }, { -1, "" }, { -1, "" }, { -1, "" } },
    /* DIST */ { { P_DST_TYPE, "Type" }, { P_DST_DRIVE, "Drive" }, { P_DST_TONE, "Tone" }, { P_DST_MIX, "Mix" }, { P_DST_LEVEL, "Level" }, { -1, "" }, { -1, "" }, { P_FX_ON, "FX" } },
    /* PHASER */ { { P_PH_RATE, "Rate" }, { P_PH_DEPTH, "Depth" }, { P_PH_FB, "Fdbk" }, { P_PH_MIX, "Mix" }, { -1, "" }, { -1, "" }, { -1, "" }, { P_FX_ON, "FX" } },
    /* CHORUS */ { { P_CH_MODE, "Mode" }, { P_CH_RATE, "Rate" }, { P_CH_DEPTH, "Depth" }, { P_CH_FB, "Fdbk" }, { P_CH_MIX, "Mix" }, { -1, "" }, { -1, "" }, { P_FX_ON, "FX" } },
    /* DELAY */ { { P_DL_TIME, "Time" }, { P_DL_SYNC, "Sync" }, { P_DL_FB, "Fdbk" }, { P_DL_PING, "Mode" }, { P_DL_MIX, "Mix" }, { P_DL_RTIME, "R Time" }, { P_DL_MONO, "Mono" }, { P_FX_ON, "FX" } },
    /* REVERB */ { { P_RV_SIZE, "Size" }, { P_RV_PRE, "PreDly" }, { P_RV_DARK, "Dark" }, { P_RV_DAMP, "Damp" }, { P_RV_MIX, "Mix" }, { -1, "" }, { -1, "" }, { P_FX_ON, "FX" } },
    /* OSC3 */ { { P_O3_SEMI, "Coarse" }, { P_O3_FINE, "Fine" }, { P_O3_TABLE, "Table" }, { P_O3_POSITION, "Scan" },
                 { P_O3_MODE, "Mode" }, { -1, "" }, { -1, "" }, { -1, "" } },
};
const char *const TITLES[NPAGE] = { "Global", "Matrix source", "Matrix destination", "Matrix amount", "Arpeggiator", "LFO 1", "LFO 2",
                                    "LFO 3", "Sample & hold", "Analog distortion", "Phaser", "Chorus / flanger", "Delay", "Reverb", "OSC3" };
}
int Shell::softParam(int k) const
{
    if (k < 0 || k >= 8) return -1;
    if (page == PG_OSC3 && (k == 2 || k == 3) && proc.value(P_O3_MODE) != 0.0f) return -1;
    return PAGES[page][k].p;
}
juce::String Shell::softName(int k) const
{
    if (k < 0 || k >= 8) return {};
    if (page >= PG_MSRC && page <= PG_MAMT) return "Mod " + juce::String(k + 1);
    return PAGES[page][k].n;
}
juce::String Shell::pageTitle() const { return TITLES[page]; }
void Shell::openPage(Page p)
{
    message.clear();
    page = (page == p && p != PG_GLOBAL) ? PG_GLOBAL : p;
    panel.lcd.repaint();
}

void Shell::touched(int i)
{
    lastTouched = i; touchedAt = juce::Time::getMillisecondCounter();
    message.clear();
}

void Shell::showHostMenu(int i)
{
    if (i < 0) return;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto m = host->getContextMenuForParameter(proc.param(i)))
                m->showNativeMenu(ed->getMouseXYRelative());
}

juce::String Shell::programNumber(int prog) const
{
    if (prog < DR_NPRESETS) return "P" + juce::String(prog).paddedLeft('0', 3);
    return "U" + juce::String(prog - DR_NPRESETS + 1).paddedLeft('0', 3);
}

void Shell::choosePatch(juce::Component *near)
{
    juce::PopupMenu m;
    juce::StringArray cats;
    for (int i = 0; i < DR_NPRESETS; i++) cats.addIfNotAlreadyThere(DR_PRESETS[i].category);
    int cur = proc.currentPatch();
    for (auto &c : cats) {
        juce::PopupMenu sub;
        for (int i = 0; i < DR_NPRESETS; i++)
            if (c == DR_PRESETS[i].category) sub.addItem(i + 1, programNumber(i) + "  " + DR_PRESETS[i].name, true, i == cur);
        m.addSubMenu(c, sub, true, nullptr, cur < DR_NPRESETS && c == DR_PRESETS[cur].category);
    }
    if (!proc.userPresets.empty()) {
        juce::PopupMenu sub;
        for (int i = 0; i < (int)proc.userPresets.size(); i++)
            sub.addItem(DR_NPRESETS + i + 1, programNumber(DR_NPRESETS + i) + "  " + proc.userPresets[(size_t)i].name, true, DR_NPRESETS + i == cur);
        m.addSubMenu("USER", sub, true, nullptr, cur >= DR_NPRESETS);
    }
    m.addSeparator();
    m.addItem(10001, "Open the programs folder");
    juce::Component::SafePointer<Shell> self(this);
    {   /* VCM: each voice its own small, fixed character, as on an instrument built from voice cards */
        juce::PopupMenu vm;
        const float vcur = proc.apvts.getRawParameterValue("vcm")->load();
        for (int k = 0; k <= 4; k++)
            vm.addItem(900100 + k, k == 0 ? juce::String("OFF") : juce::String(k * 25) + " %", true, std::abs(vcur - (float)(k * 25)) < 12.5f);
        m.addSubMenu("VCM (each voice its own character)", vm);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(near), [self](int r) {
        if (self == nullptr || r <= 0) return;
        if (r >= 900100 && r <= 900104) {
            if (auto *vp = self->proc.apvts.getParameter("vcm")) vp->setValueNotifyingHost(vp->convertTo0to1((float)((r - 900100) * 25)));
            return;
        }
        if (r == 10001) { DrProcessor::presetFolder().createDirectory(); DrProcessor::presetFolder().startAsProcess(); return; }
        self->proc.loadPatch(r - 1);
        self->lastTouched = -1;
    });
}

void Shell::stepPatch(int d)
{
    int n = proc.numPatches();
    proc.loadPatch(((proc.currentPatch() + d) % n + n) % n);
    lastTouched = -1;
}

void Shell::startWrite()
{
    if (!nameEntry) {
        nameEntry = std::make_unique<juce::TextEditor>();
        nameEntry->setFont(Fonts::get().text(44.0f));
        nameEntry->setColour(juce::TextEditor::backgroundColourId, Colour(0xf010131f));
        nameEntry->setColour(juce::TextEditor::outlineColourId, Colour(0xff3a3f55));
        nameEntry->setColour(juce::TextEditor::focusedOutlineColourId, Colour(0xffd8b77a));
        nameEntry->setColour(juce::TextEditor::textColourId, Colour(0xfff0ead8));
        nameEntry->setInputRestrictions(20);
        nameEntry->setTextToShowWhenEmpty("program name  (enter: store)", Colour(0xff8a8270));
        nameEntry->setJustification(juce::Justification::centredLeft);
        addChildComponent(*nameEntry);
        nameEntry->onReturnKey = [this] {
            auto name = nameEntry->getText();
            nameEntry->setVisible(false);
            int r = proc.savePreset(name);
            say(r >= 0 ? "Program stored" : "Not stored", r >= 0 ? name.trim() + "  " + programNumber(r) : juce::String());
        };
        nameEntry->onEscapeKey = [this] { nameEntry->setVisible(false); };
        nameEntry->onFocusLost = [this] { nameEntry->setVisible(false); };
    }
    auto b = getLocalArea(&panel.lcd, panel.lcd.getLocalBounds());
    nameEntry->setBounds(juce::Rectangle<int>(b.getX(), b.getBottom() + 14, b.getWidth(), 76).constrainedWithin(getLocalBounds()));
    juce::String nm = proc.getProgramName(proc.currentPatch());
    nameEntry->setText(nm == "INIT PROGRAM" ? "" : nm, false);
    nameEntry->setVisible(true);
    nameEntry->toFront(true);
    nameEntry->grabKeyboardFocus();
    nameEntry->selectAll();
}

void Shell::timerCallback() { if (int p = watch.poll(proc); p >= 0 && p < DR_NPARAM) touched(p); if (palette.isVisible()) palette.tick(); else panel.tick(); }

/* ----------------------------------------------------------------------------------- editor --- */
DrEditor::DrEditor(DrProcessor &p) : AudioProcessorEditor(&p), proc(p), shell(p)
{
    addAndMakeVisible(shell);
    setResizable(true, true);
    shell.onLayout = [this] { fitLayout(); };
    fitLayout();
    addAndMakeVisible(help);
    help.place(0.5f, 0.03f, 0.011f);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<dr_ui::Control *>(&c)) {
            int i = k->index();
            if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i);
            f.label = k->label;
        } else if (auto *b = dynamic_cast<dr_ui::Button *>(&c)) {
            f.label = b->name.toUpperCase();
            if (b->param) { int i = b->param(); if (i >= 0) f.param = proc.param(i); }
        }
        return f;
    });
}

/* the window's shape for the layout (the long top, or compact), at the scale kept for it */
void DrEditor::fitLayout()
{
    const bool compact = true;                         /* (one format: the two rows) */
    const float W = (float)shell.layoutW(), H = (float)shell.layoutH();
    float s = juce::jlimit(0.2f, 1.0f, compact ? proc.uiScaleCompact.load() : proc.uiScale.load());
    /* (never bigger than the screen: the first time as large as it allows - 90 % of its width, 85 % of its height) */
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jmin(s, (float)d->userArea.getHeight() * 0.85f / H, (float)d->userArea.getWidth() * 0.9f / W);
    s = juce::jmax(0.2f, s);
    ready = false;
    getConstrainer()->setFixedAspectRatio((double)W / H);
    setResizeLimits((int)(W * 0.2f), (int)(H * 0.2f), (int)W, (int)H);
    ready = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    resized();
}

DrEditor::~DrEditor() { DrProcessor::rememberUi(proc.uiScale.load(), proc.uiScaleCompact.load(), proc.uiLayout.load(), proc.uiPalette.load()); }

void DrEditor::resized()
{
    /* the help key: over the panel's top middle; on the fader page left of PANEL, clear of the display */
    if (shell.paletteOpen()) help.place(0.925f, 0.038f, 0.011f);
    else help.place(0.5f, 0.03f, 0.011f);
    float s = (float)getWidth() / (float)shell.layoutW();
    shell.setTransform(juce::AffineTransform::scale(s));
    if (ready) proc.uiScaleCompact.store(s);
}
