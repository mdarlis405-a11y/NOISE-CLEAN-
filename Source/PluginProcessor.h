#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "VoiceCleanerDSP.h"

class NoiseCleanProcessor : public juce::AudioProcessor
{
public:
    NoiseCleanProcessor();
    ~NoiseCleanProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NOISE CLEAN"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    float getUiScale() const { return (float) apvts.state.getProperty ("uiScale", 1.0f); }
    void setUiScale (float s) { apvts.state.setProperty ("uiScale", s, nullptr); }

    void clearNoiseProfile() { clearRequested.store (true); }

    juce::AudioProcessorValueTreeState apvts;
    frisao::VoiceCleaner cleaner;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float dbToGainOff (float db) const { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }

    juce::SmoothedValue<float> outGain;
    std::vector<float> pendingProfile;
    juce::SpinLock profileLock;
    std::atomic<bool> profilePending { false };
    std::atomic<bool> clearRequested { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseCleanProcessor)
};
