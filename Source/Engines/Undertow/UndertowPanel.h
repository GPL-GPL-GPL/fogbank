#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../../PluginProcessor.h"
#include "../../Shared/Widgets.h"

namespace bass
{
// The Undertow engine's control surface (1000x620 design space; the host
// header occupies y < 52). Mirrors FogbankPanel's structure: macro hero row,
// sectioned clusters, tooltips on every control, LFO overlay editors bound to
// shape-store slots 2/3.
class UndertowPanel : public juce::Component
{
public:
    explicit UndertowPanel (fog::FogbankProcessor&);

private:
    void addKnob (std::unique_ptr<fog::Knob>& slot, const char* paramId, const juce::String& name,
                  const juce::String& tooltip, bool macro = false);
    void addChoice (std::unique_ptr<fog::Choice>& slot, const char* paramId, const juce::String& name,
                    const juce::String& tooltip);
    void addCaption (const juce::String& text, int x, int y, int w);
    void layout();
    void openLfoOverlay (int localSlot);

    fog::FogbankProcessor& proc;
    juce::TextButton lfo1Btn { "LFO 1" }, lfo2Btn { "LFO 2" };
    std::unique_ptr<juce::Component> lfoOverlay;
    fog::PanelCanvas panels;
    std::vector<fog::Section> sections;
    std::vector<std::unique_ptr<juce::Label>> captions;

    std::unique_ptr<fog::Knob> macWeight, macMorph, macCrunch, macAir, macSpace, macSlide;
    std::unique_ptr<fog::Knob> subLevel, subHarm, subDrive, rumble, subA, subD, subS, subR;
    std::unique_ptr<fog::Knob> split, clickLevel, clickTone, clickDecay;
    std::unique_ptr<fog::Choice> topTable, topCoarse, uniCount;
    std::unique_ptr<fog::Knob> topMorph, topLevel, topFine, uniDetune, uniSpread;
    std::unique_ptr<fog::Knob> cutoff, reso, fltEnv, fltTrack;
    std::unique_ptr<fog::Knob> ampA, ampD, ampS, ampR, modA, modD, modMorph;
    std::unique_ptr<fog::Knob> dropAmt, dropTime, glide;
    std::unique_ptr<fog::Choice> trigMode;
    std::unique_ptr<fog::Knob> crunch, choAmt, width, outGain;
    std::unique_ptr<fog::Choice> driveMode, dlyTime;
    std::unique_ptr<fog::Knob> dlyFb, dlyMix, revMix, revSize, airShelf, airNoise;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UndertowPanel)
};

} // namespace bass
