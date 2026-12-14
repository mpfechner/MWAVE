/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* OASE's face: a big analog polysynth's top without its keys (4000 x 960 units, scaled to the window): CLOCK /
 * MASTER / KBD MODE / PORTAMENTO on a dark slab at the left, the LFOs, OSC 1 and OSC 2 with SYNC between them, the PRE
 * SOURCES, in the middle the EFFECTS keys, the graphic LCD with its eight soft knobs and the program keys over the
 * RIBBON, FILTER 1 and FILTER 2 with F2 INPUT between them, OUTPUT, the three seven-stage envelopes and
 * VOICE. Our own artwork: the fields printed into the metal flow into each other where they belong together.
 *
 * Two finishes (FINISH: LIGHT brushed aluminium, DARK black anodised), two displays (LCD: yellow-green or blue), two
 * shapes (VIEW: the long top, or two rows for smaller screens) - each kept with the project and as the start for new
 * instances. FADERS swaps the panel for the fader page (every parameter at once, as on JD-NEIN and SCHULTZ). A section's
 * name: click it (a magnifier shows under the mouse), it comes up as large as the window allows; X, ESC or a click
 * beside it: back.
 *
 * The display works the original's way: its eight soft knobs set what the page shows (GLOBAL, the MATRIX's sources,
 * destinations and amounts, ARP, an LFO's or the S&H's VIEW, an effect); a panel knob turned shows its value at the
 * bottom for a moment. Every knob: drag (Shift: fine), double-click (its default), the wheel; right-click: the host's
 * own menu for it (MIDI learn, automation). */
#pragma once
#include "TipsText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include <thread>
#include <atomic>
#include <functional>

juce::String drValueText(int i, float v);

namespace dr_ui {

struct Fonts {
    juce::Typeface::Ptr label, title, ui, mono;
    static Fonts &get();
    static void release();
    juce::Font print(float h) const;       /* the panel's print */
    juce::Font heading(float h) const;     /* the sections' names */
    juce::Font text(float h) const;        /* the popups */
};

void releasePanelImages();
struct UiResources { UiResources() = default; ~UiResources(); };

class Shell;

/* the display's pages (what the eight soft knobs set) */
enum Page { PG_GLOBAL, PG_MSRC, PG_MDST, PG_MAMT, PG_ARP, PG_LFO1, PG_LFO2, PG_LFO3, PG_SH, PG_DIST, PG_PHASER, PG_CHORUS,
            PG_DELAY, PG_REVERB, PG_OSC3, NPAGE };

/* a control: the parameter it moves is asked for when it is used (a soft knob: what its page shows) */
class Control : public juce::Component
{
public:
    Control(Shell &s, std::function<int()> target, juce::String label);
    int index() const { return target(); }
    float value() const;
    float norm() const;
    void setValue(float v);
    void setNorm(float f);
    void begin();
    void end();
    bool changed();
    void resetToDefault();
    juce::String label;
    std::function<int()> target;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Shell &shell;
    float drawn = -100.0f;
    int drawnIndex = -2;
    int gestureParam = -1;
};

/* a knob: black knurled skirt, cream cap, its white line on the skirt */
class Knob : public Control
{
public:
    Knob(Shell &s, std::function<int()> t, juce::String label, float d);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < (int)(diameter * 0.5f) + 8; }
    float diameter;
    float wear = 0.3f;                       /* ten years of use: 1 the busiest, 0 never touched */
    bool big = false;
    void reseed(juce::uint32 s) { seed = s; }
private:
    float startV = 0;
    juce::uint32 seed;
};

/* a round key with its LED beside it (or LEDs for a choice: one lit for each value, as the original's) */
class Button : public juce::Component
{
public:
    explicit Button(juce::String name) : name(std::move(name)), seed((juce::uint32)this->name.hashCode()) {}
    std::function<void()> onPress;
    std::function<float()> lit;              /* 0..1 (its own LED) */
    std::function<bool()> latched;           /* drawn held down (the page it opens is open), if set */
    std::function<int()> param;              /* for the host's menu on a right-click (-1: none) */
    std::function<void(Button &)> onRightClick;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool hitTest(int x, int y) override { return getLocalBounds().getCentre().getDistanceFrom({ x, y }) < 24; }
    bool refresh();
    juce::String name;
    bool down = false, grey = false, red = false;
    juce::Point<float> ledAt { 0, -30 };     /* its LED, from its centre (0, 0: none) */
    float shown = -1;
    bool shownLatch = false;
    juce::uint32 seed;
    float wear = 0.3f;
    static constexpr float R = 15.0f;
};

/* a row or column of LEDs with their names: a choice (click a name to set it) */
class LedList : public Control
{
public:
    LedList(Shell &s, std::function<int()> t, juce::StringArray n, bool across, float step)
        : Control(s, std::move(t), {}), names(std::move(n)), across(across), step(step) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    juce::StringArray names;
    std::function<int(float)> map;           /* (a list that shows a part of a choice: the value an LED stands for) */
    bool across;
    float step;
    juce::Colour ink;
};

/* the graphic LCD: 320 x 96 dots, yellow-green or blue; its pages, the program, the value of a knob just turned */
class Lcd : public juce::Component
{
public:
    explicit Lcd(Shell &s) : shell(s) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    bool refresh();
    static constexpr int DW = 320, DH = 96;
private:
    Shell &shell;
    /* the matrix pages: a click on a slot's cell takes it in hand (SOURCE, DESTINATION: their list; AMOUNT: drag) */
    int cellAt(juce::Point<int> p, int &row) const;   /* the slot (-1: none), row 0 SRC, 1 DST, 2 AMT */
    int amtParam = -1;
    float amtFrom = 0.0f;
    int dragY = 0;
    bool dragged = false;
    juce::String key, shownKey;
    juce::Image dots;
    void compose();
};

/* the ribbon: a strip to play with a finger (the mouse) - a modulation source; HOLD keeps where it was left */
class Ribbon : public Control
{
public:
    Ribbon(Shell &s, int p) : Control(s, [p] { return p; }, "ribbon") {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    bool hold = false, touching = false;
private:
    void at(const juce::MouseEvent &);
};

/* the panel: every part placed twice - where it stands on the long top, where it stands in two rows */
class PanelView : public juce::Component
{
public:
    explicit PanelView(Shell &s);
    ~PanelView() override;
    void paint(juce::Graphics &) override;
    void renderFaceNow(float scale);
    void setLayout(bool compact);
    void setFinish(int f);                   /* the coat made again */
    void setTint(int t);                     /* NEON CYAN (0) or NEON ORANGE (1): the coat made again */
    bool isCompact() const { return compact; }
    float width() const { return compact ? WC : W; }
    float height() const { return compact ? HC : H; }
    std::vector<szoom::Section> zoomSections() const;
    juce::Rectangle<float> sectionArea(const juce::String &name) const;
    void tick();
    /* the panel's print and parts as rectangles, for the overlap check (tools/render/ui_test) */
    struct Box { juce::Rectangle<float> r; juce::String what; int kind; };     /* kind 0: print, 1: a part */
    std::vector<Box> boxes() const;
    Lcd lcd;
    std::vector<Control *> controls;
    std::vector<Button *> buttons;
    std::vector<Knob *> softKnobs;
    szoom::Sharp sharp;
    static constexpr float W = 2915.0f, H = 1690.0f, WC = 2915.0f, HC = 1690.0f;   /* (one format, about 16:9) */
    bool lightsStill = false;
private:
    Shell &shell;
    bool compact = false;
    int finish = 0;
    int tint = 0;                            /* (the fields: 0 NEON CYAN, 1 NEON ORANGE) */
    juce::Point<float> off;                  /* (while building: what the two-row view moves the part being placed by) */
    template <class T> struct Two { T n, c; const T &at(bool k) const { return k ? c : n; } };
    std::vector<std::unique_ptr<juce::Component>> owned;
    struct Placed { juce::Component *c; Two<juce::Rectangle<int>> r; };
    std::vector<Placed> placed;
    /* the print: ink 0 the body's, 1 on a field, 2 a title on a field's tab, 3 on the dark slab */
    struct Text { Two<juce::Point<float>> at; juce::String s; float size; int just; int ink; bool bold; float room; };
    std::vector<Text> texts;
    struct Field { Two<juce::Rectangle<float>> r; float radius; float blend; bool slab; int group; };
    std::vector<Field> fields;
    struct Tab { Two<juce::Rectangle<float>> r; juce::String s; int ink; };   /* a name in a little rounded frame */
    std::vector<Tab> tabs;
    struct Dots { Two<juce::Point<float>> c; float r; bool centre; int ink; };
    std::vector<Dots> dots;
    struct Line { Two<juce::Line<float>> l; float w; int ink; };
    std::vector<Line> lines;
    struct Section { Two<juce::Rectangle<float>> r, title; juce::String name; };
    std::vector<Section> sections;
    struct WearAt { Two<juce::Point<float>> c; float w, r; };
    std::vector<WearAt> wearAt;
    Two<juce::Rectangle<float>> lcdWin, ribbonR, brandR;
    Two<juce::Point<float>> plaque;
    juce::Image face, tag;
    float faceScale = 0;
    bool faceCompact = false;
    int faceFinish = -1;
    std::thread upgrader;
    std::atomic<bool> abortUpgrade{ false };
    std::atomic<juce::Image *> upgraded{ nullptr };
    float upgradedScale = 0;
    bool upgradedCompact = false;
    int upgradedFinish = 0;
    void takeUpgrade();
    bool upgrading = false;
    juce::Point<float> c2(float x, float y) const { return { x + off.x, y + off.y }; }
    void place(juce::Component *c, juce::Rectangle<int> r);
    Knob *knob(std::function<int()> t, const juce::String &label, float x, float y, float d, bool centreDot = false, int ink = 1,
               float labelDy = 0.0f);
    Button *button(const juce::String &name, float x, float y, const juce::String &label, std::function<void()> press,
                   std::function<float()> lit, int ink = 1, int labelPos = 0);
    LedList *leds(std::function<int()> p, juce::StringArray names, float x, float y, bool across, float step, int ink = 1);
    void text(float x, float y, juce::String s, float size, int ink, int just = 1, bool bold = true, float room = 0.0f)
    { texts.push_back({ { { x, y }, c2(x, y) }, std::move(s), size, just, ink, bold, room }); }
    void field(juce::Rectangle<float> r, float radius, float blend = 0.0f, bool slab = false) { fields.push_back({ { r, r + off }, radius, blend, slab, (int)fields.size() < 15 && blend > 0.0f ? groupNow : 15 - (int)(fields.size() % 4) }); }
    int groupNow = 1;
    void tab(float cx, float cy, const juce::String &s, int ink, bool zoomable = false, juce::Rectangle<float> area = {});
    void line(float x0, float y0, float x1, float y1, float w, int ink) { lines.push_back({ { { x0, y0, x1, y1 }, { x0 + off.x, y0 + off.y, x1 + off.x, y1 + off.y } }, w, ink }); }
    void build();
    void composeFace(float s);
    void startUpgrade(float s);
    void paintFace(juce::Graphics &, const juce::Image &coat, juce::Rectangle<float> coatArea);
    juce::Image makeCoat(bool compact, int finish, float s, const std::atomic<bool> *abort, juce::Rectangle<float> part = {}) const;
    juce::Colour ink(int k) const;
};

/* ---------------------------------------------------------------- the fader page (as on JD-NEIN and SCHULTZ) --- */
class PFader : public Control
{
public:
    PFader(Shell &s, std::function<int()> t, juce::String l) : Control(s, std::move(t), std::move(l)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    juce::Rectangle<float> track() const { return { (float)getWidth() * 0.5f - 2.5f, 16.0f, 5.0f, (float)getHeight() - 32.0f }; }
    bool bare = false;
private:
    float startV = 0;
};

class PLeds : public Control
{
public:
    PLeds(Shell &s, int p, juce::String l, juce::StringArray n) : Control(s, [p] { return p; }, std::move(l)), names(std::move(n)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    juce::StringArray names;
    bool hitTest(int x, int y) override { return x >= (int)PAD && y >= (int)PAD && y < getHeight() - (int)PAD; }
    static constexpr float ROW = 27.0f;
    static constexpr float PAD = 12.0f;   /* room round the list, so a lit LED's glow fades out instead of ending at an edge */
};

class PSelect : public Control
{
public:
    PSelect(Shell &s, std::function<int()> t, juce::String l) : Control(s, std::move(t), std::move(l)) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
};

class Palette : public juce::Component
{
public:
    explicit Palette(Shell &s);
    void layout(float width, float height);
    void paint(juce::Graphics &) override;
    void tick();
    Lcd lcd;                                 /* (the same display as the panel's) */
    Button back;                             /* PANEL: the panel again */
private:
    Shell &shell;
    float w = 0, h = 0;
    juce::Rectangle<float> head;
    std::vector<std::unique_ptr<Control>> ctrls;
    struct Band { juce::Rectangle<float> r; juce::String title; };
    std::vector<Band> bands;
    struct Label { juce::Point<float> at; juce::String s; };
    std::vector<Label> labels;
    std::vector<juce::Rectangle<float>> slots;
    juce::Image bg;
    float bgScale = 0;
    int bgFinish = -1;
};

/* the whole window */
class Shell : public juce::Component, private juce::Timer
{
public:
    explicit Shell(DrProcessor &p);
    ~Shell() override;
    DrProcessor &proc;
    int layoutW() const { return (int)panel.width(); }
    int layoutH() const { return (int)panel.height(); }
    void setLayout(bool compact);
    bool paletteOpen() const { return proc.uiPalette.load() == 1; }
    void setPalette(bool open);
    void setFinish(int f);
    void setLcd(int c);
    int finish() const { return proc.uiFinish.load(); }
    void setTint(int t);
    std::function<void()> onLayout;

    /* the display's page: what the soft knobs set */
    Page page = PG_GLOBAL;
    void openPage(Page p);
    int softParam(int k) const;              /* soft knob k's parameter on this page (-1: none) */
    juce::String softName(int k) const;      /* its name on the display (six letters at most) */
    juce::String pageTitle() const;

    int lastTouched = -1;
    juce::uint32 touchedAt = 0;
    juce::String message, message2;
    juce::uint32 messageAt = 0;
    void say(const juce::String &m, const juce::String &m2 = {}) { message = m; message2 = m2; messageAt = juce::Time::getMillisecondCounter(); }
    void touched(int index);
    swtd::ParamWatch watch;  /* (controller and automation moves show in the display too) */
    void showHostMenu(int param);
    void choosePatch(juce::Component *near);
    void stepPatch(int d);
    void startWrite();
    juce::String programNumber(int prog) const;

    void resized() override;

    Palette palette;                         /* (made before the panel: under it when a section is zoomed) */
    PanelView panel;
    szoom::Driver zoom{ *this, panel, PanelView::W, PanelView::H, juce::Colour(0xffd8b77a), juce::Colour(0xff10131f), &panel.sharp };
    std::unique_ptr<juce::TextEditor> nameEntry;
private:
    void timerCallback() override;
};

} // namespace dr_ui

class DrEditor : public juce::AudioProcessorEditor
{
public:
    explicit DrEditor(DrProcessor &);
    ~DrEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff0b0b0c)); }
    dr_ui::Shell &getShell() { return shell; }
    void fitLayout();
private:
    DrProcessor &proc;
    juce::SharedResourcePointer<dr_ui::UiResources> resources;
    dr_ui::Shell shell;
    bool ready = false;
    /* tooltips (the control under the mouse: its name and the manual's line) and the ? button (SwtdHelp.h) */
    swtd::Tips tips { this, "oase", kTips };
    swtd::ValueEntry values { this, tips };     /* Cmd/Ctrl-click a control: type its value */
    swtd::HelpButton help { "oase" };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrEditor)
};
