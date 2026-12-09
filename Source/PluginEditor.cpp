#include "PluginEditor.h"

namespace vox
{
static juce::Font uiFont (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

// letra fina, la misma del titulo (para numeros)
static juce::Font thinFont (float size, float kerning = 0.03f)
{
    return juce::Font (juce::FontOptions (size).withStyle ("Light")).withExtraKerningFactor (kerning);
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    // Perilla "suave": cuerpo grafito con luz y sombra (neumorfica), arco azul luminoso
    // pegado al borde y el valor grande dentro.
    using namespace juce;
    auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float size = jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float R = size * 0.5f;
    const float bodyR = R * 0.78f;
    const float litPos = (float) s.getProperties().getWithDefault ("animPos", pos);
    const float angle  = start + pos * (end - start);
    const float litAng = start + litPos * (end - start);
    auto pt = [&] (float rad, float a) { return Point<float> (c.x + rad * std::sin (a), c.y - rad * std::cos (a)); };
    const bool solo = (bool) s.getProperties().getWithDefault ("solo", false);

    // sombra oscura abajo-derecha
    for (int i = 12; i >= 1; --i)
    {
        const float rr = bodyR + (float) i * 1.4f;
        g.setColour (Colours::black.withAlpha (0.05f));
        g.fillEllipse (c.x - rr + (float) i * 0.6f, c.y - rr + (float) i * 1.1f, rr * 2.0f, rr * 2.0f);
    }
    // luz suave arriba-izquierda
    for (int i = 6; i >= 1; --i)
    {
        const float rr = bodyR + (float) i * 1.2f;
        g.setColour (Colours::white.withAlpha (0.012f));
        g.fillEllipse (c.x - rr - (float) i * 0.7f, c.y - rr - (float) i * 0.9f, rr * 2.0f, rr * 2.0f);
    }

    // cuerpo
    ColourGradient body (Colour (0xff2a2c32), c.x - bodyR * 0.45f, c.y - bodyR * 0.6f,
                         Colour (0xff121316), c.x + bodyR * 0.6f, c.y + bodyR * 0.9f, true);
    body.addColour (0.55, Colour (0xff1b1c20));
    g.setGradientFill (body);
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    // borde: luz fina arriba, sombra abajo
    ColourGradient edge (Colours::white.withAlpha (0.16f), c.x, c.y - bodyR,
                         Colours::black.withAlpha (0.5f), c.x, c.y + bodyR, false);
    g.setGradientFill (edge);
    g.drawEllipse (c.x - bodyR + 0.5f, c.y - bodyR + 0.5f, bodyR * 2.0f - 1.0f, bodyR * 2.0f - 1.0f, 1.0f);

    // arco de valor pegado al borde, con brillo
    if (litPos > 0.003f)
    {
        const float arcR = bodyR - 3.5f;
        Path arc;
        arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, start, litAng, true);
        const Colour a1 = solo ? col::accent2 : col::cyan;
        const Colour a2 = solo ? col::accent2 : col::accent;
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (a1.withAlpha (0.06f * (float) (4 - i)));
            g.strokePath (arc, PathStrokeType (3.0f + (float) i * 4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        // se desvanece al principio, como una estela
        ColourGradient tail (a2.withAlpha (0.0f), pt (arcR, start).x, pt (arcR, start).y,
                             a1, pt (arcR, litAng).x, pt (arcR, litAng).y, false);
        g.setGradientFill (tail);
        g.strokePath (arc, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));

        // resplandor blanco sobre el neon (mas fuerte hacia la punta)
        ColourGradient whiteGlow (Colours::white.withAlpha (0.0f), pt (arcR, start).x, pt (arcR, start).y,
                                  Colours::white.withAlpha (0.16f), pt (arcR, litAng).x, pt (arcR, litAng).y, false);
        g.setGradientFill (whiteGlow);
        for (float wdt : { 16.0f, 10.0f, 6.0f })   // aura blanquecina en capas
            g.strokePath (arc, PathStrokeType (wdt, PathStrokeType::curved, PathStrokeType::rounded));
        ColourGradient whiteCore (Colours::white.withAlpha (0.0f), pt (arcR, start).x, pt (arcR, start).y,
                                  Colours::white.withAlpha (0.75f), pt (arcR, litAng).x, pt (arcR, litAng).y, false);
        g.setGradientFill (whiteCore);
        g.strokePath (arc, PathStrokeType (1.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // punto de luz en la punta
        const auto tip = pt (arcR, litAng);
        ColourGradient tipGlow (Colours::white.withAlpha (0.6f), tip.x, tip.y, Colours::white.withAlpha (0.0f), tip.x + 18.0f, tip.y, true);
        g.setGradientFill (tipGlow);
        g.fillEllipse (Rectangle<float> (36.0f, 36.0f).withCentre (tip));
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (3.6f, 3.6f).withCentre (tip));
    }

    // muesca indicadora en el borde
    g.setColour (Colours::white.withAlpha (s.isEnabled() ? 0.85f : 0.4f));
    g.drawLine (Line<float> (pt (bodyR * 0.70f, angle), pt (bodyR * 0.90f, angle)), 2.0f);

    // valor grande y nombre dentro
    String txt = s.getTextFromValue (s.getValue());
    String unit;
    if (txt.endsWith (" dB")) { txt = txt.dropLastCharacters (3); unit = "dB"; }
    g.setColour (Colours::white.withAlpha (0.88f));
    g.setFont (thinFont (bodyR * 0.36f, 0.0f));
    g.drawText (txt, Rectangle<float> (bodyR * 1.6f, bodyR * 0.42f).withCentre (c.translated (0.0f, -bodyR * 0.08f)), Justification::centred);
    g.setColour (col::textDim);
    g.setFont (uiFont (bodyR * 0.11f, true).withExtraKerningFactor (0.18f));
    const String label = unit.isNotEmpty() ? s.getName() + "  " + unit : s.getName();
    g.drawText (label.toUpperCase(), Rectangle<float> (bodyR * 1.6f, bodyR * 0.2f).withCentre (c.translated (0.0f, bodyR * 0.26f)), Justification::centred);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    auto circle = r.withSizeKeepingCentre (d, d);
    const bool isSolo = b.getButtonText() == "S";
    const auto onCol = isSolo ? col::solo : col::mute;

    if (b.getToggleState())
    {
        g.setColour (onCol);
        g.fillEllipse (circle);
        g.setColour (juce::Colours::white);
    }
    else
    {
        g.setColour (juce::Colour (0xff1a1b1e));
        g.fillEllipse (circle);
        g.setColour (highlighted ? col::text : col::panelEdge.brighter (0.3f));
        g.drawEllipse (circle, 1.0f);
        g.setColour (highlighted ? col::text : col::textDim);
    }
    g.setFont (uiFont (d * 0.48f, true));
    g.drawText (b.getButtonText(), circle, juce::Justification::centred);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hl, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState() && b.isEnabled();
    g.setOpacity (b.isEnabled() ? 1.0f : 0.4f);
    if (on && b.getButtonText() == "TRY")
        g.setColour (col::lightBlue.withAlpha (0.7f));   // azul clarito, 30 % transparente
    else
        g.setColour (on ? col::accent : (down ? juce::Colour (0xff2b2c31) : juce::Colour (0xff1c1d20)));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on && b.getButtonText() == "TRY" ? col::lightBlue.withAlpha (0.8f) : on ? col::accent2 : (hl ? col::text.withAlpha (0.6f) : col::panelEdge.brighter (0.25f)));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);

    if (on && b.getButtonText() == "TRY")
    {
        // linea blanca fina por dentro y brillo arriba, como el neon de las perillas
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (1.5f), (r.getHeight() - 3.0f) * 0.5f, 0.8f);
        juce::ColourGradient top (juce::Colours::white.withAlpha (0.18f), 0.0f, r.getY(), juce::Colours::white.withAlpha (0.0f), 0.0f, r.getCentreY(), false);
        g.setGradientFill (top);
        g.fillRoundedRectangle (r.reduced (1.0f), (r.getHeight() - 2.0f) * 0.5f);
    }
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return uiFont (juce::jmin (12.0f, (float) h * 0.5f), true);
}

//==============================================================================
float SpectrumView::xForFreq (float f) const
{
    const float w = (float) getWidth();
    return w * std::log (f / 20.0f) / std::log (20000.0f / 20.0f);
}

float SpectrumView::yForDb (float db, juce::Rectangle<float> r) const
{
    const float t = juce::jlimit (0.0f, 1.0f, (db + 100.0f) / 100.0f);
    return r.getBottom() - t * r.getHeight();
}

void SpectrumView::update (double sampleRate)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    const int bins = cleaner.numBinsForUI.load();
    if (bins < 8) return;
    const int N = (bins - 1) * 2;

    for (int i = 0; i < numPoints; ++i)
    {
        const float f0 = 20.0f * std::pow (1000.0f, (float) i / numPoints);
        const float f1 = 20.0f * std::pow (1000.0f, (float) (i + 1) / numPoints);
        int k0 = juce::jlimit (1, bins - 1, (int) std::floor (f0 * N / sr));
        int k1 = juce::jlimit (k0, bins - 1, (int) std::floor (f1 * N / sr));
        float pi = 0.0f, po = 0.0f;
        for (int k = k0; k <= k1; ++k)
        {
            pi = std::max (pi, cleaner.inSpec[k].load (std::memory_order_relaxed));
            po = std::max (po, cleaner.outSpec[k].load (std::memory_order_relaxed));
        }
        const float di = 10.0f * std::log10 (pi + 1.0e-12f);
        const float dO = 10.0f * std::log10 (po + 1.0e-12f);
        inDb[(size_t) i]  = std::max (di, inDb[(size_t) i]  - 1.5f);
        outDb[(size_t) i] = std::max (dO, outDb[(size_t) i] - 1.5f);
    }

    // pico de la salida (la voz) y reduccion total
    int best = 0;
    for (int i = 1; i < numPoints; ++i)
        if (outDb[(size_t) i] > outDb[(size_t) best]) best = i;
    const float targetX = (float) best / (numPoints - 1);
    if (outDb[(size_t) best] > -85.0f)
    {
        peakX = peakX < 0.0f ? targetX : peakX + (targetX - peakX) * 0.25f;
        peakY = outDb[(size_t) juce::jlimit (0, numPoints - 1, juce::roundToInt (peakX * (numPoints - 1)))];
    }
    else peakX = -1.0f;

    const float red = juce::jmax (0.0f, cleaner.levelIn.load() - cleaner.levelOut.load());
    reduction += (red - reduction) * 0.12f;
}

void SpectrumView::paint (juce::Graphics& g)
{
    using namespace juce;
    auto bounds = getLocalBounds().toFloat();
    g.setColour (col::screen);
    g.fillRoundedRectangle (bounds, 10.0f);

    auto plot = bounds.withTrimmedTop (30.0f).withTrimmedBottom (22.0f);

    // animacion de arranque: el espectro se dibuja de izquierda a derecha
    Graphics::ScopedSaveState introClip (g);
    const float revealX = bounds.getWidth() * intro;
    if (intro < 1.0f)
        g.reduceClipRegion (Rectangle<float> (0.0f, 0.0f, revealX + 1.0f, bounds.getHeight()).toNearestInt());

    // rejilla horizontal punteada (cada 20 dB)
    for (float db = -80.0f; db <= -20.0f; db += 20.0f)
    {
        const float y = yForDb (db, plot);
        for (float x = 0.0f; x < bounds.getWidth(); x += 6.0f)
        {
            g.setColour (Colours::white.withAlpha (0.06f));
            g.fillRect (x, y, 2.0f, 1.0f);
        }
    }

    g.setFont (thinFont (10.5f));
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xForFreq (f);
        g.setColour (Colours::white.withAlpha (0.05f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (col::textDim);
        const String lbl = f >= 1000.0f ? String ((int) (f / 1000.0f)) + "k" : String ((int) f);
        g.drawText (lbl, Rectangle<float> (x - 20.0f, plot.getBottom() + 4.0f, 40.0f, 12.0f), Justification::centred);
    }

    const float w = plot.getWidth();
    auto px = [&] (int i) { return plot.getX() + w * (float) i / (numPoints - 1); };

    // entrada: relleno con degradado cian -> azul -> violeta segun la frecuencia
    Path fill;
    fill.startNewSubPath (px (0), plot.getBottom());
    for (int i = 0; i < numPoints; ++i) fill.lineTo (px (i), yForDb (inDb[(size_t) i], plot));
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();

    g.setColour (col::accent);
    g.fillPath (fill);
    // se difumina hacia abajo
    ColourGradient fade (col::screen.withAlpha (0.0f), 0.0f, plot.getY() + plot.getHeight() * 0.25f,
                         col::screen.withAlpha (0.88f), 0.0f, plot.getBottom(), false);
    g.setGradientFill (fade);
    g.fillPath (fill);

    // lo que se quita: zona entre entrada y salida rayada
    Path removed;
    removed.startNewSubPath (px (0), yForDb (inDb[0], plot));
    for (int i = 1; i < numPoints; ++i) removed.lineTo (px (i), yForDb (inDb[(size_t) i], plot));
    for (int i = numPoints - 1; i >= 0; --i) removed.lineTo (px (i), yForDb (std::min (outDb[(size_t) i], inDb[(size_t) i]), plot));
    removed.closeSubPath();
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (removed);
        g.setColour (col::screen.withAlpha (0.72f));
        g.fillPath (removed);
        g.setColour (col::accent2.withAlpha (0.30f));
        for (float x = -plot.getHeight(); x < bounds.getWidth(); x += 7.0f)
            g.drawLine (x, plot.getBottom(), x + plot.getHeight(), plot.getY(), 1.0f);
    }

    // salida: linea blanca
    Path outLine;
    for (int i = 0; i < numPoints; ++i)
    {
        const float y = yForDb (outDb[(size_t) i], plot);
        if (i == 0) outLine.startNewSubPath (px (i), y); else outLine.lineTo (px (i), y);
    }
    g.setColour (Colours::white.withAlpha (0.9f));
    g.strokePath (outLine, PathStrokeType (1.3f, PathStrokeType::curved));

    // chispa en el pico de la voz
    if (peakX >= 0.0f && intro >= 1.0f)
    {
        const Point<float> pk (plot.getX() + peakX * plot.getWidth(), yForDb (peakY, plot));
        ColourGradient glow (Colours::white.withAlpha (0.6f), pk.x, pk.y, Colours::white.withAlpha (0.0f), pk.x + 16.0f, pk.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (Rectangle<float> (32.0f, 32.0f).withCentre (pk));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (pk));
    }

    // reduccion total, grande y fina
    {
        auto box = Rectangle<float> (bounds.getRight() - 170.0f, 36.0f, 156.0f, 28.0f);
        const bool active = cleaner.levelIn.load() > -75.0f;
        g.setColour (Colours::white.withAlpha (active ? 0.55f : 0.25f));
        g.setFont (thinFont (26.0f, 0.02f));
        const String num = active ? String::fromUTF8 ("\xe2\x88\x92") + String (std::abs (reduction), 1) : String::fromUTF8 ("\xe2\x80\x94");
        g.drawText (num + " dB", box, Justification::centredRight);
        g.setColour (col::textDim.withAlpha (0.55f));
        g.setFont (uiFont (9.0f, true).withExtraKerningFactor (0.2f));
        g.drawText ("REDUCTION", Rectangle<float> (box.getX(), box.getBottom() + 4.0f, box.getWidth(), 12.0f), Justification::centredRight);
    }

    // leyenda
    auto legend = [&] (float x, const String& t, int kind)
    {
        auto sw = Rectangle<float> (x, 11.0f, 10.0f, 10.0f);
        if (kind == 0)
        {
            g.setGradientFill (ColourGradient (col::cyan, sw.getX(), 0.0f, col::violet, sw.getRight(), 0.0f, false));
            g.fillRect (sw);
        }
        else if (kind == 1)
        {
            g.setColour (Colours::white.withAlpha (0.9f));
            g.fillRect (sw);
        }
        else
        {
            Graphics::ScopedSaveState ss (g);
            g.setColour (col::screen.brighter (0.15f));
            g.fillRect (sw);
            g.setColour (col::accent2);
            g.reduceClipRegion (sw.toNearestInt());
            for (float k = 0.0f; k < 24.0f; k += 4.0f)
                g.drawLine (sw.getX() + k - 10.0f, sw.getBottom(), sw.getX() + k, sw.getY(), 1.0f);
            g.drawRect (sw, 1.0f);
        }
        g.setColour (col::text);
        g.setFont (uiFont (10.0f, true));
        g.drawText (t, Rectangle<float> (x + 15.0f, 9.0f, 70.0f, 14.0f), Justification::centredLeft);
    };
    legend (14.0f, "REMOVED", 2);
    if (hovered && ! delta)
    {
        g.setColour (col::textDim);
        g.setFont (uiFont (10.0f));
        g.drawText (String::fromUTF8 ("COLOUR = INPUT  \xc2\xb7  WHITE LINE = OUTPUT"),
                    Rectangle<float> (100.0f, 9.0f, 300.0f, 14.0f), Justification::centredLeft);
    }

    // halo del boton TRY (detras del boton, que va encima)
    if (tryOn || tryFlash > 0.01f)
    {
        for (int i = 4; i >= 1; --i)
        {
            const float grow = (float) i * (2.5f + 4.0f * tryFlash);
            auto hr = tryRect.expanded (grow);
            const float a = (tryOn ? 0.025f : 0.0f) + 0.035f * tryFlash;
            g.setColour (col::lightBlue.withAlpha (a * 2.0f));
            g.fillRoundedRectangle (hr, hr.getHeight() * 0.5f);
        }
        if (tryOn)
            for (int i = 6; i >= 1; --i)   // aura blanca suave
            {
                auto hr = tryRect.expanded ((float) i * 2.6f);
                g.setColour (Colours::white.withAlpha (0.04f));
                g.fillRoundedRectangle (hr, hr.getHeight() * 0.5f);
            }

    }



    if (intro < 1.0f)
    {
        ColourGradient scan (col::accent2.withAlpha (0.0f), revealX - 40.0f, 0.0f, col::accent2.withAlpha (0.9f), revealX, 0.0f, false);
        g.setGradientFill (scan);
        g.fillRect (revealX - 40.0f, 0.0f, 40.0f, bounds.getHeight());
        g.setColour (Colours::white);
        g.fillRect (revealX - 1.0f, 0.0f, 2.0f, bounds.getHeight());
    }
}

void ListenButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float d = jmin (r.getWidth(), r.getHeight());
    auto circle = r.withSizeKeepingCentre (d, d);
    const bool on = getToggleState();
    g.setColour (on ? col::red.withAlpha (0.14f) : Colour (0xff1c1d20));
    g.fillEllipse (circle);
    g.setColour (on ? col::red.withAlpha (0.7f) : (highlighted ? col::text.withAlpha (0.6f) : col::panelEdge.brighter (0.25f)));
    g.drawEllipse (circle, 1.0f);

    // icono de auriculares
    const Colour ic = on ? col::red.withAlpha (0.7f) : (highlighted ? Colours::white : col::text);
    const auto c = circle.getCentre();
    const float s = d * 0.26f;
    Path arc;
    arc.addCentredArc (c.x, c.y + s * 0.15f, s, s, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
    g.setColour (ic);
    g.strokePath (arc, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    g.fillRoundedRectangle (c.x - s - 1.2f, c.y, 3.2f, s * 1.1f, 1.2f);
    g.fillRoundedRectangle (c.x + s - 2.0f, c.y, 3.2f, s * 1.1f, 1.2f);
}

//==============================================================================
PartPanel::PartPanel (juce::AudioProcessorValueTreeState& s, const juce::String& paramId,
                      const juce::String& suffix, const juce::String& t,
                      const juce::String& idx, std::atomic<float>& lvl)
    : title (t), index (idx), level (lvl)
{
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    knob.setRepaintsOnMouseActivity (true);
    knob.setName (t == "VOICE REVERB" ? juce::String ("REVERB") : t);
    knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    knob.setDoubleClickReturnValue (true, (double) s.getParameter (paramId)->convertFrom0to1 (s.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (knob);
    addAndMakeVisible (soloBtn);
    addAndMakeVisible (muteBtn);

    knobAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, paramId, knob);
    soloAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "solo" + suffix, soloBtn);
    muteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "mute" + suffix, muteBtn);
}

void PartPanel::tick()
{
    // rayitas que se encienden con una transicion corta
    const float target = (float) knob.valueToProportionOfLength (knob.getValue());
    if (animPos < 0.0f) animPos = target;
    if (std::abs (target - animPos) > 0.001f)
    {
        animPos += (target - animPos) * 0.35f;
        if (std::abs (target - animPos) < 0.002f) animPos = target;
        knob.getProperties().set ("animPos", animPos);
        knob.repaint();
    }
    else if ((float) knob.getProperties().getWithDefault ("animPos", -1.0f) != target)
    {
        animPos = target;
        knob.getProperties().set ("animPos", target);
    }

    const bool h = isMouseOver (true);
    if (h != hovered) { hovered = h; repaint (meterArea); }

    const bool solo = soloBtn.getToggleState();
    if ((bool) knob.getProperties().getWithDefault ("solo", false) != solo)
    {
        knob.getProperties().set ("solo", solo);
        knob.repaint();
    }
    const float l = level.load();
    shown = l > shown ? l : shown - 0.6f;
    repaint (meterArea);
}

void PartPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 14);
    auto top = r.removeFromTop (22);
    muteBtn.setBounds (top.removeFromRight (22));
    top.removeFromRight (6);
    soloBtn.setBounds (top.removeFromRight (22));
    meterArea = r.removeFromBottom (24);
    r.removeFromBottom (6);
    knob.setBounds (r.withSizeKeepingCentre (r.getHeight(), r.getHeight()));
}

void PartPanel::paint (juce::Graphics& g)
{
    using namespace juce;
    auto r = getLocalBounds().reduced (16, 14);
    auto top = r.removeFromTop (22);

    g.setColour (col::textDim);
    g.setFont (uiFont (11.0f));
    g.drawText (index, top.removeFromLeft (22), Justification::centredLeft);
    g.setColour (col::text);
    g.setFont (Font (FontOptions (12.5f, Font::bold)).withExtraKerningFactor (0.18f));
    g.drawText (title, top, Justification::centredLeft);

    // medidor segmentado de la parte + valor
    auto m = meterArea.toFloat();
    auto txt = m.removeFromRight (62.0f);
    const int segs = juce::jmax (24, (int) (m.getWidth() / 8.0f));
    const float gap = 2.0f;
    const float sw = (m.getWidth() - gap * (segs - 1)) / segs;
    const float t = jlimit (0.0f, 1.0f, (shown + 70.0f) / 70.0f);
    const auto bar = m.withSizeKeepingCentre (m.getWidth(), 6.0f);
    for (int i = 0; i < segs; ++i)
    {
        const bool lit = (float) i / segs < t;
        const float tt = (float) i / (float) (segs - 1);
        const Colour segC = tt < 0.5f ? col::cyan.interpolatedWith (col::accent, tt * 2.0f)
                                      : col::accent.interpolatedWith (col::violet, (tt - 0.5f) * 2.0f);
        g.setColour (lit ? segC : Colour (0xff2a2b30));
        g.fillRoundedRectangle (Rectangle<float> (bar.getX() + (float) i * (sw + gap), bar.getY(), sw, bar.getHeight()), 1.5f);
    }

    // resplandor blanco sobre las barritas encendidas (mas fuerte hacia la punta)
    const int litCount = jlimit (0, segs, (int) std::ceil (t * (float) segs));
    if (litCount > 0)
    {
        for (int i = 0; i < litCount; ++i)
        {
            const float rel = (float) (i + 1) / (float) litCount;
            auto seg = Rectangle<float> (bar.getX() + (float) i * (sw + gap), bar.getY(), sw, bar.getHeight());
            g.setColour (Colours::white.withAlpha (0.045f * rel));
            g.fillRoundedRectangle (seg.expanded (2.0f, 5.0f), 4.0f);
            g.setColour (Colours::white.withAlpha (0.06f * rel));
            g.fillRoundedRectangle (seg.expanded (1.0f, 2.5f), 3.0f);
            g.setColour (Colours::white.withAlpha (0.55f * rel));
            g.fillRect (seg.withSizeKeepingCentre (sw, 1.2f));
        }
        const auto tip = Point<float> (bar.getX() + (float) (litCount - 1) * (sw + gap) + sw * 0.5f, bar.getCentreY());
        ColourGradient tg (Colours::white.withAlpha (0.55f), tip.x, tip.y, Colours::white.withAlpha (0.0f), tip.x + 14.0f, tip.y, true);
        g.setGradientFill (tg);
        g.fillEllipse (Rectangle<float> (28.0f, 28.0f).withCentre (tip));
    }

    if (hovered)
    {
        // mismo estilo que el texto REDUCTION
        g.setColour (col::textDim.withAlpha (0.8f));
        g.setFont (uiFont (10.0f, true).withExtraKerningFactor (0.15f));
        g.drawText (shown < -90.0f ? String ("-INF DB") : String (shown, 1) + " DB", txt, Justification::centredRight);
    }
}
} // namespace vox

//==============================================================================
MainView::MainView (NoiseCleanProcessor& p, std::function<void (float)> scaleCb)
    : proc (p), onScale (std::move (scaleCb)),
      spectrum (p.cleaner),
      noisePanel  (p.apvts, "noise",  "Noise",  "NOISE",  "01", p.cleaner.levelNoise),
      reverbPanel (p.apvts, "reverb", "Reverb", "VOICE REVERB", "02", p.cleaner.levelReverb)
{
    setLookAndFeel (&lnf);

    for (auto* c : std::initializer_list<juce::Component*> { &spectrum, &noisePanel, &reverbPanel,
                                                             &learnBtn, &clearBtn, &aiBtn, &listenBtn, &powerBtn, &scaleBtn, &linkBtn })
        addAndMakeVisible (c);

    // LINK: mover una perilla mueve la otra lo mismo
    linkAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "link", linkBtn);
    linkBtn.setTooltip ("Link NOISE and VOICE REVERB");
    lastNoiseNorm  = noisePanel.knob.valueToProportionOfLength (noisePanel.knob.getValue());
    lastReverbNorm = reverbPanel.knob.valueToProportionOfLength (reverbPanel.knob.getValue());
    noisePanel.knob.onValueChange  = [this] { knobMoved (noisePanel.knob, lastNoiseNorm, reverbPanel.knob, lastReverbNorm); };
    reverbPanel.knob.onValueChange = [this] { knobMoved (reverbPanel.knob, lastReverbNorm, noisePanel.knob, lastNoiseNorm); };

    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", powerBtn);
    powerBtn.setTooltip ("Power / bypass");

    // escala de la ventana: 100 -> 125 -> 150 -> 100 %
    auto scaleText = [] (float sc) { return juce::String (juce::roundToInt (sc * 100.0f)) + "%"; };
    scaleBtn.setButtonText (scaleText (p.getUiScale()));
    scaleBtn.onClick = [this, scaleText]
    {
        const float cur = proc.getUiScale();
        const float next = cur < 1.1f ? 1.25f : (cur < 1.4f ? 1.5f : 1.0f);
        proc.setUiScale (next);
        scaleBtn.setButtonText (scaleText (next));
        if (onScale) onScale (next);
    };

    aiBtn.setClickingTogglesState (true);
    aiAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "ai", aiBtn);
    listenAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "delta", listenBtn);

    learnBtn.setClickingTogglesState (true);
    learnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "learn", learnBtn);
    clearBtn.onClick = [this] { proc.clearNoiseProfile(); };

    setSize (baseW, baseH);
    startTimerHz (30);
}

void MainView::knobMoved (juce::Slider& moved, double& lastMoved, juce::Slider& other, double& lastOther)
{
    const double now = moved.valueToProportionOfLength (moved.getValue());
    const double delta = now - lastMoved;
    lastMoved = now;
    if (linking || ! linkBtn.getToggleState() || std::abs (delta) < 1.0e-9)
        return;

    linking = true;
    const double target = juce::jlimit (0.0, 1.0, other.valueToProportionOfLength (other.getValue()) + delta);
    other.setValue (other.proportionOfLengthToValue (target), juce::sendNotificationSync);
    lastOther = other.valueToProportionOfLength (other.getValue());
    linking = false;
}

MainView::~MainView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MainView::timerCallback()
{
    if (intro < 1.0f)
    {
        intro = juce::jmin (1.0f, intro + 1.0f / 27.0f);   // ~0.9 s
        const float e = 1.0f - std::pow (1.0f - intro, 3.0f);
        spectrum.setIntro (e);
    }
    spectrum.setDelta (listenBtn.getToggleState());
    spectrum.update (proc.getSampleRate());
    spectrum.repaint();

    // pulso: sigue la actividad de voz
    const float v = proc.cleaner.voiceActivity.load();
    pulse += (v - pulse) * (v > pulse ? 0.5f : 0.15f);
    repaint (deckArea.getX(), deckArea.getY() - 16, deckArea.getWidth(), 60);
    repaint (10, 10, 30, 30);

    // destello al encender TRY
    if (aiBtn.getToggleState() != lastTry)
    {
        lastTry = aiBtn.getToggleState();
        if (lastTry) tryFlash = 1.0f;
    }
    tryFlash *= 0.86f;
    if (tryFlash < 0.01f) tryFlash = 0.0f;
    spectrum.setTryGlow (aiBtn.getBounds().toFloat().translated ((float) -spectrum.getX(), (float) -spectrum.getY()),
                         aiBtn.getToggleState() && aiBtn.isEnabled(), tryFlash);

    if (powerBtn.getToggleState() != lastBypass)
    {
        lastBypass = powerBtn.getToggleState();
        repaint();
    }

    const bool aiOk = proc.cleaner.aiAvailable.load();
    if (aiBtn.isEnabled() != aiOk)
    {
        aiBtn.setEnabled (aiOk);
        aiBtn.setTooltip (aiOk ? "" : "TRY works at 44.1 / 48 kHz");
    }
    noisePanel.tick();
    reverbPanel.tick();

    juce::String t;
    if (learnBtn.getToggleState())                    t = "LEARNING NOISE...";
    else if (proc.cleaner.hasLearnedProfile.load())   t = "NOISE PROFILE: LEARNED";
    else                                              t = "NOISE PROFILE: AUTO";

    if (t != profileText)
    {
        profileText = t;
        repaint (0, 0, getWidth(), 48);
    }
}

void MainView::paint (juce::Graphics& g)
{
    using namespace vox;
    g.fillAll (col::bg);

    // grano muy fino en el fondo (aspecto "premium")
    if (grain.isNull())
    {
        grain = juce::Image (juce::Image::ARGB, baseW, baseH, true);
        juce::Random rnd (1234);
        juce::Image::BitmapData bd (grain, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < baseH; ++y)
            for (int x = 0; x < baseW; ++x)
            {
                const auto v = (juce::uint8) rnd.nextInt (256);
                bd.setPixelColour (x, y, juce::Colour (v, v, v, (juce::uint8) (4 + rnd.nextInt (6))));
            }
    }
    g.drawImageAt (grain, 0, 0);

    // cabecera minimalista
    {
        const float halo = 6.0f + 4.0f * pulse;
        g.setColour (col::accent.withAlpha (0.18f + 0.25f * pulse));
        g.fillEllipse (24.0f - halo, 24.0f - halo, halo * 2.0f, halo * 2.0f);
        g.setColour (col::accent.interpolatedWith (col::accent2, pulse));
        g.fillEllipse (20.0f, 20.0f, 8.0f, 8.0f);
    }

    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (juce::Font (juce::FontOptions (21.0f).withStyle ("Light")).withExtraKerningFactor (0.30f));
    g.drawText ("NOISE CLEAN", juce::Rectangle<int> (40, 0, 240, 48), juce::Justification::centredLeft);

    // estado del perfil de ruido como pastilla
    {
        auto chip = juce::Rectangle<float> ((float) getWidth() - 372.0f, 13.0f, 186.0f, 22.0f);
        g.setColour (juce::Colour (0xff1a1b1f));
        g.fillRoundedRectangle (chip, 11.0f);
        const bool learning = learnBtn.getToggleState();
        const bool learned = proc.cleaner.hasLearnedProfile.load();
        g.setColour (learning ? col::mute : (learned ? col::accent2 : col::textDim));
        g.fillEllipse (chip.getX() + 10.0f, chip.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setColour (col::text);
        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)).withExtraKerningFactor (0.08f));
        g.drawText (profileText, chip.withTrimmedLeft (22.0f), juce::Justification::centredLeft);
    }

    // consola inferior: un solo panel con divisores finos
    auto deck = deckArea.toFloat();
    juce::ColourGradient dg (juce::Colour (0xff1b1c20), 0, deck.getY(), juce::Colour (0xff151619), 0, deck.getBottom(), false);
    g.setGradientFill (dg);
    g.fillRoundedRectangle (deck, 10.0f);

    // resplandor de la onda que cae sobre el panel (late con la voz)
    {
        const float top = (float) spectrum.getBottom() - 2.0f;
        const float h = deck.getY() + 46.0f - top;
        const int strips = 18;
        for (int i = 0; i < strips; ++i)
        {
            const float t = (float) i / (float) strips;
            const float a = (0.05f + 0.06f * pulse) * (1.0f - t) * (1.0f - t);
            juce::ColourGradient spill (col::cyan.withAlpha (0.0f), deck.getX(), 0, col::violet.withAlpha (0.0f), deck.getRight(), 0, false);
            spill.addColour (0.2, col::accent.withAlpha (a));
            spill.addColour (0.8, col::accent.withAlpha (a));
            g.setGradientFill (spill);
            g.fillRect (deck.getX() + 20.0f, top + t * h, deck.getWidth() - 40.0f, h / (float) strips + 0.5f);
        }
    }

    // linea de reflejo azul en el borde superior del panel (con halo suave)
    for (int i = 3; i >= 0; --i)
    {
        const float hgt = 1.5f + (float) i * 3.0f;
        const float a = i == 0 ? 0.55f + 0.45f * pulse : 0.05f + 0.12f * pulse;
        juce::ColourGradient line (col::cyan.withAlpha (0.0f), deck.getX() + 40.0f, 0, col::violet.withAlpha (0.0f), deck.getRight() - 40.0f, 0, false);
        line.addColour (0.25, col::cyan.withAlpha (a));
        line.addColour (0.5, col::accent.withAlpha (a));
        line.addColour (0.75, col::violet.withAlpha (a));
        g.setGradientFill (line);
        g.fillRect (deck.getX() + 40.0f, deck.getY() - hgt * 0.5f + 0.75f, deck.getWidth() - 80.0f, hgt);
    }
    {
        // nucleo y aura blanquecina de la linea
        for (int i = 3; i >= 0; --i)
        {
            const float hgt = 0.8f + (float) i * 3.5f;
            const float a = i == 0 ? 0.35f + 0.25f * pulse : 0.035f + 0.03f * pulse;
            juce::ColourGradient wl (juce::Colours::white.withAlpha (0.0f), deck.getX() + 80.0f, 0, juce::Colours::white.withAlpha (0.0f), deck.getRight() - 80.0f, 0, false);
            wl.addColour (0.5, juce::Colours::white.withAlpha (a));
            g.setGradientFill (wl);
            g.fillRect (deck.getX() + 80.0f, deck.getY() - hgt * 0.5f + 0.75f, deck.getWidth() - 160.0f, hgt);
        }
    }

}

void MainView::resized()
{
    powerBtn.setBounds (262, 12, 24, 24);
    scaleBtn.setBounds (getWidth() - 434, 13, 50, 22);
    learnBtn.setBounds (getWidth() - 176, 12, 74, 24);
    clearBtn.setBounds (getWidth() - 94, 12, 74, 24);

    auto r = getLocalBounds().withTrimmedTop (60).reduced (16, 0);
    spectrum.setBounds (r.removeFromTop (220));
    listenBtn.setBounds (spectrum.getRight() - 36, spectrum.getY() + 5, 24, 24);
    aiBtn.setBounds (spectrum.getRight() - 98, spectrum.getY() + 7, 54, 20);
    r.removeFromTop (12);

    deckArea = r.removeFromTop (296);
    auto row = deckArea;
    const int w = row.getWidth() / 2;
    noisePanel.setBounds (row.removeFromLeft (w));
    reverbPanel.setBounds (row);
    // LINK en el centro, a la altura del centro de las perillas
    const auto kc = noisePanel.knob.getBounds().getCentreY() + noisePanel.getY();
    linkBtn.setBounds (deckArea.getCentreX() - 40, kc - 27, 80, 54);   // incluye espacio para el aura
}

void MainView::paintOverChildren (juce::Graphics& g)
{
    if (! powerBtn.getToggleState())
        return;
    // apagado: se oscurece el espectro y las perillas
    g.setColour (vox::col::bg.withAlpha (0.62f));
    g.fillRoundedRectangle (spectrum.getBounds().toFloat(), 10.0f);
    g.fillRoundedRectangle (deckArea.toFloat(), 10.0f);
    g.setColour (vox::col::textDim);
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)).withExtraKerningFactor (0.3f));
    g.drawText ("BYPASSED", spectrum.getBounds(), juce::Justification::centred);
}

void vox::PowerButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    using namespace juce;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto c = r.getCentre();
    const bool active = ! getToggleState();
    const Colour ic = active ? col::cyan : (highlighted ? col::text : col::textDim);

    if (active)
    {
        g.setColour (col::cyan.withAlpha (0.12f));
        g.fillEllipse (r);
    }
    g.setColour (active ? col::cyan.withAlpha (0.55f) : col::panelEdge.brighter (0.3f));
    g.drawEllipse (r, 1.0f);

    const float rad = r.getWidth() * 0.24f;
    Path arc;
    arc.addCentredArc (c.x, c.y + 0.5f, rad, rad, 0.0f, 0.65f, MathConstants<float>::twoPi - 0.65f, true);
    g.setColour (ic);
    g.strokePath (arc, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawLine (c.x, c.y - rad - 1.5f, c.x, c.y - 0.5f, 1.6f);
}

//==============================================================================
NoiseCleanEditor::NoiseCleanEditor (NoiseCleanProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      view (p, [this] (float s) { applyScale (s); })
{
    addAndMakeVisible (view);
    scale = p.getUiScale();
    setSize (juce::roundToInt (MainView::baseW * scale), juce::roundToInt (MainView::baseH * scale));
}

void NoiseCleanEditor::applyScale (float s)
{
    scale = s;
    setSize (juce::roundToInt (MainView::baseW * scale), juce::roundToInt (MainView::baseH * scale));
}

void NoiseCleanEditor::resized()
{
    view.setBounds (0, 0, MainView::baseW, MainView::baseH);
    view.setTransform (juce::AffineTransform::scale (scale));
}

void vox::LinkButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    using namespace juce;
    auto full = getLocalBounds().toFloat();
    auto r = full.withSizeKeepingCentre (52.0f, 26.0f);   // la pastilla; el resto es sitio para el aura
    const bool on = getToggleState();

    if (on)
        for (int i = 7; i >= 1; --i)   // aura blanca blanda
        {
            auto hr = r.expanded ((float) i * 1.8f);
            g.setColour ((i > 4 ? Colours::white : col::lightBlue).withAlpha (0.045f));
            g.fillRoundedRectangle (hr, hr.getHeight() * 0.5f);
        }
    else
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.6f, 1.4f), r.getHeight() * 0.5f);
    }

    g.setColour (on ? col::lightBlue.withAlpha (0.45f) : Colour (0xff1e1f23));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    ColourGradient edge (Colours::white.withAlpha (on ? 0.75f : 0.14f), 0.0f, r.getY(), Colours::white.withAlpha (on ? 0.25f : 0.0f), 0.0f, r.getBottom(), false);
    g.setGradientFill (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    if (on)
    {
        ColourGradient top (Colours::white.withAlpha (0.28f), 0.0f, r.getY(), Colours::white.withAlpha (0.0f), 0.0f, r.getCentreY(), false);
        g.setGradientFill (top);
        g.fillRoundedRectangle (r.reduced (1.0f), r.getHeight() * 0.5f);
    }

    // icono de cadena: dos eslabones
    const auto c = r.getCentre();
    const Colour ic = on ? Colours::white : (highlighted ? col::text : col::textDim);
    g.setColour (ic);
    const float lw = 9.0f, lh = 7.0f;
    g.drawRoundedRectangle (Rectangle<float> (lw, lh).withCentre (c.translated (-4.0f, 0.0f)), lh * 0.5f, 1.4f);
    g.drawRoundedRectangle (Rectangle<float> (lw, lh).withCentre (c.translated (4.0f, 0.0f)), lh * 0.5f, 1.4f);
}
