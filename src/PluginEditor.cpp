#include "PluginEditor.h"

namespace
{
const juce::Colour kBg      { 0xff12060d };
const juce::Colour kPanel   { 0xff1e0b17 };
const juce::Colour kAccent  { 0xffe0245e };
const juce::Colour kAccent2 { 0xff7a2cff };
const juce::Colour kText    { 0xfff2dfe8 };
}

void Grave808Editor::addKnob (Knob& k, const juce::String& id, const juce::String& text,
                              juce::Slider::SliderStyle style, int textW)
{
    k.slider.setSliderStyle (style);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, textW, 16);
    k.slider.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, kAccent2.withAlpha (0.35f));
    k.slider.setColour (juce::Slider::thumbColourId, kText);
    k.slider.setColour (juce::Slider::trackColourId, kAccent);
    k.slider.setColour (juce::Slider::backgroundColourId, kAccent2.withAlpha (0.3f));
    k.slider.setColour (juce::Slider::textBoxTextColourId, kText);
    k.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.slider.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (
                                                  proc.apvts.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (k.slider);
    k.label.setText (text, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setColour (juce::Label::textColourId, kText);
    k.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    addAndMakeVisible (k.label);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.slider);
}

Grave808Editor::Grave808Editor (Grave808Processor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    laf.setColour (juce::ComboBox::backgroundColourId, kPanel);
    laf.setColour (juce::ComboBox::textColourId, kText);
    laf.setColour (juce::ComboBox::outlineColourId, kAccent2);
    laf.setColour (juce::PopupMenu::backgroundColourId, kPanel);
    laf.setColour (juce::PopupMenu::textColourId, kText);
    laf.setColour (juce::TextButton::buttonColourId, kAccent2.darker (0.4f));
    laf.setColour (juce::TextButton::textColourOffId, kText);

    const auto rot = juce::Slider::RotaryHorizontalVerticalDrag;
    addKnob (mood,    "mood",    "MOOD   <  CALM  .  DISTORTION  >", juce::Slider::LinearHorizontal, 110);
    addKnob (tone,    "tone",    "TONE",       juce::Slider::LinearVertical, 64);
    addKnob (soften,  "soften",  "SOFTEN",     juce::Slider::LinearVertical, 64);
    addKnob (sub,     "sub",     "SUB BOOST",  juce::Slider::LinearVertical, 64);
    addKnob (drive,   "drive",   "DRIVE",      rot);
    addKnob (chaos,   "chaos",   "CHAOS",      rot);
    addKnob (fat,     "fat",     "FAT",        rot);
    addKnob (mix,     "mix",     "MIX",        rot);
    addKnob (guard,   "guard",   "BASS GUARD", rot);
    addKnob (guardHz, "guardHz", "GUARD HZ",   rot);
    addKnob (out,     "out",     "OUTPUT",     rot);

    for (int i = 0; i < g808::kNumSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        const juce::String pre = "s" + juce::String (i + 1);
        s.type.addItemList (Grave808Processor::slotTypeNames(), 1);
        addAndMakeVisible (s.type);
        s.typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pre + "type", s.type);
        addKnob (s.amt,  pre + "amt",  "AMT",  juce::Slider::LinearVertical, 40);
        addKnob (s.tone, pre + "tone", "TONE", juce::Slider::LinearVertical, 40);
        addKnob (s.mix,  pre + "mix",  "MIX",  juce::Slider::LinearVertical, 40);
    }

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    randomizeBtn.onClick = [this] { proc.randomizeSound(); };
    mutateBtn.onClick    = [this] { proc.mutateSound(); };
    addAndMakeVisible (randomizeBtn);
    addAndMakeVisible (mutateBtn);

    setSize (900, 640);
}

Grave808Editor::~Grave808Editor() { setLookAndFeel (nullptr); }

void Grave808Editor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setGradientFill (juce::ColourGradient (kAccent.withAlpha (0.25f), 0, 0, kAccent2.withAlpha (0.2f), (float) getWidth(), (float) getHeight(), false));
    g.fillRect (getLocalBounds());

    g.setColour (kAccent);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    g.drawText ("dustyiscool1", 20, 8, 420, 44, juce::Justification::centredLeft);
    g.setColour (kText.withAlpha (0.6f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("808 shaper  -  calm to destroyed", 22, 46, 300, 14, juce::Justification::centredLeft);

    auto panel = juce::Rectangle<float> (12.0f, 350.0f, (float) getWidth() - 24.0f, 278.0f);
    g.setColour (kPanel.withAlpha (0.85f));
    g.fillRoundedRectangle (panel, 8.0f);
    g.setColour (kAccent2.withAlpha (0.6f));
    g.drawRoundedRectangle (panel, 8.0f, 1.0f);
    g.setColour (kText.withAlpha (0.5f));
    g.setFont (juce::FontOptions (10.0f));
    g.drawText ("TONE SHAPING", 24, 354, 150, 12, juce::Justification::left);
    g.drawText ("FX CHAIN  (runs left to right)", 244, 354, 300, 12, juce::Justification::left);
}

void Grave808Editor::resized()
{
    auto area = getLocalBounds();
    auto top = area.removeFromTop (64).reduced (14, 8);
    mutateBtn.setBounds (top.removeFromRight (90));
    top.removeFromRight (8);
    randomizeBtn.setBounds (top.removeFromRight (110));
    top.removeFromRight (8);
    presetBox.setBounds (top.removeFromRight (170));

    auto moodArea = area.removeFromTop (74).reduced (24, 0);
    mood.label.setBounds (moodArea.removeFromTop (18));
    mood.slider.setBounds (moodArea);

    auto main = area.removeFromTop (190).reduced (10, 0);
    Knob* ks[] = { &drive, &chaos, &fat, &guard, &guardHz, &mix, &out };
    const int w = main.getWidth() / 7;
    for (auto* k : ks)
    {
        auto c = main.removeFromLeft (w);
        k->label.setBounds (c.removeFromTop (18));
        k->slider.setBounds (c.reduced (4));
    }

    auto lower = area.reduced (22, 22).withTrimmedTop (4);
    auto shaping = lower.removeFromLeft (210);
    for (Knob* k : { &tone, &soften, &sub })
    {
        auto c = shaping.removeFromLeft (70);
        k->label.setBounds (c.removeFromTop (16));
        k->slider.setBounds (c);
    }
    lower.removeFromLeft (14);

    const int sw = lower.getWidth() / g808::kNumSlots;
    for (auto& s : slots)
    {
        auto c = lower.removeFromLeft (sw).reduced (5, 0);
        s.type.setBounds (c.removeFromTop (24));
        c.removeFromTop (4);
        const int kw = c.getWidth() / 3;
        for (Knob* k : { &s.amt, &s.tone, &s.mix })
        {
            auto kc = c.removeFromLeft (kw);
            k->label.setBounds (kc.removeFromTop (14));
            k->slider.setBounds (kc);
        }
    }
}
