#pragma once

#include <array>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace vox
{
namespace col
{
    const juce::Colour bg        { 0xff111215 };
    const juce::Colour panel     { 0xff222327 };
    const juce::Colour panelEdge { 0xff2f3036 };
    const juce::Colour screen    { 0xff08090b };
    const juce::Colour text      { 0xffb9bcc4 };
    const juce::Colour textDim   { 0xff6c6f78 };
    const juce::Colour accent    { 0xff2f63ff };
    const juce::Colour accent2   { 0xff6fa0ff };
    const juce::Colour solo      { 0xff3f7bff };
    const juce::Colour mute      { 0xffff8a3d };
    const juce::Colour cyan      { 0xff5cc8ff };   // azul clarito
    const juce::Colour violet    { 0xff1f3fd1 };   // azul oscuro
    const juce::Colour lightBlue { 0xff5cc8ff };
    const juce::Colour red       { 0xffff4d5a };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (frisao::VoiceCleaner& c) : cleaner (c) {}
    void update (double sampleRate);
    void paint (juce::Graphics&) override;
    void setIntro (float p) { intro = p; }
    void setDelta (bool d) { delta = d; }
    void setTryGlow (juce::Rectangle<float> r, bool on, float flash) { tryRect = r; tryOn = on; tryFlash = flash; }
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; }
    void mouseExit (const juce::MouseEvent&) override  { hovered = false; }

private:
    float xForFreq (float f) const;
    float yForDb (float db, juce::Rectangle<float> r) const;

    frisao::VoiceCleaner& cleaner;
    static constexpr int numPoints = 220;
    std::array<float, numPoints> inDb {}, outDb {};
    double sr = 48000.0;
    float intro = 1.0f;
    bool delta = false, hovered = false;
    float peakX = -1.0f, peakY = 0.0f, reduction = 0.0f;
    juce::Rectangle<float> tryRect;
    bool tryOn = false;
    float tryFlash = 0.0f;
};

// Columna de una parte (Noise / Voice / Voice Reverb): numero, nombre, S, M, perilla y medidor
class PartPanel : public juce::Component
{
public:
    PartPanel (juce::AudioProcessorValueTreeState&, const juce::String& paramId,
               const juce::String& suffix, const juce::String& title,
               const juce::String& index, std::atomic<float>& level);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick();

    juce::Slider knob;
    juce::ToggleButton soloBtn { "S" }, muteBtn { "M" };

private:
    juce::String title, index;
    std::atomic<float>& level;
    float shown = -100.0f, animPos = -1.0f;
    bool hovered = false;
    juce::Rectangle<int> meterArea;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAtt, muteAtt;
};
// Boton con icono de auriculares: escuchar solo lo que se quita
class ListenButton : public juce::Button
{
public:
    ListenButton() : juce::Button ("LISTEN") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};
} // namespace vox

// Boton de encendido (bypass)
namespace vox
{
class PowerButton : public juce::Button
{
public:
    PowerButton() : juce::Button ("POWER") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;   // toggle ON = bypass
};
}

namespace vox
{
// Boton LINK: icono de cadena; enlaza las dos perillas
class LinkButton : public juce::Button
{
public:
    LinkButton() : juce::Button ("LINK") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};
}

// Toda la interfaz, a tamano 760 x 600; el editor la escala a 100 / 125 / 150 %
class MainView : public juce::Component, private juce::Timer
{
public:
    MainView (NoiseCleanProcessor&, std::function<void (float)> onScaleChange);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 760, baseH = 600;

private:
    void timerCallback() override;

    NoiseCleanProcessor& proc;
    std::function<void (float)> onScale;
    vox::LookAndFeel lnf;

    vox::SpectrumView spectrum;
    vox::PartPanel noisePanel, reverbPanel;   // VOICE queda fija a 0 dB

    juce::TextButton learnBtn { "LEARN" }, clearBtn { "CLEAR" }, aiBtn { "TRY" }, scaleBtn { "100%" };
    vox::ListenButton listenBtn;
    vox::PowerButton powerBtn;
    vox::LinkButton linkBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> learnAtt, aiAtt, listenAtt, powerAtt, linkAtt;
    double lastNoiseNorm = 0.0, lastReverbNorm = 0.0;
    bool linking = false;
    void knobMoved (juce::Slider& moved, double& lastMoved, juce::Slider& other, double& lastOther);
    float intro = 0.0f, pulse = 0.0f, tryFlash = 0.0f;
    bool lastBypass = false, lastTry = false;
    juce::Image grain;

    juce::Rectangle<int> deckArea;
    juce::String profileText { "NOISE PROFILE: AUTO" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};

class NoiseCleanEditor : public juce::AudioProcessorEditor
{
public:
    explicit NoiseCleanEditor (NoiseCleanProcessor&);
    void resized() override;

private:
    void applyScale (float s);

    NoiseCleanProcessor& proc;
    MainView view;
    float scale = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoiseCleanEditor)
};
