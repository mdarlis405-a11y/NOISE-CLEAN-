#include "PluginProcessor.h"
#include "PluginEditor.h"

NoiseCleanProcessor::NoiseCleanProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout NoiseCleanProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto db = [] (float v, int) { return v <= -59.9f ? String ("OFF") : String (v, 1) + " dB"; };

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "noise", 1 }, "Noise",
                    NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 2.2f), -60.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (db)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "voice", 1 }, "Voice",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (db)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "reverb", 1 }, "Voice Reverb",
                    NormalisableRange<float> (-60.0f, 12.0f, 0.1f, 2.2f), -12.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction (db)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "strength", 1 }, "Strength",
                    NormalisableRange<float> (0.5f, 2.5f, 0.01f), 1.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (int (v * 100)) + " %"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "room", 1 }, "Room",
                    NormalisableRange<float> (0.2f, 2.0f, 0.01f, 0.6f), 0.6f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " s"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "learn", 1 }, "Learn", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "ai", 1 }, "TRY", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Listen Removed", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Link", false));

    for (auto id : { "Noise", "Voice", "Reverb" })
    {
        const String s (id);
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "solo" + s, 1 }, "Solo " + s, false));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "mute" + s, 1 }, "Mute " + s, false));
    }

    return { p.begin(), p.end() };
}

bool NoiseCleanProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void NoiseCleanProcessor::prepareToPlay (double sampleRate, int)
{
    cleaner.prepare (sampleRate, juce::jmax (1, getTotalNumOutputChannels()));
    setLatencySamples (cleaner.getLatencySamples());
    outGain.reset (sampleRate, 0.05);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("output")->load()));
    if (! pendingProfile.empty()) profilePending.store (true);
}

void NoiseCleanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (clearRequested.exchange (false))
        cleaner.clearLearnedProfile();

    if (profilePending.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (profileLock);
        if (lock.isLocked())
        {
            cleaner.setLearnedProfile (pendingProfile);
            profilePending.store (false);
        }
    }

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto on  = [&] (const juce::String& id) { return apvts.getRawParameterValue (id)->load() > 0.5f; };

    float gN = dbToGainOff (get ("noise"));
    float gV = juce::Decibels::decibelsToGain (get ("voice"), -100.0f);
    float gR = dbToGainOff (get ("reverb"));

    const bool sN = on ("soloNoise"), sV = on ("soloVoice"), sR = on ("soloReverb");
    if (sN || sV || sR)
    {
        if (! sN) gN = 0.0f;
        if (! sV) gV = 0.0f;
        if (! sR) gR = 0.0f;
        // en solo la parte suena a 0 dB aunque su perilla este en OFF, para poder escucharla
        if (sN && gN == 0.0f) gN = 1.0f;
        if (sR && gR == 0.0f) gR = 1.0f;
    }
    if (on ("muteNoise"))  gN = 0.0f;
    if (on ("muteVoice"))  gV = 0.0f;
    if (on ("muteReverb")) gR = 0.0f;

    frisao::CleanerParams cp;
    cp.noiseGain  = gN;
    cp.voiceGain  = gV;
    cp.reverbGain = gR;
    cp.strength   = get ("strength");
    cp.t60        = get ("room");
    cp.learn      = on ("learn");
    cp.useLearned = true;
    cp.aiMode     = on ("ai");
    cp.delta      = on ("delta");
    cp.bypass     = on ("bypass");
    cleaner.setParams (cp);

    const int nCh = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    cleaner.process (buffer.getArrayOfWritePointers(), nCh, buffer.getNumSamples());

    outGain.setTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < nCh; ++c)
            buffer.getWritePointer (c)[i] *= g;
    }
}

juce::AudioProcessorEditor* NoiseCleanProcessor::createEditor()
{
    return new NoiseCleanEditor (*this);
}

void NoiseCleanProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("learn", false, nullptr);

    const auto prof = cleaner.getLearnedProfile();
    if (! prof.empty())
    {
        juce::MemoryBlock mb (prof.data(), prof.size() * sizeof (float));
        state.setProperty ("noiseProfile", mb.toBase64Encoding(), nullptr);
    }
    else
    {
        state.removeProperty ("noiseProfile", nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NoiseCleanProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    const auto b64 = tree.getProperty ("noiseProfile").toString();
    tree.removeProperty ("noiseProfile", nullptr);
    apvts.replaceState (tree);

    // nunca arrancar el proyecto con LEARN encendido
    if (auto* l = apvts.getParameter ("learn"))
        l->setValueNotifyingHost (0.0f);

    if (b64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (b64) && mb.getSize() % sizeof (float) == 0)
        {
            const juce::SpinLock::ScopedLockType lock (profileLock);
            pendingProfile.assign ((const float*) mb.getData(),
                                   (const float*) mb.getData() + mb.getSize() / sizeof (float));
            profilePending.store (true);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NoiseCleanProcessor();
}
