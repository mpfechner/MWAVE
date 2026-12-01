/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (DROMEDAR) */
/* The panel's workings without a DAW: the window's size kept (closed and opened again, with the project); two rows
 * and back, each its own size; the section zoom; FADERS; the finish and the display kept; the display's pages and the
 * soft knobs; COMPARE; a new program keeps the instrument's settings; nothing printed on the panel runs into a knob, a
 * key or other print (both views).        dr_ui_test                                                                */
#include "../../src/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

static void overlaps(dr_ui::PanelView &pv, const char *view)
{
    auto b = pv.boxes();
    int n = 0;
    for (size_t i = 0; i < b.size(); i++)
        for (size_t j = i + 1; j < b.size(); j++) {
            if (b[i].kind == 1 && b[j].kind == 1) continue;              /* (two parts: their own spacing) */
            auto a = b[i].r.reduced(1.5f), c = b[j].r.reduced(1.5f);
            if (a.intersects(c)) {
                if (n < 12) std::printf("     %s: '%s' and '%s'\n", view, b[i].what.toRawUTF8(), b[j].what.toRawUTF8());
                n++;
            }
        }
    juce::String w = juce::String(view) + ": nothing printed runs into anything";
    check(n == 0, w.toRawUTF8());
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = (int)dr_ui::PanelView::W, H = (int)dr_ui::PanelView::H;
    (void)H;
    juce::MemoryBlock state;
    {
        DrProcessor proc;
        proc.uiLayout.store(0); proc.uiPalette.store(0);
        { DrEditor ed(proc); ed.setSize(W * 4 / 10, H * 4 / 10); }
        { DrEditor ed(proc); check(std::abs(ed.getWidth() - W * 4 / 10) <= 2, "opened again: the size it was left at (40 %)"); }
        { DrEditor ed(proc); ed.setSize(W * 3 / 10, H * 3 / 10); }
        proc.getStateInformation(state);
    }
    {
        DrProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        DrEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 3 / 10) <= 2, "a project loaded: its size (30 %)");
        auto &sh = ed.getShell();
        overlaps(sh.panel, "the long top");
        sh.setLayout(true);
        check(sh.layoutW() == (int)dr_ui::PanelView::WC && std::abs((float)ed.getWidth() / ed.getHeight() - dr_ui::PanelView::WC / dr_ui::PanelView::HC) < 0.02f, "two rows: the window's shape");
        overlaps(sh.panel, "two rows");
        sh.setLayout(false);
        check(std::abs(ed.getWidth() - W * 3 / 10) <= 2, "back to the long top: its own size again");
        auto secs = sh.panel.zoomSections();
        check(secs.size() >= 12, "the sections can be zoomed");
        sh.zoom.zoomTo(0);
        check(sh.zoom.zoomedSection() == 0, "a section zoomed");
        sh.zoom.zoomTo(0);
        check(sh.zoom.zoomedSection() == -1, "its name again: back");
        int h0 = sh.layoutH();
        sh.setPalette(true);
        check(sh.layoutH() == h0 && sh.palette.isVisible() && !sh.panel.isVisible(), "FADERS: the fader page in the panel's place, the same size");
        proc.setValue(P_F1_FREQ, 0.3f);
        check(std::abs(proc.value(P_F1_FREQ) - 0.3f) < 0.01f, "the fader page and the panel: one value");
        sh.setPalette(false);
        check(sh.layoutH() == h0 && sh.panel.isVisible() && !sh.palette.isVisible(), "PANEL: the panel again");
        sh.setFinish(1); sh.setLcd(1);
        check(DrProcessor::lastLook("uiFinish", 0) == 1 && DrProcessor::lastLook("uiLcd", 0) == 1, "DARK and the blue LCD: kept for new instances");
        sh.setFinish(0); sh.setLcd(0);
    }
    {
        DrProcessor proc;
        DrEditor ed(proc);
        auto &sh = ed.getShell();
        sh.openPage(dr_ui::PG_LFO2);
        check(sh.softParam(0) == P_L2_SHAPE && sh.softParam(5) == P_L2_DST, "LFO 2's VIEW: the soft knobs set its shape .. target");
        sh.openPage(dr_ui::PG_LFO2);
        check(sh.page == dr_ui::PG_GLOBAL, "VIEW again: back to GLOBAL");
        sh.openPage(dr_ui::PG_MAMT);
        check(sh.softParam(7) == P_M8_AMT, "MATRIX amounts: soft knob 8 is slot 8's");
        int dead = 0;
        for (int pg = 0; pg < dr_ui::NPAGE; pg++) {
            sh.page = (dr_ui::Page)pg;
            for (int k = 0; k < 8; k++) if (sh.softParam(k) >= 0 && sh.softName(k).isEmpty()) dead++;
        }
        check(dead == 0, "every soft knob that sets something has a name");
        sh.page = dr_ui::PG_GLOBAL;
        float lv = proc.value(P_MX_O1);
        proc.setValue(P_MX_O1, 0.1f);
        check(proc.edited(), "an edit: the program is marked");
        proc.toggleCompare();
        check(std::abs(proc.value(P_MX_O1) - lv) < 0.01f, "COMPARE: the program as stored");
        proc.toggleCompare();
        check(std::abs(proc.value(P_MX_O1) - 0.1f) < 0.01f, "COMPARE again: the edit back");
        proc.setValue(P_VOICES, 2);
        int before = proc.getCurrentProgram();
        sh.stepPatch(1);
        check(proc.getCurrentProgram() == before + 1, "the next program");
        check((int)proc.value(P_VOICES) == 2, "a new program keeps the voices");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
