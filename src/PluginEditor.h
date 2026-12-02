#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class Grave808Editor : public juce::AudioProcessorEditor
{
public:
    explicit Grave808Editor (Grave808Processor&);
    ~Grave808Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct SlotUI
    {
        juce::ComboBox type;
        Knob amt, tone, mix;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt;
    };

    void addKnob (Knob&, const juce::String& id, const juce::String& text, juce::Slider::SliderStyle, int textW = 60);

    Grave808Processor& proc;
    juce::LookAndFeel_V4 laf;

    Knob mood, drive, chaos, fat, mix, guard, guardHz, out, tone, soften, sub;
    std::array<SlotUI, g808::kNumSlots> slots;
    juce::TextButton randomizeBtn { "RANDOMIZE" }, mutateBtn { "MUTATE" };
    juce::ComboBox presetBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Grave808Editor)
};
