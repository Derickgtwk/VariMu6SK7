#include "PluginEditor.h"

namespace
{
    const juce::Colour kInk      { 0xff1d1c19 };
    const juce::Colour kPanelA   { 0xff7fa830 };      // olive drab vivo, martelado (alto)
    const juce::Colour kPanelB   { 0xff5e8220 };      // olive drab vivo, martelado (baixo)
    const juce::Colour kEngrave  { 0xff1f2a0c };
    const juce::Colour kTape     { 0xfff0efe8 };
    const juce::Colour kBrassA   { 0xffe3d3a2 };
    const juce::Colour kBrassB   { 0xffa8925e };

    constexpr float kRotStart = -juce::MathConstants<float>::pi * 0.75f;   // -135 graus
    constexpr float kRotEnd   =  juce::MathConstants<float>::pi * 0.75f;   // +135 graus

    juce::Font makeFont (float h, int style = juce::Font::plain)
    {
        return juce::Font (juce::FontOptions (h, style));
    }

    juce::Point<float> polar (juce::Point<float> c, float r, float a)
    {
        return c + juce::Point<float> (std::sin (a) * r, -std::cos (a) * r);
    }

    // fita de rotulo branca, colada torta de leve
    void drawTape (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float tilt = 0.0f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (tilt, r.getCentreX(), r.getCentreY()));
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillRect (r.translated (1.0f, 1.5f));
        g.setColour (kTape);
        g.fillRect (r);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.drawRect (r, 1.0f);
        g.setColour (kInk);
        g.setFont (makeFont (r.getHeight() * 0.72f, juce::Font::bold));
        g.drawText (text, r, juce::Justification::centred, false);
    }

    // placa de latao escovado com escala gravada
    void drawPlate (juce::Graphics& g, juce::Point<float> c, float R, const juce::StringArray& labels,
                    const juce::Array<float>& angles, const juce::String& name, float labelR = 0.74f, float fontScale = 0.15f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - R + 1.0f, c.y - R + 2.5f, 2 * R, 2 * R);

        juce::ColourGradient brass (kBrassA, c.x - R * 0.7f, c.y - R * 0.8f, kBrassB, c.x + R * 0.8f, c.y + R, false);
        brass.addColour (0.55, juce::Colour (0xffcdb985));
        g.setGradientFill (brass);
        g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);

        // escovado concentrico
        for (float r = R * 0.98f; r > R * 0.3f; r -= 1.6f)
        {
            g.setColour (((int) (r * 7.0f) % 3 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.045f));
            g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.8f);
        }
        g.setColour (juce::Colour (0xff6e5d35));
        g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (c.x - R * 0.955f, c.y - R * 0.955f, 2 * R * 0.955f, 2 * R * 0.955f, 0.8f);

        g.setColour (kEngrave);
        g.setFont (makeFont (R * fontScale, juce::Font::bold));
        for (int i = 0; i < labels.size(); ++i)
        {
            const float a = angles[i];
            g.drawLine ({ polar (c, R * 0.945f, a), polar (c, R * 0.885f, a) }, 1.3f);
            g.drawText (labels[i], juce::Rectangle<float> (R * 0.6f, R * 0.2f).withCentre (polar (c, R * labelR, a)),
                        juce::Justification::centred, false);
        }
        g.setFont (makeFont (R * 0.16f, juce::Font::bold));
        g.drawText (name, juce::Rectangle<float> (R * 1.3f, R * 0.22f).withCentre (polar (c, R * 0.80f, juce::MathConstants<float>::pi)),
                    juce::Justification::centred, false);
    }

    // knob preto de baquelite com saia serrilhada e risco branco
    void drawBlackKnob (juce::Graphics& g, juce::Point<float> c, float kr, float angle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - kr + 2.0f, c.y - kr + 4.0f, 2 * kr, 2 * kr);

        // saia serrilhada
        juce::Path skirt;
        constexpr int flutes = 28;
        for (int i = 0; i <= flutes * 2; ++i)
        {
            const float a = (float) i / (flutes * 2) * juce::MathConstants<float>::twoPi;
            const auto p = polar (c, kr * (i % 2 == 0 ? 1.0f : 0.965f), a);
            if (i == 0) skirt.startNewSubPath (p); else skirt.lineTo (p);
        }
        skirt.closeSubPath();
        juce::ColourGradient body (juce::Colour (0xff4a4a48), c.x - kr * 0.6f, c.y - kr * 0.8f,
                                   juce::Colour (0xff0b0b0b), c.x + kr * 0.6f, c.y + kr * 0.9f, false);
        g.setGradientFill (body);
        g.fillPath (skirt);
        g.setColour (juce::Colours::black);
        g.strokePath (skirt, juce::PathStrokeType (1.0f));

        // tampa
        const float tr = kr * 0.74f;
        juce::ColourGradient top (juce::Colour (0xff3c3c3a), c.x - tr * 0.5f, c.y - tr, juce::Colour (0xff111111), c.x + tr * 0.5f, c.y + tr, false);
        g.setGradientFill (top);
        g.fillEllipse (c.x - tr, c.y - tr, 2 * tr, 2 * tr);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawEllipse (c.x - tr, c.y - tr, 2 * tr, 2 * tr, 1.0f);
        juce::ColourGradient shine (juce::Colours::white.withAlpha (0.16f), c.x - tr * 0.4f, c.y - tr * 0.6f,
                                    juce::Colours::white.withAlpha (0.0f), c.x, c.y, true);
        g.setGradientFill (shine);
        g.fillEllipse (c.x - tr, c.y - tr, 2 * tr, 2 * tr);

        // risco branco (passa da borda, como no original)
        g.setColour (juce::Colour (0xfff4f1e6));
        g.drawLine ({ polar (c, kr * 0.35f, angle), polar (c, kr * 1.12f, angle) }, 2.2f);
    }

    juce::Array<float> evenAngles (int n, float a0, float a1)
    {
        juce::Array<float> a;
        for (int i = 0; i < n; ++i) a.add (n > 1 ? a0 + (a1 - a0) * (float) i / (float) (n - 1) : a0);
        return a;
    }
}

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xf0151515));
    setColour (juce::BubbleComponent::outlineColourId,    juce::Colour (0xff5a5a55));
    setColour (juce::TooltipWindow::textColourId,         kTape);
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startA, float endA, juce::Slider& s)
{
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto  c = b.getCentre();

    if (s.getProperties()["trim"])
    {
        // trimpot de painel: anel de latao com escala curta e eixo com fenda para chave de fenda
        const auto  tc = b.getCentre();
        const float tr = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        g.setColour (kEngrave);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startA - juce::MathConstants<float>::twoPi + (endA - startA) * (float) i / 10.0f;
            g.drawLine ({ polar (tc, tr * 0.98f, a), polar (tc, tr * (i % 5 == 0 ? 0.78f : 0.86f), a) }, i % 5 == 0 ? 1.4f : 0.9f);
        }
        const float br = tr * 0.66f;
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (tc.x - br + 1.0f, tc.y - br + 2.0f, 2 * br, 2 * br);
        juce::ColourGradient brass (kBrassA, tc.x - br, tc.y - br, kBrassB.darker (0.2f), tc.x + br, tc.y + br, false);
        g.setGradientFill (brass);
        g.fillEllipse (tc.x - br, tc.y - br, 2 * br, 2 * br);
        g.setColour (juce::Colour (0xff5a4a24));
        g.drawEllipse (tc.x - br, tc.y - br, 2 * br, 2 * br, 1.0f);
        const float a = startA + pos * (endA - startA);
        const auto d = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (juce::Colour (0xff2a2210));
        g.drawLine ({ tc - d * br * 0.8f, tc + d * br * 0.8f }, br * 0.28f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine ({ tc - d * br * 0.8f + juce::Point<float> (0.6f, 0.6f), tc + d * br * 0.8f + juce::Point<float> (0.6f, 0.6f) }, 0.8f);
        return;
    }

    juce::StringArray labels;
    labels.addTokens (s.getProperties()["plate"].toString(), "|", "");
    drawPlate (g, c, R, labels, evenAngles (labels.size(), startA - juce::MathConstants<float>::twoPi, endA - juce::MathConstants<float>::twoPi),
               s.getProperties()["name"].toString());
    drawBlackKnob (g, c, R * 0.55f, startA + pos * (endA - startA));
}

//==============================================================================
VuMeter::VuMeter (std::atomic<float>& grSource) : source (grSource)
{
    pos = (double) source.load();            // ao abrir a janela o ponteiro ja comeca no valor atual
    startTimerHz (60);
}

void VuMeter::timerCallback()
{
    const double target = (double) source.load();
    constexpr double wn = 19.2, zeta = 0.8;          // 99 % em ~300 ms, overshoot ~1,5 %
    constexpr int    sub = 8;
    const double dt = (1.0 / 60.0) / sub;

    for (int i = 0; i < sub; ++i)
    {
        const double acc = wn * wn * (target - pos) - 2.0 * zeta * wn * vel;
        vel += acc * dt;
        pos += vel * dt;
    }
    pos = juce::jlimit (0.0, 32.0, pos);

    if (std::abs (pos - lastDrawn) > 0.004)
    {
        lastDrawn = pos;
        repaint();
    }
}

void VuMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float corner = b.getHeight() * 0.22f;

    // recorte no painel: borda escura + sombra interna
    g.setColour (juce::Colour (0xff3e3e3a));
    g.fillRoundedRectangle (b, corner);
    auto face = b.reduced (5.0f);
    const float fr = corner * 0.8f;

    juce::ColourGradient glow (juce::Colour (0xfffff6d6), face.getCentreX(), face.getY() + face.getHeight() * 0.45f,
                               juce::Colour (0xffe39a3c), face.getX() - face.getWidth() * 0.05f, face.getBottom(), true);
    glow.addColour (0.45, juce::Colour (0xfffde9a8));
    glow.addColour (0.80, juce::Colour (0xfff3bf68));
    g.setGradientFill (glow);
    g.fillRoundedRectangle (face, fr);

    juce::Graphics::ScopedSaveState ss (g);
    {
        juce::Path clip;
        clip.addRoundedRectangle (face, fr);
        g.reduceClipRegion (clip);
    }

    const float h = face.getHeight();
    // geometria simetrica, como o medidor do BA-6A: pivo escondido abaixo da janela, no centro;
    // 30 na ponta esquerda, 0 na ponta direita, titulo curvado acompanhando o arco
    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 0.62f * h);
    const float Rs = 1.22f * h;
    static constexpr float aSpan = 0.63f;                              // radianos para cada lado da vertical
    static constexpr double kMax = 30.0, kLaw = 24.0;
    // lei do medidor de corrente de catodo: comprimida no alto da escala, aberta perto de 0
    auto frac  = [] (double v) { return (1.0 - std::pow (10.0, -v / kLaw)) / (1.0 - std::pow (10.0, -kMax / kLaw)); };
    auto angle = [&] (double v) { return (float) (aSpan - 2.0 * aSpan * frac (v)); };
    auto pt    = [&] (float R, float a) { return polar (pivot, R, a); };

    // arco da escala, com as pontas dobradas para baixo
    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, Rs, Rs, 0.0f, -aSpan, aSpan, true);
    g.setColour (kInk);
    g.strokePath (arc, juce::PathStrokeType (1.5f));
    for (float e : { -aSpan, aSpan })
        g.drawLine ({ pt (Rs, e), pt (Rs - h * 0.07f, e) }, 1.5f);

    // faixa vermelha (CHECK, 5..7 dB) logo abaixo do arco
    juce::Path red;
    red.addCentredArc (pivot.x, pivot.y, Rs - h * 0.03f, Rs - h * 0.03f, 0.0f, angle (7.0), angle (5.0), true);
    g.setColour (juce::Colour (0xffd2322a));
    g.strokePath (red, juce::PathStrokeType (h * 0.035f));

    // texto curvado ao longo de um arco de raio R, centrado no angulo a0
    auto arcText = [&] (const juce::String& text, float R, float a0, float size, float spacing)
    {
        const auto font = makeFont (size, juce::Font::bold);
        g.setFont (font);
        juce::Array<float> w;
        float total = 0.0f;
        for (auto ch : text) { const float cw = juce::GlyphArrangement::getStringWidth (font, juce::String::charToString (ch)) + spacing; w.add (cw); total += cw; }
        float a = a0 - 0.5f * total / R;
        for (int i = 0; i < text.length(); ++i)
        {
            const float ac = a + 0.5f * w[i] / R;
            const auto  c  = pt (R, ac);
            juce::Graphics::ScopedSaveState st (g);
            g.addTransform (juce::AffineTransform::rotation (ac, c.x, c.y));
            g.drawText (juce::String::charToString (text[i]), juce::Rectangle<float> (w[i] + 4.0f, size * 1.3f).withCentre (c),
                        juce::Justification::centred, false);
            a += w[i] / R;
        }
    };

    g.setColour (kInk);
    for (int v : { 30, 20, 15, 10, 7, 5, 3, 1, 0 })
    {
        const float a = angle (v);
        g.drawLine ({ pt (Rs, a), pt (Rs + h * 0.065f, a) }, 1.5f);
        arcText (juce::String (v), Rs + h * 0.13f, a, h * 0.085f, 0.0f);
    }
    for (int v : { 2, 4, 6, 8, 12, 25 })
        g.drawLine ({ pt (Rs, angle (v)), pt (Rs + h * 0.035f, angle (v)) }, 1.0f);

    arcText ("DB GAIN REDUCTION", Rs + h * 0.29f, 0.0f, h * 0.082f, 1.2f);
    arcText ("CHECK", Rs - h * 0.12f, angle (6.0), h * 0.06f, 0.5f);
    g.drawLine ({ pt (Rs, angle (2.0)), pt (Rs - h * 0.05f, angle (2.0)) }, 1.0f);
    arcText ("HEATER", Rs - h * 0.12f, angle (2.0), h * 0.06f, 0.5f);

    // ponteiro (repousa no 0, a direita)
    const float a = angle (pos);
    g.setColour (juce::Colours::black.withAlpha (0.15f));
    g.drawLine ({ pt (Rs * 0.4f, a).translated (3.0f, 2.0f), pt (Rs + h * 0.03f, a).translated (3.0f, 2.0f) }, 1.6f);
    g.setColour (juce::Colour (0xff141414));
    g.drawLine ({ pt (Rs * 0.4f, a), pt (Rs + h * 0.03f, a) }, 1.3f);
    g.fillEllipse (juce::Rectangle<float> (h * 0.05f, h * 0.05f).withCentre (pt (Rs - h * 0.09f, a)));

    // vinheta (luz mais fraca nas bordas) + reflexo do vidro
    juce::ColourGradient vig (juce::Colours::transparentBlack, face.getCentreX(), face.getCentreY(),
                              juce::Colours::black.withAlpha (0.18f), face.getX() - face.getWidth() * 0.1f, face.getY(), true);
    g.setGradientFill (vig);
    g.fillRect (face);
    juce::ColourGradient glass (juce::Colours::white.withAlpha (0.16f), face.getX(), face.getY(),
                                juce::Colours::white.withAlpha (0.0f), face.getX(), face.getY() + h * 0.5f, false);
    g.setGradientFill (glass);
    g.fillRect (face);
}

//==============================================================================
StepKnob::StepKnob (juce::RangedAudioParameter& modeParam, juce::RangedAudioParameter& balParam)
    : modeAtt (modeParam, [this] (float v) { mode = juce::roundToInt (v); repaint(); }),
      balAtt  (balParam,  [this] (float v) { bal = v > 0.5f; repaint(); })
{
    modeAtt.sendInitialUpdate();
    balAtt.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

float StepKnob::angleFor (int step) const
{
    return juce::jmap ((float) step, 0.0f, (float) (kSteps - 1), -1.1f, 1.1f);
}

void StepKnob::setPosition (int p)
{
    p = juce::jlimit (0, kSteps - 1, p);
    if (p == position()) return;
    if (p == kSteps - 1)
    {
        balAtt.setValueAsCompleteGesture (1.0f);           // OFF: corta o sidechain, mantem o modo
    }
    else
    {
        if (p != mode) modeAtt.setValueAsCompleteGesture ((float) p);
        if (bal)       balAtt.setValueAsCompleteGesture (0.0f);
    }
}

void StepKnob::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (3.0f);
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto  c = b.getCentre();
    juce::Array<float> angles;
    for (int i = 0; i < kSteps; ++i) angles.add (angleFor (i));
    drawPlate (g, c, R, { "SINGLE", "DUAL", "BA-5A", "OFF" }, angles, "TIME CONST.", 0.77f, 0.13f);
    drawBlackKnob (g, c, R * 0.55f, angleFor (position()));
}

void StepKnob::mouseDown (const juce::MouseEvent&) { dragStart = position(); }

void StepKnob::mouseDrag (const juce::MouseEvent& e)
{
    const int delta = juce::roundToInt ((float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 28.0f);
    setPosition (dragStart + delta);
}

void StepKnob::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown()) return;
    const auto c = getLocalBounds().toFloat().getCentre();
    const auto d = e.position - c;
    const float R = juce::jmin (getWidth(), getHeight()) * 0.5f;
    if (d.getDistanceFromOrigin() > R * 0.58f)
    {
        // clique sobre a escala: vai para o passo mais proximo
        const float a = std::atan2 (d.x, -d.y);
        int best = 0;
        for (int i = 1; i < kSteps; ++i)
            if (std::abs (angleFor (i) - a) < std::abs (angleFor (best) - a)) best = i;
        setPosition (best);
    }
    else
        setPosition ((position() + 1) % kSteps);           // clique no knob: proximo passo
}

void StepKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelAcc += w.deltaY;
    if (std::abs (wheelAcc) >= 0.12f)
    {
        setPosition (position() + (wheelAcc > 0 ? 1 : -1));
        wheelAcc = 0.0f;
    }
}

//==============================================================================
PanelButton::PanelButton (juce::RangedAudioParameter& param, juce::String textOff, juce::String textOn, bool hasLamp,
                          juce::Colour lampColour)
    : attachment (param, [this] (float v) { on = v > 0.5f; repaint(); }),
      offText (std::move (textOff)), onText (std::move (textOn)), lamp (hasLamp), lampOn (lampColour)
{
    attachment.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PanelButton::mouseDown (const juce::MouseEvent&)
{
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void PanelButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    drawTape (g, b.removeFromTop (20.0f).reduced (4.0f, 1.0f), (on ? onText : offText).toLowerCase());

    const float d = juce::jmin (b.getWidth(), b.getHeight()) - 10.0f;
    auto btn = juce::Rectangle<float> (d, d).withCentre (b.getCentre().translated (0.0f, 2.0f));

    // anel cromado
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (btn.translated (1.0f, 2.5f));
    juce::ColourGradient chrome (juce::Colour (0xffeeeeea), btn.getX(), btn.getY(), juce::Colour (0xff6a6a66), btn.getRight(), btn.getBottom(), false);
    g.setGradientFill (chrome);
    g.fillEllipse (btn);

    // lente / botao
    auto lens = btn.reduced (d * 0.17f);
    if (lamp)
    {
        if (on)
        {
            juce::ColourGradient lit (lampOn.brighter (0.6f), lens.getCentreX(), lens.getCentreY(), lampOn.darker (0.3f), lens.getX(), lens.getY(), true);
            g.setGradientFill (lit);
            g.fillEllipse (lens);
            g.setColour (lampOn.withAlpha (0.25f));
            g.fillEllipse (btn.expanded (4.0f));
        }
        else
        {
            g.setColour (lampOn.darker (2.2f).withSaturation (0.35f));
            g.fillEllipse (lens);
        }
    }
    else
    {
        juce::ColourGradient blk (juce::Colour (0xff3a3a38), lens.getX(), lens.getY(), juce::Colour (0xff0d0d0d), lens.getRight(), lens.getBottom(), false);
        g.setGradientFill (blk);
        g.fillEllipse (on ? lens.reduced (1.5f) : lens);
    }
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (lens, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillEllipse (lens.withSizeKeepingCentre (lens.getWidth() * 0.35f, lens.getHeight() * 0.2f).translated (-lens.getWidth() * 0.12f, -lens.getHeight() * 0.22f));
}

//==============================================================================
void ServiceCover::mouseDown (const juce::MouseEvent& e)
{
    if (! open || e.y <= kTabH)
        if (onToggle) onToggle (! open);
}

void ServiceCover::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    auto screw = [&] (juce::Point<float> pnt)
    {
        juce::ColourGradient head (juce::Colour (0xffd9d8d2), pnt.x - 2.5f, pnt.y - 2.5f, juce::Colour (0xff6a6a66), pnt.x + 3.0f, pnt.y + 3.0f, false);
        g.setGradientFill (head);
        g.fillEllipse (pnt.x - 4.0f, pnt.y - 4.0f, 8.0f, 8.0f);
        g.setColour (juce::Colour (0xff3a3a36));
        g.drawLine (pnt.x - 2.8f, pnt.y - 1.0f, pnt.x + 2.8f, pnt.y + 1.0f, 1.0f);
    };

    if (! open)
    {
        // placa fechada: chapa um tom mais clara, chanfrada, 4 parafusos e puxador serrilhado
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b.translated (1.5f, 2.5f), 5.0f);
        juce::ColourGradient plate (kPanelA.brighter (0.12f), b.getX(), b.getY(), kPanelB.darker (0.05f), b.getX(), b.getBottom(), false);
        g.setGradientFill (plate);
        g.fillRoundedRectangle (b, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (1.0f), 4.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 5.0f, 1.0f);
        for (auto pnt : { juce::Point<float> (b.getX() + 10, b.getY() + 10), juce::Point<float> (b.getRight() - 10, b.getY() + 10),
                          juce::Point<float> (b.getX() + 10, b.getBottom() - 10), juce::Point<float> (b.getRight() - 10, b.getBottom() - 10) })
            screw (pnt);

        g.setFont (makeFont (13.0f, juce::Font::bold));
        auto txt = b.withSizeKeepingCentre (b.getWidth(), 18.0f).translated (0.0f, -12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawText ("PREAMP  ADJ.", txt.translated (0.0f, 1.0f), juce::Justification::centred, false);
        g.setColour (kEngrave);
        g.drawText ("PREAMP  ADJ.", txt, juce::Justification::centred, false);
        g.setFont (makeFont (9.5f, juce::Font::bold));
        g.drawText ("6J7  STAGE  -  OPEN", txt.translated (0.0f, 16.0f), juce::Justification::centred, false);

        auto pull = juce::Rectangle<float> (44.0f, 9.0f).withCentre ({ b.getCentreX(), b.getBottom() - 12.0f });
        juce::ColourGradient chrome (juce::Colour (0xfff0f0ec), 0.0f, pull.getY(), juce::Colour (0xff6c6c68), 0.0f, pull.getBottom(), false);
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (pull, 3.0f);
        g.setColour (juce::Colour (0xff4a4a46));
        for (float x = pull.getX() + 4.0f; x < pull.getRight() - 2.0f; x += 3.0f)
            g.drawLine (x, pull.getY() + 2.0f, x, pull.getBottom() - 2.0f, 0.7f);
        return;
    }

    // aberta: compartimento rebaixado
    auto well = b.withTrimmedTop ((float) kTabH);
    juce::ColourGradient cav (kPanelB.darker (0.9f), well.getX(), well.getY(), kPanelB.darker (0.45f), well.getX(), well.getBottom(), false);
    g.setGradientFill (cav);
    g.fillRoundedRectangle (well, 4.0f);
    juce::ColourGradient lip (juce::Colours::black.withAlpha (0.55f), well.getX(), well.getY(), juce::Colours::transparentBlack, well.getX(), well.getY() + 14.0f, false);
    g.setGradientFill (lip);
    g.fillRoundedRectangle (well, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (well, 4.0f, 1.0f);

    // tampa basculada para cima, vista de topo (aba para fechar)
    auto tab = b.withHeight ((float) kTabH - 2.0f);
    juce::ColourGradient edge (kPanelA.brighter (0.2f), 0.0f, tab.getY(), kPanelB, 0.0f, tab.getBottom(), false);
    g.setGradientFill (edge);
    g.fillRoundedRectangle (tab, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawRoundedRectangle (tab, 3.0f, 0.8f);
    g.setColour (kEngrave);
    g.setFont (makeFont (10.0f, juce::Font::bold));
    g.drawText ("CLOSE", tab, juce::Justification::centred, false);
}

//==============================================================================
VariMuEditor::VariMuEditor (VariMuAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), meter (p.grDb),
      timeKnob (*p.apvts.getParameter ("mode"), *p.apvts.getParameter ("bal")),
      bigButton (*p.apvts.getParameter ("big"), "PREAMP", "PREAMP", true),
      bigModeButton (*p.apvts.getParameter ("bigse"), "push-pull", "single-end", false),
      hotButton (*p.apvts.getParameter ("hot"), "HOT", "HOT", true, juce::Colour (0xffff5a3c)),
      fastButton (*p.apvts.getParameter ("fast"), "FAST ATK", "FAST ATK", true, juce::Colour (0xff6fb8ff)),
      bypassButton (*p.apvts.getParameter ("bypass"), "BYPASS", "BYPASS", true, juce::Colour (0xffffd84a))
{
    auto setup = [this] (juce::Slider& s, const juce::String& name, const juce::String& plate, const juce::String& suffix, int decimals)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (kRotStart + juce::MathConstants<float>::twoPi, kRotEnd + juce::MathConstants<float>::twoPi, true);
        s.setNumDecimalPlacesToDisplay (decimals);
        s.setTextValueSuffix (suffix);
        s.setPopupDisplayEnabled (true, true, this);
        s.setDoubleClickReturnValue (true, 0.0);
        s.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        s.getProperties().set ("name", name);
        s.getProperties().set ("plate", plate);
        s.setLookAndFeel (&lnf);
        addAndMakeVisible (s);
    };

    setup (inSlider,  "INPUT",      "-12|-6|0|+6|+12|+18|+24",   " dB", 1);
    setup (thrSlider, "THRESHOLD",  "-36|-30|-24|-18|-12|-6|0",  " dBFS", 1);
    setup (outSlider, "OUTPUT",     "-24|-16|-8|0|+8|+16|+24",   " dB", 1);
    setup (satSlider, "GRID DRIVE", "",                          " %",  0);
    satSlider.getProperties().set ("trim", true);
    thrSlider.setDoubleClickReturnValue (true, varimu::cfg::kVergeDbFS);

    inAtt  = std::make_unique<SliderAttachment> (proc.apvts, "input",  inSlider);
    thrAtt = std::make_unique<SliderAttachment> (proc.apvts, "threshold", thrSlider);
    outAtt = std::make_unique<SliderAttachment> (proc.apvts, "output", outSlider);
    satAtt = std::make_unique<SliderAttachment> (proc.apvts, "saturation", satSlider);

    addAndMakeVisible (meter);
    addAndMakeVisible (timeKnob);
    addAndMakeVisible (cover);
    addChildComponent (bigButton);
    addChildComponent (bigModeButton);
    addChildComponent (hotButton);
    addAndMakeVisible (fastButton);
    addAndMakeVisible (bypassButton);
    cover.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    cover.onToggle = [this] (bool o) { setCoverOpen (o); };
    // a posicao da tampa e salva junto com a sessao (propriedade do estado, nao e parametro automatizavel)
    setCoverOpen ((bool) proc.apvts.state.getProperty ("coverOpen", false));
    setSize (800, 450);
}

void VariMuEditor::setCoverOpen (bool open)
{
    cover.setOpen (open);
    for (auto* b : { &bigButton, &bigModeButton, &hotButton })
        b->setVisible (open);
    proc.apvts.state.setProperty ("coverOpen", open, nullptr);
}

VariMuEditor::~VariMuEditor()
{
    inSlider.setLookAndFeel (nullptr);
    thrSlider.setLookAndFeel (nullptr);
    outSlider.setLookAndFeel (nullptr);
    satSlider.setLookAndFeel (nullptr);
}

namespace
{
    constexpr float kSeamY = 250.0f;
    const float kKnobX[4] = { 140.0f, 272.0f, 528.0f, 660.0f };
    constexpr float kKnobY = 368.0f, kPlateR = 66.0f;

    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        juce::ColourGradient bg (kPanelA, r.getX(), r.getY(), kPanelB, r.getX(), r.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRect (r);

        // textura martelada
        juce::Random rnd (1957);
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 9.0f); ++i)
        {
            const float x = r.getX() + rnd.nextFloat() * r.getWidth();
            const float y = r.getY() + rnd.nextFloat() * r.getHeight();
            const float s = 1.0f + rnd.nextFloat() * 2.2f;
            g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.025f + rnd.nextFloat() * 0.03f));
            g.fillEllipse (x, y, s, s);
        }
        // reflexo metalico em diagonal
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY(),
                                    juce::Colours::white.withAlpha (0.10f), r.getCentreX(), r.getCentreY(), false);
        sheen.addColour (1.0, juce::Colours::white.withAlpha (0.0f));
        g.setGradientFill (sheen);
        g.fillRect (r);
    }

    void drawHinge (juce::Graphics& g, float x0, float x1, float y)
    {
        auto r = juce::Rectangle<float> (x0, y - 5.0f, x1 - x0, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 4.0f);
        juce::ColourGradient chrome (juce::Colour (0xfff2f2ee), 0.0f, r.getY(), juce::Colour (0xff77777a), 0.0f, r.getBottom(), false);
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xff55554f));
        for (float x = x0 + 24.0f; x < x1 - 4.0f; x += 24.0f)
            g.drawLine (x, r.getY() + 1.0f, x, r.getBottom() - 1.0f, 1.0f);
        g.drawRoundedRectangle (r, 4.0f, 0.8f);
    }

    void drawBadge (juce::Graphics& g, juce::Point<float> c, float r)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r + 1.5f, c.y - r + 3.0f, 2 * r, 2 * r);
        juce::ColourGradient chrome (juce::Colour (0xfff4f4f0), c.x - r, c.y - r, juce::Colour (0xff6d6d6a), c.x + r, c.y + r, false);
        g.setGradientFill (chrome);
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        const float e = r * 0.8f;
        juce::ColourGradient enamel (juce::Colour (0xffe0473c), c.x - e * 0.5f, c.y - e * 0.6f, juce::Colour (0xff8e1510), c.x + e, c.y + e, false);
        g.setGradientFill (enamel);
        g.fillEllipse (c.x - e, c.y - e, 2 * e, 2 * e);
        g.setColour (juce::Colour (0xffe8e4da));
        g.setFont (makeFont (e * 0.62f, juce::Font::bold | juce::Font::italic));
        g.drawText ("6SK7", juce::Rectangle<float> (2 * e, e).withCentre (c), juce::Justification::centred, false);
    }
}

void VariMuEditor::paint (juce::Graphics& g)
{
    if (background.isNull() || background.getWidth() != getWidth() || background.getHeight() != getHeight())
    {
        background = juce::Image (juce::Image::RGB, getWidth(), getHeight(), true);
        juce::Graphics bg (background);
        const auto full = getLocalBounds().toFloat();

        drawPanel (bg, full.withBottom (kSeamY));
        drawPanel (bg, full.withTop (kSeamY + 3.0f));

        // fresta entre as duas portas do painel
        bg.setColour (juce::Colour (0xff3b3b37));
        bg.fillRect (0.0f, kSeamY, full.getWidth(), 3.0f);
        bg.setColour (juce::Colours::white.withAlpha (0.25f));
        bg.drawHorizontalLine ((int) kSeamY + 3, 0.0f, full.getWidth());
        bg.setColour (juce::Colours::black.withAlpha (0.25f));
        bg.drawHorizontalLine ((int) kSeamY - 1, 0.0f, full.getWidth());

        drawHinge (bg, 98.0f, 285.0f, kSeamY + 12.0f);
        drawHinge (bg, 510.0f, 700.0f, kSeamY + 12.0f);

        drawBadge (bg, { 118.0f, 62.0f }, 19.0f);
        drawBadge (bg, { 682.0f, 62.0f }, 19.0f);

        // fitas dos knobs
        const char* tapes[4] = { "in", "thresh", "time", "out" };
        const float tapeW[4] = { 40.0f, 70.0f, 58.0f, 50.0f };
        const float tilt[4]  = { 0.0f, -0.01f, 0.012f, -0.008f };
        for (int i = 0; i < 4; ++i)
            drawTape (bg, juce::Rectangle<float> (tapeW[i], 22.0f).withCentre ({ kKnobX[i], kKnobY - kPlateR - 18.0f }), tapes[i], tilt[i]);

        // gravacao central
        bg.setFont (makeFont (17.0f, juce::Font::bold));
        auto title = juce::Rectangle<float> (220.0f, 24.0f).withCentre ({ 400.0f, kKnobY - 52.0f });
        bg.setColour (juce::Colours::white.withAlpha (0.28f));
        bg.drawText ("VARI-MU  6SK7", title.translated (0.0f, 1.0f), juce::Justification::centred, false);
        bg.setColour (kEngrave);
        bg.drawText ("VARI-MU  6SK7", title, juce::Justification::centred, false);
        bg.setFont (makeFont (10.5f, juce::Font::bold));
        bg.drawText ("LEVELING  AMPLIFIER", title.translated (0.0f, 20.0f), juce::Justification::centred, false);

        // rotulo do trimpot de Grid Drive
        drawTape (bg, juce::Rectangle<float> (78.0f, 18.0f).withCentre ({ 400.0f, kKnobY - 2.0f }), "grid drive", 0.006f);
        bg.setFont (makeFont (9.5f, juce::Font::bold));
        bg.setColour (kEngrave);
        bg.drawText ("0", juce::Rectangle<float> (20.0f, 12.0f).withCentre ({ 372.0f, kKnobY + 58.0f }), juce::Justification::centred, false);
        bg.drawText ("100", juce::Rectangle<float> (24.0f, 12.0f).withCentre ({ 428.0f, kKnobY + 58.0f }), juce::Justification::centred, false);

        // parafusos
        for (auto pnt : { juce::Point<float> (14, 14), juce::Point<float> (full.getWidth() - 14, 14),
                          juce::Point<float> (14, full.getHeight() - 14), juce::Point<float> (full.getWidth() - 14, full.getHeight() - 14) })
        {
            juce::ColourGradient head (juce::Colour (0xffd9d8d2), pnt.x - 3.0f, pnt.y - 3.0f,
                                       juce::Colour (0xff6a6a66), pnt.x + 4.0f, pnt.y + 4.0f, false);
            bg.setGradientFill (head);
            bg.fillEllipse (pnt.x - 5.0f, pnt.y - 5.0f, 10.0f, 10.0f);
            bg.setColour (juce::Colour (0xff3a3a36));
            bg.drawLine (pnt.x - 3.4f, pnt.y - 1.2f, pnt.x + 3.4f, pnt.y + 1.2f, 1.2f);
        }
    }
    g.drawImageAt (background, 0, 0);
}

void VariMuEditor::resized()
{
    meter.setBounds (juce::Rectangle<int> (330, 186).withCentre ({ 400, 128 }));

    auto knob = [] (int i) { return juce::Rectangle<int> ((int) (2 * kPlateR), (int) (2 * kPlateR)).withCentre ({ (int) kKnobX[i], (int) kKnobY }); };
    inSlider.setBounds  (knob (0));
    thrSlider.setBounds (knob (1));
    satSlider.setBounds (juce::Rectangle<int> (60, 60).withCentre ({ 400, (int) kKnobY + 34 }));
    timeKnob.setBounds  (knob (2));
    outSlider.setBounds (knob (3));

    const int bw = 92, bh = 76, by = 140;
    juce::ignoreUnused (bw);
    const auto coverR = juce::Rectangle<int> (18, 100, 212, 112);
    cover.setBounds (coverR);
    const int sw = 66, y0 = coverR.getY() + ServiceCover::kTabH + 8;
    bigButton.setBounds     (coverR.getX() + 7,            y0, sw, bh);
    bigModeButton.setBounds (coverR.getX() + 7 + sw,       y0, sw, bh);
    hotButton.setBounds     (coverR.getX() + 7 + 2 * sw,   y0, sw, bh);
    fastButton.setBounds    (572, by, 92, bh);
    bypassButton.setBounds  (668, by, 92, bh);
}
