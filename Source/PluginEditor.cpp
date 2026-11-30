#include "PluginEditor.h"

namespace
{
    const juce::Colour kCream  { 0xfff1e6c0 };
    const juce::Colour kInk    { 0xff22211d };
    // painel dourado (champanhe anodizado, estilo Raytheon RL-10)
    const juce::Colour kPanelA { 0xffdcc27c };
    const juce::Colour kPanelB { 0xffb8934a };
    const juce::Colour kPanelInk { 0xff2b2210 };      // gravacao/textos sobre o dourado

    juce::Font makeFont (float h, int style = juce::Font::plain)
    {
        return juce::Font (juce::FontOptions (h, style));
    }
}

//==============================================================================
KnobLookAndFeel::KnobLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId,       kPanelInk);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0x00000000));
    setColour (juce::Slider::textBoxOutlineColourId,    juce::Colour (0x00000000));
    setColour (juce::Slider::textBoxHighlightColourId,  juce::Colour (0xff6d5d2c));
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                        float pos, float startA, float endA, juce::Slider&)
{
    auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto  c      = b.getCentre();
    const float angle  = startA + pos * (endA - startA);

    auto dir = [] (float a) { return juce::Point<float> (std::sin (a), -std::cos (a)); };

    // marcas da escala
    g.setColour (kPanelInk.withAlpha (0.85f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startA + (float) i / 10.0f * (endA - startA);
        const float r1 = radius * 0.98f, r2 = radius * (i % 5 == 0 ? 0.84f : 0.90f);
        g.drawLine ({ c + dir (a) * r1, c + dir (a) * r2 }, i % 5 == 0 ? 1.8f : 1.0f);
    }

    const float kr = radius * 0.72f;

    // sombra
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - kr + 2.0f, c.y - kr + 4.0f, kr * 2.0f, kr * 2.0f);

    // corpo
    juce::ColourGradient body (juce::Colour (0xff5b5f61), c.x - kr * 0.6f, c.y - kr * 0.8f,
                               juce::Colour (0xff141617), c.x + kr * 0.7f, c.y + kr * 0.9f, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);

    // aro
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.4f);

    // topo
    const float tr = kr * 0.78f;
    juce::ColourGradient top (juce::Colour (0xff3b3e40), c.x, c.y - tr, juce::Colour (0xff252829), c.x, c.y + tr, false);
    g.setGradientFill (top);
    g.fillEllipse (c.x - tr, c.y - tr, tr * 2.0f, tr * 2.0f);

    // indicador
    juce::Path p;
    p.startNewSubPath (c + dir (angle) * (kr * 0.18f));
    p.lineTo (c + dir (angle) * (kr * 0.92f));
    g.setColour (kCream);
    g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    pos = juce::jlimit (0.0, 22.0, pos);

    if (std::abs (pos - lastDrawn) > 0.004)
    {
        lastDrawn = pos;
        repaint();
    }
}

void VuMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();

    // moldura
    constexpr float bezelR = 22.0f, faceR = 15.0f;
    g.setColour (juce::Colour (0xff0c0d0d));
    g.fillRoundedRectangle (b, bezelR);
    g.setColour (juce::Colour (0xff3a3d3e));
    g.drawRoundedRectangle (b.reduced (0.5f), bezelR, 1.0f);

    auto face = b.reduced (8.0f);
    juce::ColourGradient paper (juce::Colour (0xfff6ecc6), face.getCentreX(), face.getY(),
                                juce::Colour (0xffd8c78c), face.getCentreX(), face.getBottom(), false);
    g.setGradientFill (paper);
    g.fillRoundedRectangle (face, faceR);

    g.saveState();
    {
        juce::Path faceClip;
        faceClip.addRoundedRectangle (face, faceR);
        g.reduceClipRegion (faceClip);
    }

    const float h = face.getHeight();
    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 0.38f * h);
    const float Rs = 1.22f * h;
    constexpr double a0 = -50.0, a1 = 50.0;                       // graus a partir da vertical
    // o ponteiro repousa na DIREITA (0 dB) e anda para TRAS (esquerda) conforme a reducao de ganho aumenta
    auto angleFor = [&] (double v) { return (float) juce::degreesToRadians (a1 - (a1 - a0) * (v / 20.0)); };
    auto pt = [&] (float R, float a) { return pivot + juce::Point<float> (std::sin (a) * R, -std::cos (a) * R); };

    // arco
    {
        juce::Path arc;
        arc.addCentredArc (pivot.x, pivot.y, Rs, Rs, 0.0f, angleFor (15.0), angleFor (0.0), true);
        g.setColour (kInk);
        g.strokePath (arc, juce::PathStrokeType (1.6f));

        juce::Path red;
        red.addCentredArc (pivot.x, pivot.y, Rs, Rs, 0.0f, angleFor (20.0), angleFor (15.0), true);
        g.setColour (juce::Colour (0xffb3261e));
        g.strokePath (red, juce::PathStrokeType (3.2f));
    }

    // marcas e numeros
    g.setFont (makeFont (13.0f, juce::Font::bold));
    for (int v = 0; v <= 20; ++v)
    {
        const bool labelled = (v <= 10 && v % 2 == 0) || v == 15 || v == 20;
        if (v > 10 && ! labelled && v % 5 != 0) continue;
        const float a = angleFor (v);
        const float len = labelled ? 11.0f : 6.0f;
        g.setColour (v >= 15 ? juce::Colour (0xffb3261e) : kInk);
        g.drawLine ({ pt (Rs, a), pt (Rs - len, a) }, labelled ? 1.8f : 1.0f);
        if (labelled)
        {
            const auto tp = pt (Rs - 24.0f, a);
            g.drawText (juce::String (v), juce::Rectangle<float> (26.0f, 16.0f).withCentre (tp),
                        juce::Justification::centred, false);
        }
    }

    // legendas
    g.setColour (kInk.withAlpha (0.85f));
    g.setFont (makeFont (11.0f, juce::Font::bold));
    g.drawText ("GAIN REDUCTION  dB", face.withTrimmedTop (h * 0.50f).withHeight (16.0f),
                juce::Justification::centred, false);
    g.setFont (makeFont (20.0f, juce::Font::bold));
    g.drawText ("VU", face.reduced (10.0f, 6.0f).removeFromBottom (24.0f).removeFromLeft (40.0f),
                juce::Justification::centredLeft, false);

    // agulha
    {
        const float a = angleFor (pos);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ pt (Rs * 0.32f, a) + juce::Point<float> (2.0f, 2.0f), pt (Rs * 0.99f, a) + juce::Point<float> (2.0f, 2.0f) }, 2.0f);
        g.setColour (juce::Colour (0xff111111));
        g.drawLine ({ pt (Rs * 0.32f, a), pt (Rs * 0.99f, a) }, 1.8f);
    }

    // reflexo do vidro
    juce::ColourGradient glass (juce::Colours::white.withAlpha (0.20f), face.getX(), face.getY(),
                                juce::Colours::white.withAlpha (0.0f), face.getX(), face.getY() + h * 0.55f, false);
    g.setGradientFill (glass);
    g.fillRect (face);

    g.restoreState();
}

//==============================================================================
ModeSwitch::ModeSwitch (juce::RangedAudioParameter& param)
    : attachment (param, [this] (float v) { index = juce::roundToInt (v); repaint(); })
{
    attachment.sendInitialUpdate();
}

void ModeSwitch::mouseDown (const juce::MouseEvent& e)
{
    attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, 2, e.x * 3 / juce::jmax (1, getWidth())));
}

void ModeSwitch::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff101213));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (juce::Colour (0xff4a4f52));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);

    const char* names[3] = { "BA-6A  SINGLE", "BA-6A  DUAL", "BA-5A  AUTO" };
    auto area = b.reduced (3.0f);
    const float segW = area.getWidth() / 3.0f;
    for (int i = 0; i < 3; ++i)
    {
        auto seg = area.removeFromLeft (segW);
        const bool on = (i == index);
        if (on)
        {
            g.setColour (kCream);
            g.fillRoundedRectangle (seg.reduced (1.0f), 4.0f);
        }
        g.setColour (on ? kInk : kCream.withAlpha (0.7f));
        g.setFont (makeFont (11.0f, juce::Font::bold));
        g.drawText (names[i], seg, juce::Justification::centred, false);
    }
}

//==============================================================================
PanelButton::PanelButton (juce::RangedAudioParameter& param, juce::String textOff, juce::String textOn, bool hasLamp,
                          juce::Colour lampColour)
    : attachment (param, [this] (float v) { on = v > 0.5f; repaint(); }),
      offText (std::move (textOff)), onText (std::move (textOn)), lamp (hasLamp), lampOn (lampColour)
{
    attachment.sendInitialUpdate();
}

void PanelButton::mouseDown (const juce::MouseEvent&)
{
    attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void PanelButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff101213));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (juce::Colour (0xff4a4f52));
    g.drawRoundedRectangle (b, 6.0f, 1.0f);

    auto inner = b.reduced (3.0f);
    juce::Rectangle<float> textArea = inner;

    if (lamp)
    {
        auto lampArea = inner.removeFromLeft (inner.getHeight()).reduced (4.0f);
        textArea = inner;
        if (on)
        {
            g.setColour (lampOn.withAlpha (0.35f));
            g.fillEllipse (lampArea.expanded (3.0f));
            g.setColour (lampOn);
        }
        else
            g.setColour (juce::Colour (0xff3b2f1f));
        g.fillEllipse (lampArea);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (lampArea, 1.0f);
    }
    else if (on)
    {
        g.setColour (kCream);
        g.fillRoundedRectangle (inner.reduced (1.0f), 4.0f);
    }

    g.setColour (lamp ? (on ? kCream : kCream.withAlpha (0.65f)) : (on ? kInk : kCream.withAlpha (0.85f)));
    g.setFont (makeFont (13.0f, juce::Font::bold));
    g.drawText (on ? onText : offText, textArea, juce::Justification::centred, false);
}

//==============================================================================
VariMuEditor::VariMuEditor (VariMuAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), meter (p.grDb),
      modeSwitch (*p.apvts.getParameter ("mode")),
      bigButton (*p.apvts.getParameter ("big"), "PREAMP", "PREAMP", true),
      bigModeButton (*p.apvts.getParameter ("bigse"), "6J7  PUSH-PULL", "6J7  SINGLE-ENDED", false),
      hotButton (*p.apvts.getParameter ("hot"), "HOT", "HOT", true, juce::Colour (0xffff5a3c)),
      balButton (*p.apvts.getParameter ("bal"), "BAL-LIM", "BAL-LIM", true, juce::Colour (0xff6fd06f)),
      thumpButton (*p.apvts.getParameter ("thump"), "ANTI-THUMP", "ANTI-THUMP", true, juce::Colour (0xff6fb8ff))
{
    auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& name)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setNumDecimalPlacesToDisplay (1);
        s.setTextValueSuffix (" dB");
        s.setDoubleClickReturnValue (true, 0.0);
        s.setLookAndFeel (&lnf);
        addAndMakeVisible (s);

        l.setText (name, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (makeFont (14.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, kPanelInk);
        addAndMakeVisible (l);
    };

    setup (inSlider,  inLabel,  "INPUT");
    setup (satSlider, satLabel, "GRID DRIVE");
    satSlider.setTextValueSuffix (" %");
    satSlider.setNumDecimalPlacesToDisplay (0);
    satSlider.setDoubleClickReturnValue (true, 0.0);
    setup (outSlider, outLabel, "OUTPUT");

    inAtt  = std::make_unique<SliderAttachment> (proc.apvts, "input",  inSlider);
    satAtt = std::make_unique<SliderAttachment> (proc.apvts, "saturation", satSlider);
    outAtt = std::make_unique<SliderAttachment> (proc.apvts, "output", outSlider);

    addAndMakeVisible (meter);
    addAndMakeVisible (modeSwitch);
    addAndMakeVisible (bigButton);
    addAndMakeVisible (bigModeButton);
    addAndMakeVisible (hotButton);
    addAndMakeVisible (balButton);
    addAndMakeVisible (thumpButton);
    setSize (440, 490);
}

VariMuEditor::~VariMuEditor()
{
    inSlider.setLookAndFeel (nullptr);
    satSlider.setLookAndFeel (nullptr);
    outSlider.setLookAndFeel (nullptr);
}

void VariMuEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bg (kPanelA, 0.0f, 0.0f, kPanelB, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    // escovado fino
    for (int y = 0; y < getHeight(); y += 2)
    {
        g.setColour ((y / 2) % 2 == 0 ? juce::Colours::white.withAlpha (0.035f) : juce::Colours::black.withAlpha (0.025f));
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    }

    g.setColour (juce::Colour (0xff6b5424));
    g.drawRect (getLocalBounds(), 2);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRect (getLocalBounds().reduced (2), 1);

    // parafusos
    for (auto pnt : { juce::Point<float> (12, 12), juce::Point<float> ((float) getWidth() - 12, 12),
                      juce::Point<float> (12, (float) getHeight() - 12),
                      juce::Point<float> ((float) getWidth() - 12, (float) getHeight() - 12) })
    {
        g.setColour (juce::Colour (0xff7d6430));
        g.fillEllipse (pnt.x - 5.5f, pnt.y - 5.5f, 11.0f, 11.0f);
        juce::ColourGradient head (juce::Colour (0xffd9d4c4), pnt.x - 3.0f, pnt.y - 3.0f,
                                   juce::Colour (0xff7a7869), pnt.x + 4.0f, pnt.y + 4.0f, false);
        g.setGradientFill (head);
        g.fillEllipse (pnt.x - 4.5f, pnt.y - 4.5f, 9.0f, 9.0f);
        g.setColour (juce::Colour (0xff3d3a30));
        g.drawLine (pnt.x - 3.2f, pnt.y - 1.4f, pnt.x + 3.2f, pnt.y + 1.4f, 1.3f);
    }

    // titulo gravado
    const auto titleArea = getLocalBounds().removeFromTop (38);
    g.setFont (makeFont (17.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("VARI-MU  6SK7", titleArea.translated (0, 1), juce::Justification::centred, false);
    g.setColour (kPanelInk);
    g.drawText ("VARI-MU  6SK7", titleArea, juce::Justification::centred, false);
}

void VariMuEditor::resized()
{
    auto r = getLocalBounds().reduced (24, 0);
    r.removeFromTop (38);
    meter.setBounds (r.removeFromTop (170));
    r.removeFromTop (10);
    auto modeRow = r.removeFromTop (30);
    balButton.setBounds (modeRow.removeFromRight (104));
    modeRow.removeFromRight (8);
    modeSwitch.setBounds (modeRow);
    r.removeFromTop (8);

    auto bigRow = r.removeFromTop (30);
    bigButton.setBounds (bigRow.removeFromLeft (100));
    bigRow.removeFromLeft (8);
    hotButton.setBounds (bigRow.removeFromRight (90));
    bigRow.removeFromRight (8);
    bigModeButton.setBounds (bigRow);
    r.removeFromTop (8);

    auto thumpRow = r.removeFromTop (30);
    thumpButton.setBounds (thumpRow.withSizeKeepingCentre (140, 30));
    r.removeFromTop (8);

    auto row = r.removeFromTop (150);
    const int w = row.getWidth() / 3;
    auto c1 = row.removeFromLeft (w);
    auto c2 = row.removeFromLeft (w);
    auto c3 = row;

    inLabel.setBounds   (c1.removeFromTop (20));
    inSlider.setBounds  (c1);
    satLabel.setBounds  (c2.removeFromTop (20));
    satSlider.setBounds (c2);
    outLabel.setBounds  (c3.removeFromTop (20));
    outSlider.setBounds (c3);
}
