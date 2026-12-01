/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* The panel as a picture (for the README, the website, checking the look without a DAW):
 *   dr_render out.png [program] [scale] [layout: rack, 43, rack+faders, 43+faders (the fader page)] [zoom: a section's name]                                  */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    int preset = argc > 2 ? juce::String(argv[2]).getIntValue() : 1;
    float scale = argc > 3 ? juce::String(argv[3]).getFloatValue() : 1.0f;
    juce::String lay = argc > 4 ? juce::String(argv[4]) : juce::String("43");
    bool compact = lay.startsWith("43"), faders = lay.endsWith("+faders");
    juce::String zoom = argc > 5 ? juce::String(argv[5]) : juce::String();
    {
        DrProcessor proc;
        proc.setCurrentProgram(preset);
        proc.uiLayout.store(compact ? 1 : 0);
        proc.uiPalette.store(faders ? 1 : 0);
        /* (the finish and the display: FINISH=dark, LCD=blue in the environment) */
        proc.uiFinish.store(juce::SystemStats::getEnvironmentVariable("FINISH", "") == "dark" ? 1 : 0);
        proc.uiLcd.store(juce::SystemStats::getEnvironmentVariable("LCD", "") == "blue" ? 1 : 0);
        DrEditor ed(proc);
        auto &shell = ed.getShell();
        shell.setTransform({});
        shell.panel.renderFaceNow(juce::jlimit(1.0f, 2.5f, std::ceil(scale * 2.0f) / 2.0f));
        if (zoom.isNotEmpty()) {
            auto secs = shell.panel.zoomSections();
            auto area = shell.panel.sectionArea(zoom);
            for (int i = 0; i < (int)secs.size(); i++)
                if (secs[(size_t)i].area == area) shell.zoom.zoomTo(i);   /* (not on screen: at once) */
        }
        if (juce::SystemStats::getEnvironmentVariable("PAGE", "") == "matrix") shell.openPage(dr_ui::PG_MDST);
        shell.panel.tick();
        shell.palette.tick();
        auto img = shell.createComponentSnapshot(shell.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        /* (for the manual's tools: SECTIONS=<file> writes each section's area and name tab, in the picture's pixels) */
        auto sj = juce::SystemStats::getEnvironmentVariable("SECTIONS", "");
        if (sj.isNotEmpty()) {
            juce::String js = "{\"w\":" + juce::String(img.getWidth()) + ",\"h\":" + juce::String(img.getHeight()) + ",\"sections\":[";
            int n = 0;
            for (auto &s : shell.panel.zoomSections()) {
                auto a = s.area * scale, t = s.tab * scale;
                js << (n++ ? "," : "") << "{\"area\":[" << a.getX() << "," << a.getY() << "," << a.getWidth() << "," << a.getHeight()
                   << "],\"tab\":[" << t.getX() << "," << t.getY() << "," << t.getWidth() << "," << t.getHeight() << "]}";
            }
            js << "]}";
            juce::File(sj).replaceWithText(js);
            for (int i = 0; i < (int)shell.panel.zoomSections().size(); i++) std::cout << i << " " << shell.panel.sectionArea("").isEmpty() << "\n";
        }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
