#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

const juce::StringArray& Grave808Processor::slotTypeNames()
{
    static const juce::StringArray n { "Off", "Fold", "Attack", "Crush", "Saturate", "Clip", "Ring" };
    return n;
}

static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

APVTS::ParameterLayout Grave808Processor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pctAttrs = AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    auto dbAttrs  = AudioParameterFloatAttributes().withLabel ("dB");
    auto hzAttrs  = AudioParameterFloatAttributes().withLabel ("Hz");

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "drive", 1 }, "Drive",
                 NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 6.0f, dbAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chaos", 1 }, "Chaos",
                 NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, pctAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fat", 1 }, "Fat",
                 NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f, pctAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                 NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, pctAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "guard", 1 }, "Bass Guard",
                 NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, pctAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "guardHz", 1 }, "Guard Freq",
                 NormalisableRange<float> (30.0f, 150.0f, 1.0f), 70.0f, hzAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output",
                 NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, dbAttrs));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mood", 1 }, "Mood (Calm to Dist)",
                 NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
                 AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                 { return v < -0.02f ? "Calm " + String (roundToInt (-v * 100.0f)) + "%"
                        : v >  0.02f ? "Dist " + String (roundToInt (v * 100.0f)) + "%" : String ("Neutral"); })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone",
                 NormalisableRange<float> (200.0f, 20000.0f, 1.0f, 0.3f), 20000.0f, hzAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "soften", 1 }, "Soften",
                 NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, pctAttrs));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sub", 1 }, "Sub Boost",
                 NormalisableRange<float> (-6.0f, 9.0f, 0.1f), 0.0f, dbAttrs));

    for (int s = 1; s <= g808::kNumSlots; ++s)
    {
        const String pre = "s" + String (s);
        const String nm  = "FX" + String (s) + " ";
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pre + "type", 1 }, nm + "Type",
                     slotTypeNames(), s == 1 ? 1 : 0));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "amt", 1 }, nm + "Amount",
                     NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, pctAttrs));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "tone", 1 }, nm + "Tone",
                     NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.7f, pctAttrs));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pre + "mix", 1 }, nm + "Mix",
                     NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, pctAttrs));
    }
    return { p.begin(), p.end() };
}

Grave808Processor::Grave808Processor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool Grave808Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void Grave808Processor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    setLatencySamples (g808::Engine::latency());
}

void Grave808Processor::readParams (g808::Params& p) const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    p.driveDb = get ("drive");  p.chaos = get ("chaos"); p.fat = get ("fat");
    p.mix = get ("mix");        p.guard = get ("guard"); p.guardHz = get ("guardHz");
    p.outDb = get ("out");
    p.mood = get ("mood"); p.toneHz = get ("tone"); p.soften = get ("soften"); p.subDb = get ("sub");
    for (int s = 0; s < g808::kNumSlots; ++s)
    {
        const juce::String pre = "s" + juce::String (s + 1);
        auto& sp = p.slot[(size_t) s];
        sp.type = juce::roundToInt (get (pre + "type"));
        sp.amt  = get (pre + "amt");
        sp.tone = get (pre + "tone");
        sp.mix  = get (pre + "mix");
    }
}

void Grave808Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    g808::Params p;
    readParams (p);
    engine.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples(), p);
}

// ---------------------------------------------------------------- state
void Grave808Processor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void Grave808Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

// ---------------------------------------------------------------- presets
namespace
{
struct PresetValue { const char* id; float v; };
struct Preset { const char* name; std::vector<PresetValue> vals; };

// Every preset starts from a blank slate (see setCurrentProgram) then sets these.
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Clean Sub Lift", { {"drive", 4}, {"fat", 0.45f}, {"guard", 0.9f}, {"chaos", 0},
                              {"s1type", 4}, {"s1amt", 0.25f}, {"s1tone", 0.5f}, {"s1mix", 0.5f} } },
        { "Calm Velvet",    { {"mood", -0.85f}, {"sub", 3}, {"fat", 0.2f}, {"guard", 0.9f}, {"s1type", 0} } },
        { "Gritty Fold",    { {"drive", 8}, {"fat", 0.4f}, {"guard", 0.7f},
                              {"s1type", 1}, {"s1amt", 0.55f}, {"s1tone", 0.7f}, {"s1mix", 0.7f},
                              {"s2type", 2}, {"s2amt", 0.4f}, {"s2tone", 0.8f} } },
        { "Crushed Attack", { {"drive", 6}, {"fat", 0.5f}, {"guard", 0.8f},
                              {"s1type", 2}, {"s1amt", 0.8f}, {"s1tone", 0.9f},
                              {"s2type", 3}, {"s2amt", 0.55f}, {"s2tone", 0.2f}, {"s2mix", 0.45f} } },
        { "Chaos Growl",    { {"drive", 12}, {"chaos", 0.65f}, {"fat", 0.7f}, {"guard", 0.55f},
                              {"s1type", 1}, {"s1amt", 0.8f}, {"s1tone", 0.6f},
                              {"s2type", 6}, {"s2amt", 0.35f}, {"s2tone", 0.3f}, {"s2mix", 0.35f},
                              {"s3type", 5}, {"s3amt", 0.5f}, {"s3tone", 0.5f} } },
    };
    return p;
}
} // namespace

int Grave808Processor::getNumPrograms() { return (int) presets().size(); }

const juce::String Grave808Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? presets()[(size_t) i].name : juce::String();
}

void Grave808Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;

    // blank slate: defaults for everything, slots off
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
            r->setValueNotifyingHost (r->getDefaultValue());
    for (int s = 1; s <= g808::kNumSlots; ++s)
        if (auto* r = apvts.getParameter ("s" + juce::String (s) + "type"))
            r->setValueNotifyingHost (r->convertTo0to1 (0.0f));

    for (auto& v : presets()[(size_t) index].vals)
        if (auto* r = apvts.getParameter (v.id))
            r->setValueNotifyingHost (r->convertTo0to1 (v.v));
}

// ---------------------------------------------------------------- randomize / mutate
void Grave808Processor::perturb (bool full)
{
    auto setNorm = [this] (const juce::String& id, float n)
    {
        if (auto* r = apvts.getParameter (id))
            r->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n));
    };
    auto cur = [this] (const juce::String& id) { return apvts.getParameter (id)->getValue(); };
    auto jitter = [this] (float amount) { return (rng.nextFloat() - 0.5f) * 2.0f * amount; };

    if (full)
    {
        setNorm ("drive", 0.45f + rng.nextFloat() * 0.3f); // roughly +4..+15 dB
        setNorm ("chaos", rng.nextFloat() * 0.7f);
        setNorm ("fat",   0.15f + rng.nextFloat() * 0.7f);
        setNorm ("mood",  0.5f + rng.nextFloat() * 0.5f);
    }
    else
    {
        for (auto* id : { "drive", "chaos", "fat" }) setNorm (id, cur (id) + jitter (0.08f));
    }

    for (int s = 1; s <= g808::kNumSlots; ++s)
    {
        const juce::String pre = "s" + juce::String (s);
        if (full)
        {
            const bool on = rng.nextFloat() < (s <= 2 ? 0.85f : 0.5f);
            const int type = on ? 1 + rng.nextInt (g808::kNumSlotTypes - 1) : 0;
            setNorm (pre + "type", (float) type / (float) (g808::kNumSlotTypes - 1));
            setNorm (pre + "amt",  rng.nextFloat());
            setNorm (pre + "tone", rng.nextFloat());
            setNorm (pre + "mix",  0.4f + rng.nextFloat() * 0.6f);
        }
        else
        {
            for (auto* f : { "amt", "tone", "mix" }) setNorm (pre + f, cur (pre + f) + jitter (0.1f));
            if (rng.nextFloat() < 0.08f)
                setNorm (pre + "type", (float) rng.nextInt (g808::kNumSlotTypes) / (float) (g808::kNumSlotTypes - 1));
        }
    }
}

void Grave808Processor::randomizeSound() { perturb (true); }
void Grave808Processor::mutateSound()    { perturb (false); }

juce::AudioProcessorEditor* Grave808Processor::createEditor() { return new Grave808Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Grave808Processor(); }
