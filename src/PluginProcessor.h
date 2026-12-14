/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (OASE) */
/* MWave as a plugin (VST3; AU on the Mac; LV2 on Linux) and a standalone app: the engine (dsp/dr.h), its
 * parameters for the host (automation, MIDI learn through the host, saved with the project), the factory programs as
 * the host's programs, MIDI in (MPE too), the host's tempo, the user's own programs, COMPARE, the phone remote. */
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "dr.h"
#include "presets.h"
#include "SwtdRemote.h"

class DrProcessor : public juce::AudioProcessor
{
public:
    DrProcessor();
    ~DrProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MWave"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    /* the host sees the factory patches only: its program list keeps its length when the user writes a patch
       (a longer list than the host knows made it pull the patch back to the last factory one) */
    int getNumPrograms() override { return DR_NPRESETS; }
    int getCurrentProgram() override { return program < DR_NPRESETS ? program : hostProgram; }
    void setCurrentProgram(int index) override;
    /* all patches, the user's too (the panel's list) */
    int numPatches() const { return DR_NPRESETS + (int)userPresets.size(); }
    int currentPatch() const { return program; }
    juce::String patchName(int index) { return getProgramName(index); }
    void loadPatch(int index);
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String &) override {}

    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    /* the user's own programs: files in Documents/MWave/Programs, after the factory ones */
    struct UserPreset { juce::String name; std::vector<float> v; };
    std::vector<UserPreset> userPresets;
    static juce::File presetFolder();
    void loadUserPresets(const juce::File &folder = presetFolder());
    int savePreset(const juce::String &name, const juce::File &folder = presetFolder());
    void programValues(int index, std::vector<float> &v);
    /* COMPARE: the program as it was stored, against the one being edited */
    bool comparing = false;
    void toggleCompare();
    bool edited() const;

    juce::AudioProcessorValueTreeState apvts;
    static juce::String paramId(int i) { return dr_param_info(i)->id; }
    juce::RangedAudioParameter *param(int i) const { return params[(size_t)i]; }
    float value(int i) const { auto *p = params[(size_t)i]; return p->convertFrom0to1(p->getValue()); }
    void setValue(int i, float v);

    std::atomic<int> panicRequest{0};
    std::atomic<float> uiScale{0.5f}, uiScaleCompact{0.5f};   /* the window's size (the long top's, compact's), saved with the project */
    std::atomic<int> uiLayout{1};              /* 0: the long top, 1: compact (three rows) */
    std::atomic<int> uiPalette{0};             /* the fader palette folded out */
    std::atomic<int> uiFinish{0};              /* the panel: 0 light (brushed aluminium), 1 dark (graphite) */
    std::atomic<int> uiLcd{0};                 /* the display: 0 yellow-green, 1 blue */
    std::atomic<int> uiTint{0};                /* the fields: 0 neon cyan, 1 neon orange */
    static void rememberTint(int t);
    static int lastLook(const char *what, int def);
    static void rememberLook(int finish, int lcd);
    static float lastScale(bool compact = false);
    static int lastLayout();
    static int lastPalette();
    static void rememberUi(float s, float sc, int layout, int palette);

    /* the editor's own playing (its keys, its wheels): queued, played in the next block */
    void uiNote(int note, float vel);           /* vel 0: off */
    void uiWheel(float v);
    void uiBend(float v);
    std::atomic<float> wheelShown{0.0f}, bendShown{0.0f}, pressShown{0.0f};

    /* for the panel (written each block) */
    std::atomic<float> meter{0.0f};
    std::atomic<int> voices{0}, overload{0}, arpStep{-1};
    std::atomic<float> lfoShown[4], envShown[3];
    std::atomic<int> midiActivity{0};
    std::atomic<bool> keyDown[128];
    double hostBpm = 0;

private:
    dr_t *engine = nullptr;
    std::vector<juce::RangedAudioParameter *> params;
    std::vector<std::atomic<float> *> raw;
    float sent[DR_NPARAM];
    std::vector<float> scratch, stored, edits;
    int program = 1, hostProgram = 1;
    juce::CriticalSection stateLock;
    juce::SpinLock uiLock;
    struct UiEvent { int type, a; float v; };
    std::vector<UiEvent> uiEvents;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi(const juce::MidiMessage &m);
    void sendParams(bool all);
    void snapshotStored();

public:
    /* the phone remote (swtd-remote/): the main controls from a phone on the Wi-Fi */
    swtd::remote::Remote remote{"MWave", juce::Colour(0xffd9b56a), this};

private:
    void setupRemote();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrProcessor)
};
