#include "PluginEditor.h"
#include <vector>

namespace
{
    const juce::Colour kInk      { 0xff1d1c19 };
    const juce::Colour kPanelA   { 0xff7fa830 };      // olive drab vivo, martelado (alto)
    const juce::Colour kPanelB   { 0xff5e8220 };      // olive drab vivo, martelado (baixo)
    const juce::Colour kEngrave  { 0xff1f2a0c };
    const juce::Colour kTape     { 0xffefede2 };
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

    // sombra suave (desfocada) de um path
    void softShadow (juce::Graphics& g, const juce::Path& path, float alpha, int radius, juce::Point<int> offset)
    {
        juce::DropShadow (juce::Colours::black.withAlpha (alpha), radius, offset).drawForPath (g, path);
    }

    void softShadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, float alpha, int radius, juce::Point<int> offset)
    {
        juce::Path p;
        p.addEllipse (r);
        softShadow (g, p, alpha, radius, offset);
    }

    // texto gravado na chapa: tinta escura + luz na borda de baixo do sulco
    void drawEngraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                       juce::Justification j = juce::Justification::centred)
    {
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawText (text, r.translated (0.0f, 1.0f), j, false);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawText (text, r.translated (0.0f, -0.6f), j, false);
        g.setColour (kEngrave);
        g.drawText (text, r, j, false);
    }

    // parafuso de fenda com escareado; o angulo da fenda varia de um para outro, como na peca real
    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float slotAngle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r - 1.5f, c.y - r - 1.0f, 2 * r + 3.0f, 2 * r + 3.0f);          // escareado
        softShadowEllipse (g, { c.x - r, c.y - r, 2 * r, 2 * r }, 0.45f, 3, { 1, 2 });
        juce::ColourGradient head (juce::Colour (0xffe4e3dc), c.x - r * 0.6f, c.y - r * 0.7f,
                                   juce::Colour (0xff5e5e5a), c.x + r * 0.8f, c.y + r * 0.9f, false);
        head.addColour (0.5, juce::Colour (0xffa9a8a2));
        g.setGradientFill (head);
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 0.7f);
        const auto d = juce::Point<float> (std::cos (slotAngle), std::sin (slotAngle)) * (r * 0.78f);
        g.setColour (juce::Colour (0xff2c2c29));
        g.drawLine ({ c - d, c + d }, r * 0.32f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine ({ c - d + juce::Point<float> (0.0f, r * 0.2f), c + d + juce::Point<float> (0.0f, r * 0.2f) }, 0.6f);
    }

    // fita crepe de rotulo, colada torta de leve, pontas rasgadas e papel com fibra
    void drawTape (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float tilt = 0.0f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (tilt, r.getCentreX(), r.getCentreY()));

        // contorno com as pontas rasgadas (serrilha irregular, sempre igual para o mesmo texto)
        juce::Random rnd ((juce::int64) text.hashCode() + 77);
        juce::Path tape;
        const float tooth = 2.2f;
        tape.startNewSubPath (r.getX(), r.getY());
        tape.lineTo (r.getRight(), r.getY());
        for (float y = r.getY() + tooth; y < r.getBottom(); y += tooth)
            tape.lineTo (r.getRight() + (rnd.nextFloat() - 0.5f) * 2.0f, y);
        tape.lineTo (r.getRight(), r.getBottom());
        tape.lineTo (r.getX(), r.getBottom());
        for (float y = r.getBottom() - tooth; y > r.getY(); y -= tooth)
            tape.lineTo (r.getX() + (rnd.nextFloat() - 0.5f) * 2.0f, y);
        tape.closeSubPath();

        softShadow (g, tape, 0.28f, 3, { 1, 2 });
        juce::ColourGradient paper (kTape, r.getX(), r.getY(), kTape.darker (0.07f), r.getX(), r.getBottom(), false);
        g.setGradientFill (paper);
        g.fillPath (tape);
        {
            juce::Graphics::ScopedSaveState c (g);
            g.reduceClipRegion (tape);
            for (int i = 0; i < (int) (r.getWidth() * 0.5f); ++i)                       // fibras do papel
            {
                const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
                g.setColour (juce::Colours::black.withAlpha (0.025f + rnd.nextFloat() * 0.03f));
                g.drawLine (x, y, x + 2.0f + rnd.nextFloat() * 4.0f, y + (rnd.nextFloat() - 0.5f) * 0.8f, 0.6f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.55f));                       // borda de cima levantada
            g.drawHorizontalLine ((int) r.getY(), r.getX(), r.getRight());
        }
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.strokePath (tape, juce::PathStrokeType (0.7f));
        g.setColour (kInk.withAlpha (0.92f));
        g.setFont (makeFont (r.getHeight() * 0.70f, juce::Font::bold));
        g.drawText (text, r.translated (0.0f, 0.5f), juce::Justification::centred, false);
    }

    // chapa martelada (hammertone): covinhas (diagrama de Voronoi), luz do canto superior esquerdo,
    // brilho nas cristas, manchas largas, granulado metalico e vinheta. Gerada em pixels fisicos.
    void drawHammertone (juce::Graphics& g, juce::Rectangle<float> r, juce::Rectangle<float> whole, float scale, int seed)
    {
        const int w = juce::roundToInt (r.getWidth() * scale), h = juce::roundToInt (r.getHeight() * scale);
        if (w < 4 || h < 4) return;

        juce::Random rnd (seed);
        const float cell = 7.0f * scale;
        const int gw = (int) std::ceil ((float) w / cell) + 3, gh = (int) std::ceil ((float) h / cell) + 3;
        std::vector<float> fx ((size_t) (gw * gh)), fy ((size_t) (gw * gh));
        for (int j = 0; j < gh; ++j)
            for (int i = 0; i < gw; ++i)
            {
                fx[(size_t) (j * gw + i)] = ((float) i - 1.0f + 0.15f + 0.7f * rnd.nextFloat()) * cell;
                fy[(size_t) (j * gw + i)] = ((float) j - 1.0f + 0.15f + 0.7f * rnd.nextFloat()) * cell;
            }

        const float mcell = 70.0f * scale;                                            // manchas largas
        const int mw = (int) std::ceil ((float) w / mcell) + 2, mh = (int) std::ceil ((float) h / mcell) + 2;
        std::vector<float> mot ((size_t) (mw * mh));
        for (auto& m : mot) m = rnd.nextFloat() * 2.0f - 1.0f;
        auto smooth = [] (float t) { return t * t * (3.0f - 2.0f * t); };

        const juce::Colour top = kPanelA, bot = kPanelB;
        juce::Image img (juce::Image::ARGB, w, h, false);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const float cx = whole.getCentreX() * scale, cy = whole.getCentreY() * scale;
        const float rx = whole.getWidth() * 0.5f * scale, ry = whole.getHeight() * 0.5f * scale;
        const float ox = r.getX() * scale, oy = r.getY() * scale;

        for (int y = 0; y < h; ++y)
        {
            const float ty = (oy + (float) y - whole.getY() * scale) / (whole.getHeight() * scale);
            const float br = top.getFloatRed()   + (bot.getFloatRed()   - top.getFloatRed())   * ty;
            const float bg = top.getFloatGreen() + (bot.getFloatGreen() - top.getFloatGreen()) * ty;
            const float bb = top.getFloatBlue()  + (bot.getFloatBlue()  - top.getFloatBlue())  * ty;

            for (int x = 0; x < w; ++x)
            {
                const float px = (float) x, py = (float) y;
                const int ci = (int) (px / cell) + 1, cj = (int) (py / cell) + 1;
                float d1 = 1e9f, d2 = 1e9f, sx = 0.0f, sy = 0.0f;
                for (int j = cj - 1; j <= cj + 1; ++j)
                    for (int i = ci - 1; i <= ci + 1; ++i)
                    {
                        const size_t k = (size_t) (j * gw + i);
                        const float dx = px - fx[k], dy = py - fy[k];
                        const float d = dx * dx + dy * dy;
                        if (d < d1) { d2 = d1; d1 = d; sx = dx; sy = dy; }
                        else if (d < d2) d2 = d;
                    }
                // covinha concava: a parede de baixo/direita encara a luz (clara), a de cima/esquerda fica escura
                const float shade = 0.085f * (sx + sy) / cell;
                const float ridge = 1.0f - juce::jlimit (0.0f, 1.0f, (std::sqrt (d2) - std::sqrt (d1)) / (0.22f * cell));

                const float mu = px / mcell, mv = py / mcell;
                const int mi = (int) mu, mj = (int) mv;
                const float fu = smooth (mu - (float) mi), fv = smooth (mv - (float) mj);
                auto M = [&] (int i, int j) { return mot[(size_t) (j * mw + i)]; };
                const float mott = (M (mi, mj) * (1 - fu) + M (mi + 1, mj) * fu) * (1 - fv)
                                 + (M (mi, mj + 1) * (1 - fu) + M (mi + 1, mj + 1) * fu) * fv;

                const float vx = (ox + px - cx) / rx, vy = (oy + py - cy) / ry;
                const float vig = 1.0f - 0.16f * (vx * vx * 0.6f + vy * vy) - 0.04f * (vx + vy);

                const float lum = vig * (1.0f + shade + 0.05f * ridge + 0.035f * mott + 0.05f * (rnd.nextFloat() - 0.5f));
                auto* pix = reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y));
                pix->setARGB (255, (juce::uint8) juce::jlimit (0.0f, 255.0f, br * lum * 255.0f),
                                   (juce::uint8) juce::jlimit (0.0f, 255.0f, bg * lum * 255.0f),
                                   (juce::uint8) juce::jlimit (0.0f, 255.0f, bb * lum * 255.0f));
            }
        }
        g.setOpacity (1.0f);                     // drawImage usa a opacidade da ultima cor escolhida
        g.drawImage (img, r);
    }

    // placa de latao escovado com escala gravada
    void drawPlate (juce::Graphics& g, juce::Point<float> c, float R, const juce::StringArray& labels,
                    const juce::Array<float>& angles, const juce::String& name, float labelR = 0.74f, float fontScale = 0.15f)
    {
        softShadowEllipse (g, { c.x - R, c.y - R, 2 * R, 2 * R }, 0.40f, 6, { 1, 3 });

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
        // patina: latao escurecido nas bordas, polido no centro pelo uso
        juce::ColourGradient patina (juce::Colours::transparentBlack, c.x, c.y,
                                     juce::Colour (0xff3a2c10).withAlpha (0.28f), c.x + R, c.y, true);
        patina.addColour (0.6, juce::Colours::transparentBlack);
        g.setGradientFill (patina);
        g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
        // reflexo largo do latao (luz do alto a esquerda)
        juce::ColourGradient glint (juce::Colours::white.withAlpha (0.22f), c.x - R * 0.45f, c.y - R * 0.55f,
                                    juce::Colours::white.withAlpha (0.0f), c.x - R * 0.45f + R * 0.7f, c.y - R * 0.55f + R * 0.7f, true);
        g.setGradientFill (glint);
        g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);

        g.setColour (juce::Colour (0xff6e5d35));
        g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (c.x - R * 0.955f, c.y - R * 0.955f, 2 * R * 0.955f, 2 * R * 0.955f, 0.8f);

        g.setColour (kEngrave);
        g.setFont (makeFont (R * fontScale, juce::Font::bold));
        for (int i = 0; i < labels.size(); ++i)
        {
            const float a = angles[i];
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawLine ({ polar (c, R * 0.945f, a).translated (0.0f, 0.8f), polar (c, R * 0.885f, a).translated (0.0f, 0.8f) }, 0.7f);
            g.setColour (kEngrave);
            g.drawLine ({ polar (c, R * 0.945f, a), polar (c, R * 0.885f, a) }, 1.3f);
            drawEngraved (g, labels[i], juce::Rectangle<float> (R * 0.6f, R * 0.2f).withCentre (polar (c, R * labelR, a)));
        }
        g.setFont (makeFont (R * 0.16f, juce::Font::bold));
        drawEngraved (g, name, juce::Rectangle<float> (R * 1.3f, R * 0.22f).withCentre (polar (c, R * 0.80f, juce::MathConstants<float>::pi)));
    }

    // knob preto de baquelite com saia serrilhada e risco branco
    void drawBlackKnob (juce::Graphics& g, juce::Point<float> c, float kr, float angle)
    {
        softShadowEllipse (g, { c.x - kr, c.y - kr, 2 * kr, 2 * kr }, 0.55f, 9, { 3, 6 });
        softShadowEllipse (g, { c.x - kr, c.y - kr, 2 * kr, 2 * kr }, 0.45f, 3, { 1, 2 });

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
        for (int i = 0; i < flutes * 2; i += 2)                                      // brilho nas estrias do lado da luz
        {
            const float a = (float) i / (flutes * 2) * juce::MathConstants<float>::twoPi;
            const float lit = juce::jmax (0.0f, std::cos (a + 0.785f));
            g.setColour (juce::Colours::white.withAlpha (0.16f * lit));
            g.drawLine ({ polar (c, kr * 0.99f, a), polar (c, kr * 0.80f, a) }, 1.0f);
        }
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
        // furo no painel (o trimpot fica rebaixado)
        const float hr = br + 3.0f;
        juce::ColourGradient hole (juce::Colour (0xff0e1205), tc.x, tc.y - hr, juce::Colour (0xff36461a), tc.x, tc.y + hr, false);
        g.setGradientFill (hole);
        g.fillEllipse (tc.x - hr, tc.y - hr, 2 * hr, 2 * hr);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawEllipse (tc.x - hr, tc.y - hr + 0.8f, 2 * hr, 2 * hr, 0.8f);
        softShadowEllipse (g, { tc.x - br, tc.y - br, 2 * br, 2 * br }, 0.6f, 3, { 1, 2 });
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

namespace
{
    // geometria simetrica, como o medidor do BA-6A: pivo escondido abaixo da janela, no centro;
    // 30 na ponta esquerda, 0 na ponta direita, titulo curvado acompanhando o arco
    struct MeterGeom
    {
        static constexpr float aSpan = 0.63f;                              // radianos para cada lado da vertical
        static constexpr double kMax = 30.0, kLaw = 24.0;

        explicit MeterGeom (juce::Rectangle<float> f)
            : face (f), h (f.getHeight()), pivot (f.getCentreX(), f.getBottom() + 0.62f * h), Rs (1.22f * h) {}

        // lei do medidor de corrente de catodo: comprimida no alto da escala, aberta perto de 0
        static double frac (double v) { return (1.0 - std::pow (10.0, -v / kLaw)) / (1.0 - std::pow (10.0, -kMax / kLaw)); }
        float angle (double v) const  { return (float) (aSpan - 2.0 * aSpan * frac (v)); }
        juce::Point<float> pt (float R, float a) const { return polar (pivot, R, a); }

        juce::Rectangle<float> face;
        float h;
        juce::Point<float> pivot;
        float Rs;
    };

    constexpr float kBezel = 9.0f;
}

void VuMeter::renderFace (float scale)
{
    const auto b = getLocalBounds().toFloat();
    face = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (b.getWidth() * scale)),
                        juce::jmax (1, juce::roundToInt (b.getHeight() * scale)), true);
    faceScale = scale;
    juce::Graphics g (face);
    g.addTransform (juce::AffineTransform::scale (scale));

    const float corner = b.getHeight() * 0.22f;
    auto bez = b.reduced (2.0f);

    // moldura de baquelite preta, com sombra no painel e brilho na quina de cima
    {
        juce::Path p;
        p.addRoundedRectangle (bez, corner);
        softShadow (g, p, 0.55f, 7, { 2, 4 });
        juce::ColourGradient bk (juce::Colour (0xff3a3a37), bez.getX(), bez.getY(), juce::Colour (0xff080808), bez.getX(), bez.getBottom(), false);
        bk.addColour (0.12, juce::Colour (0xff1e1e1c));
        g.setGradientFill (bk);
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (bez.reduced (0.8f), corner, 0.9f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (bez, corner, 1.0f);
    }

    // degrau interno da moldura
    const auto lip = b.reduced (kBezel - 2.0f);
    juce::ColourGradient lipG (juce::Colour (0xff050505), lip.getX(), lip.getY(), juce::Colour (0xff4a4a46), lip.getX(), lip.getBottom(), false);
    g.setGradientFill (lipG);
    g.fillRoundedRectangle (lip, corner * 0.85f);

    const auto f = b.reduced (kBezel);
    const float fr = corner * 0.78f;
    juce::Path clip;
    clip.addRoundedRectangle (f, fr);

    // mostrador iluminado por tras (lampada ambar)
    juce::ColourGradient glow (juce::Colour (0xfffff6d6), f.getCentreX(), f.getY() + f.getHeight() * 0.45f,
                               juce::Colour (0xffe39a3c), f.getX() - f.getWidth() * 0.05f, f.getBottom(), true);
    glow.addColour (0.45, juce::Colour (0xfffde9a8));
    glow.addColour (0.80, juce::Colour (0xfff3bf68));
    g.setGradientFill (glow);
    g.fillPath (clip);

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (clip);

    // papel do mostrador: granulado fino e manchas de idade
    {
        juce::Random rnd (6007);
        for (int i = 0; i < (int) (f.getWidth() * f.getHeight() / 14.0f); ++i)
        {
            const float x = f.getX() + rnd.nextFloat() * f.getWidth(), y = f.getY() + rnd.nextFloat() * f.getHeight();
            g.setColour ((rnd.nextBool() ? juce::Colour (0xff7a5418) : juce::Colours::white).withAlpha (0.03f + rnd.nextFloat() * 0.04f));
            g.fillRect (x, y, 0.8f, 0.8f);
        }
        for (int i = 0; i < 6; ++i)
        {
            const float rr = 10.0f + rnd.nextFloat() * 26.0f;
            const auto c = juce::Point<float> (f.getX() + rnd.nextFloat() * f.getWidth(), f.getY() + rnd.nextFloat() * f.getHeight());
            juce::ColourGradient stain (juce::Colour (0xff9c6a20).withAlpha (0.06f), c.x, c.y, juce::Colour (0xff9c6a20).withAlpha (0.0f), c.x + rr, c.y, true);
            g.setGradientFill (stain);
            g.fillEllipse (c.x - rr, c.y - rr, 2 * rr, 2 * rr);
        }
    }

    const MeterGeom m (f);
    const float h = m.h;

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
            const auto  c  = m.pt (R, ac);
            juce::Graphics::ScopedSaveState st (g);
            g.addTransform (juce::AffineTransform::rotation (ac, c.x, c.y));
            g.drawText (juce::String::charToString (text[i]), juce::Rectangle<float> (w[i] + 4.0f, size * 1.3f).withCentre (c),
                        juce::Justification::centred, false);
            a += w[i] / R;
        }
    };

    // a tinta impressa fica um pouco translucida sobre o papel iluminado
    const auto ink = kInk.withAlpha (0.9f);

    // arco da escala, com as pontas dobradas para baixo
    juce::Path arc;
    arc.addCentredArc (m.pivot.x, m.pivot.y, m.Rs, m.Rs, 0.0f, -MeterGeom::aSpan, MeterGeom::aSpan, true);
    g.setColour (ink);
    g.strokePath (arc, juce::PathStrokeType (1.5f));
    for (float e : { -MeterGeom::aSpan, MeterGeom::aSpan })
        g.drawLine ({ m.pt (m.Rs, e), m.pt (m.Rs - h * 0.07f, e) }, 1.5f);

    // faixa vermelha (CHECK, 5..7 dB) logo abaixo do arco
    juce::Path red;
    red.addCentredArc (m.pivot.x, m.pivot.y, m.Rs - h * 0.03f, m.Rs - h * 0.03f, 0.0f, m.angle (7.0), m.angle (5.0), true);
    g.setColour (juce::Colour (0xe0c8302a));
    g.strokePath (red, juce::PathStrokeType (h * 0.035f));

    g.setColour (ink);
    for (int v : { 30, 20, 15, 10, 7, 5, 3, 1, 0 })
    {
        const float a = m.angle (v);
        g.drawLine ({ m.pt (m.Rs, a), m.pt (m.Rs + h * 0.065f, a) }, 1.5f);
        arcText (juce::String (v), m.Rs + h * 0.13f, a, h * 0.085f, 0.0f);
    }
    for (int v : { 2, 4, 6, 8, 12, 25 })
        g.drawLine ({ m.pt (m.Rs, m.angle (v)), m.pt (m.Rs + h * 0.035f, m.angle (v)) }, 1.0f);

    arcText ("DB GAIN REDUCTION", m.Rs + h * 0.29f, 0.0f, h * 0.082f, 1.2f);
    arcText ("CHECK", m.Rs - h * 0.12f, m.angle (6.0), h * 0.06f, 0.5f);
    g.drawLine ({ m.pt (m.Rs, m.angle (2.0)), m.pt (m.Rs - h * 0.05f, m.angle (2.0)) }, 1.0f);
    arcText ("HEATER", m.Rs - h * 0.12f, m.angle (2.0), h * 0.06f, 0.5f);

    // luz da lampada cai nas bordas
    juce::ColourGradient vig (juce::Colours::transparentBlack, f.getCentreX(), f.getCentreY() + h * 0.1f,
                              juce::Colour (0xff3a1c00).withAlpha (0.30f), f.getX() - f.getWidth() * 0.08f, f.getY(), true);
    vig.addColour (0.55, juce::Colours::transparentBlack);
    g.setGradientFill (vig);
    g.fillRect (f);
}

void VuMeter::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    if (face.isNull() || std::abs (scale - faceScale) > 0.01f)
        renderFace (scale);
    g.setOpacity (1.0f);
    g.drawImage (face, getLocalBounds().toFloat());

    const auto b = getLocalBounds().toFloat();
    const auto f = b.reduced (kBezel);
    const float fr = b.getHeight() * 0.22f * 0.78f;
    const MeterGeom m (f);
    const float h = m.h;

    juce::Graphics::ScopedSaveState ss (g);
    {
        juce::Path clip;
        clip.addRoundedRectangle (f, fr);
        g.reduceClipRegion (clip);
    }

    // ponteiro (repousa no 0, a direita), com sombra difusa no mostrador
    const float a = m.angle (pos);
    const auto p0 = m.pt (m.Rs * 0.4f, a), p1 = m.pt (m.Rs + h * 0.03f, a);
    g.setColour (juce::Colours::black.withAlpha (0.07f));
    g.drawLine ({ p0.translated (4.0f, 3.0f), p1.translated (4.0f, 3.0f) }, 3.2f);
    g.setColour (juce::Colours::black.withAlpha (0.12f));
    g.drawLine ({ p0.translated (3.0f, 2.0f), p1.translated (3.0f, 2.0f) }, 1.4f);
    g.setColour (juce::Colour (0xff141414));
    g.drawLine ({ p0, p1 }, 1.3f);
    g.drawLine ({ m.pt (m.Rs - h * 0.16f, a), m.pt (m.Rs - h * 0.02f, a) }, 0.6f);
    g.fillEllipse (juce::Rectangle<float> (h * 0.05f, h * 0.05f).withCentre (m.pt (m.Rs - h * 0.09f, a)));

    // sombra da moldura sobre o mostrador (o vidro fica recuado)
    juce::ColourGradient top (juce::Colours::black.withAlpha (0.38f), 0.0f, f.getY(), juce::Colours::transparentBlack, 0.0f, f.getY() + 16.0f, false);
    g.setGradientFill (top);
    g.fillRect (f);
    juce::ColourGradient left (juce::Colours::black.withAlpha (0.18f), f.getX(), 0.0f, juce::Colours::transparentBlack, f.getX() + 10.0f, 0.0f, false);
    g.setGradientFill (left);
    g.fillRect (f);

    // vidro: faixa de reflexo diagonal + brilho fino na quina de cima
    juce::Path band;
    band.startNewSubPath (f.getX() + f.getWidth() * 0.08f, f.getY());
    band.lineTo (f.getX() + f.getWidth() * 0.34f, f.getY());
    band.lineTo (f.getX() + f.getWidth() * 0.16f, f.getBottom());
    band.lineTo (f.getX() - f.getWidth() * 0.10f, f.getBottom());
    band.closeSubPath();
    juce::ColourGradient glare (juce::Colours::white.withAlpha (0.20f), f.getX(), f.getY(), juce::Colours::white.withAlpha (0.0f), f.getX(), f.getBottom(), false);
    g.setGradientFill (glare);
    g.fillPath (band);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.14f), f.getX(), f.getY(),
                                juce::Colours::white.withAlpha (0.0f), f.getX(), f.getY() + h * 0.4f, false);
    g.setGradientFill (sheen);
    g.fillRect (f);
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

    // anel cromado, com sombra macia no painel
    softShadowEllipse (g, btn, 0.5f, 6, { 1, 3 });
    juce::ColourGradient chrome (juce::Colour (0xfff4f4f0), btn.getX(), btn.getY(), juce::Colour (0xff5e5e5a), btn.getRight(), btn.getBottom(), false);
    chrome.addColour (0.45, juce::Colour (0xffb8b8b2));
    chrome.addColour (0.55, juce::Colour (0xff8a8a85));
    g.setGradientFill (chrome);
    g.fillEllipse (btn);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawEllipse (btn, 0.8f);

    // lente / botao
    auto lens = btn.reduced (d * 0.17f);
    if (lamp)
    {
        if (on)
        {
            // halo da lampada no painel em volta do anel
            juce::ColourGradient halo (lampOn.withAlpha (0.35f), btn.getCentreX(), btn.getCentreY(),
                                       lampOn.withAlpha (0.0f), btn.getCentreX() + d * 0.85f, btn.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillEllipse (btn.expanded (d * 0.35f));
            juce::ColourGradient lit (juce::Colours::white.interpolatedWith (lampOn, 0.35f), lens.getCentreX(), lens.getCentreY(),
                                      lampOn.darker (0.35f), lens.getX(), lens.getY(), true);
            lit.addColour (0.45, lampOn.brighter (0.3f));
            g.setGradientFill (lit);
            g.fillEllipse (lens);
        }
        else
        {
            // lente apagada: vidro colorido escuro, com a cor ainda visivel no fundo
            juce::ColourGradient dark (lampOn.darker (1.2f).withSaturation (0.45f), lens.getCentreX(), lens.getBottom() - lens.getHeight() * 0.2f,
                                       lampOn.darker (3.0f).withSaturation (0.3f), lens.getCentreX(), lens.getY(), true);
            g.setGradientFill (dark);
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
VariMuEditor::VariMuEditor (VariMuAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), meter (p.grDb),
      timeKnob (*p.apvts.getParameter ("mode"), *p.apvts.getParameter ("bal")),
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
    thrSlider.setDoubleClickReturnValue (true, 0.0);

    inAtt  = std::make_unique<SliderAttachment> (proc.apvts, "input",  inSlider);
    thrAtt = std::make_unique<SliderAttachment> (proc.apvts, "threshold", thrSlider);
    outAtt = std::make_unique<SliderAttachment> (proc.apvts, "output", outSlider);
    satAtt = std::make_unique<SliderAttachment> (proc.apvts, "saturation", satSlider);

    addAndMakeVisible (meter);
    addAndMakeVisible (timeKnob);
    addAndMakeVisible (bypassButton);
    setSize (800, 450);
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

    // uma porta do painel: chapa martelada + chanfro (luz em cima, sombra embaixo)
    void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Rectangle<float> whole, float scale, int seed)
    {
        drawHammertone (g, r, whole, scale, seed);
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (r.getX(), r.getY() + 1.0f, r.getWidth(), 1.0f);
        g.fillRect (r.getX(), r.getY(), 1.0f, r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        g.fillRect (r.getRight() - 1.0f, r.getY(), 1.0f, r.getHeight());
    }

    // desgaste: brilho de uso em volta dos knobs (dedos polem a tinta) e riscos finos
    void drawWear (juce::Graphics& g, juce::Point<float> c, float R, int seed)
    {
        juce::ColourGradient rub (juce::Colours::white.withAlpha (0.0f), c.x, c.y, juce::Colours::white.withAlpha (0.0f), c.x + R * 1.35f, c.y, true);
        rub.addColour (0.72, juce::Colours::white.withAlpha (0.05f));
        g.setGradientFill (rub);
        g.fillEllipse (c.x - R * 1.35f, c.y - R * 1.35f, 2.7f * R, 2.7f * R);
        juce::Random rnd (seed);
        for (int i = 0; i < 7; ++i)
        {
            const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, r0 = R * (1.03f + rnd.nextFloat() * 0.2f);
            juce::Path scr;
            scr.addCentredArc (c.x, c.y, r0, r0, 0.0f, a, a + 0.15f + rnd.nextFloat() * 0.35f, true);
            g.setColour (juce::Colours::white.withAlpha (0.07f + rnd.nextFloat() * 0.06f));
            g.strokePath (scr, juce::PathStrokeType (0.6f));
        }
    }

    void drawHinge (juce::Graphics& g, float x0, float x1, float y)
    {
        auto r = juce::Rectangle<float> (x0, y - 5.0f, x1 - x0, 10.0f);
        juce::Path sh;
        sh.addRoundedRectangle (r, 4.0f);
        softShadow (g, sh, 0.45f, 4, { 0, 2 });
        juce::ColourGradient chrome (juce::Colour (0xfff2f2ee), 0.0f, r.getY(), juce::Colour (0xff77777a), 0.0f, r.getBottom(), false);
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colour (0xff55554f));
        for (float x = x0 + 24.0f; x < x1 - 4.0f; x += 24.0f)
            g.drawLine (x, r.getY() + 1.0f, x, r.getBottom() - 1.0f, 1.0f);
        g.drawRoundedRectangle (r, 4.0f, 0.8f);
    }

    // lampada piloto (sempre acesa, como a de "power" do painel): espelha o BYPASS do outro lado
    void drawPilotLamp (juce::Graphics& g, juce::Point<float> centre)
    {
        drawTape (g, juce::Rectangle<float> (84.0f, 18.0f).withCentre (centre.translated (0.0f, -28.0f)), "power", -0.006f);
        const float d = 46.0f;
        auto btn = juce::Rectangle<float> (d, d).withCentre (centre.translated (0.0f, 12.0f));
        const juce::Colour lamp (0xffff9a3c);
        softShadowEllipse (g, btn, 0.5f, 6, { 1, 3 });
        juce::ColourGradient halo (lamp.withAlpha (0.30f), btn.getCentreX(), btn.getCentreY(),
                                   lamp.withAlpha (0.0f), btn.getCentreX() + d * 0.85f, btn.getCentreY(), true);
        g.setGradientFill (halo);
        g.fillEllipse (btn.expanded (d * 0.35f));
        juce::ColourGradient chrome (juce::Colour (0xfff4f4f0), btn.getX(), btn.getY(), juce::Colour (0xff5e5e5a), btn.getRight(), btn.getBottom(), false);
        chrome.addColour (0.45, juce::Colour (0xffb8b8b2));
        chrome.addColour (0.55, juce::Colour (0xff8a8a85));
        g.setGradientFill (chrome);
        g.fillEllipse (btn);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (btn, 0.8f);
        // lente facetada (joia) acesa
        auto lens = btn.reduced (d * 0.17f);
        juce::ColourGradient lit (juce::Colours::white.interpolatedWith (lamp, 0.35f), lens.getCentreX(), lens.getCentreY(),
                                  lamp.darker (0.4f), lens.getX(), lens.getY(), true);
        lit.addColour (0.45, lamp.brighter (0.25f));
        g.setGradientFill (lit);
        g.fillEllipse (lens);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        const auto lc = lens.getCentre();
        for (int i = 0; i < 8; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 8.0f;
            g.drawLine ({ polar (lc, lens.getWidth() * 0.2f, a), polar (lc, lens.getWidth() * 0.5f, a) }, 0.6f);
        }
        g.drawEllipse (lens.reduced (lens.getWidth() * 0.3f), 0.6f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (lens, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.fillEllipse (lens.withSizeKeepingCentre (lens.getWidth() * 0.35f, lens.getHeight() * 0.2f).translated (-lens.getWidth() * 0.12f, -lens.getHeight() * 0.22f));
    }

    void drawBadge (juce::Graphics& g, juce::Point<float> c, float r)
    {
        softShadowEllipse (g, { c.x - r, c.y - r, 2 * r, 2 * r }, 0.45f, 5, { 1, 3 });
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
        // reflexo do esmalte
        juce::ColourGradient gl (juce::Colours::white.withAlpha (0.35f), c.x, c.y - e, juce::Colours::white.withAlpha (0.0f), c.x, c.y, false);
        g.setGradientFill (gl);
        g.fillEllipse (c.x - e * 0.8f, c.y - e * 0.95f, 1.6f * e, e);
    }
}

void VariMuEditor::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    if (background.isNull() || std::abs (scale - backgroundScale) > 0.01f
        || background.getWidth() != juce::roundToInt (getWidth() * scale))
    {
        backgroundScale = scale;
        background = juce::Image (juce::Image::RGB, juce::roundToInt (getWidth() * scale), juce::roundToInt (getHeight() * scale), true);
        juce::Graphics bg (background);
        bg.addTransform (juce::AffineTransform::scale (scale));
        const auto full = getLocalBounds().toFloat();

        drawPanel (bg, full.withBottom (kSeamY), full, scale, 1957);
        drawPanel (bg, full.withTop (kSeamY + 3.0f), full, scale, 1941);

        // fresta entre as duas portas do painel
        bg.setColour (juce::Colour (0xff141808));
        bg.fillRect (0.0f, kSeamY, full.getWidth(), 3.0f);

        drawHinge (bg, 98.0f, 285.0f, kSeamY + 12.0f);
        drawHinge (bg, 510.0f, 700.0f, kSeamY + 12.0f);

        drawBadge (bg, { 118.0f, 62.0f }, 19.0f);
        drawPilotLamp (bg, { 118.0f, 150.0f });
        drawBadge (bg, { 682.0f, 62.0f }, 19.0f);

        for (int i = 0; i < 4; ++i)
            drawWear (bg, { kKnobX[i], kKnobY }, kPlateR, 300 + i);

        // fitas dos knobs
        const char* tapes[4] = { "in", "thresh", "time", "out" };
        const float tapeW[4] = { 40.0f, 70.0f, 58.0f, 50.0f };
        const float tilt[4]  = { 0.0f, -0.01f, 0.012f, -0.008f };
        for (int i = 0; i < 4; ++i)
            drawTape (bg, juce::Rectangle<float> (tapeW[i], 22.0f).withCentre ({ kKnobX[i], kKnobY - kPlateR - 18.0f }), tapes[i], tilt[i]);

        // gravacao central
        bg.setFont (makeFont (17.0f, juce::Font::bold));
        auto title = juce::Rectangle<float> (220.0f, 24.0f).withCentre ({ 400.0f, kKnobY - 52.0f });
        drawEngraved (bg, "VARI-MU  6SK7", title);
        bg.setFont (makeFont (10.5f, juce::Font::bold));
        drawEngraved (bg, "LEVELING  AMPLIFIER", title.translated (0.0f, 20.0f));

        // rotulo do trimpot de Grid Drive
        drawTape (bg, juce::Rectangle<float> (78.0f, 18.0f).withCentre ({ 400.0f, kKnobY - 2.0f }), "grid drive", 0.006f);
        bg.setFont (makeFont (9.5f, juce::Font::bold));
        drawEngraved (bg, "0", juce::Rectangle<float> (20.0f, 12.0f).withCentre ({ 372.0f, kKnobY + 58.0f }));
        drawEngraved (bg, "100", juce::Rectangle<float> (24.0f, 12.0f).withCentre ({ 428.0f, kKnobY + 58.0f }));

        // parafusos (cantos e fixacao das portas)
        const float W = full.getWidth(), H = full.getHeight();
        const juce::Point<float> screws[] = { { 14, 14 }, { W - 14, 14 }, { 14, H - 14 }, { W - 14, H - 14 },
                                              { 14, kSeamY - 14 }, { W - 14, kSeamY - 14 }, { 400, 14 } };
        const float slots[] = { 0.3f, 1.9f, 2.6f, 0.9f, 1.4f, 0.1f, 2.2f };
        for (int i = 0; i < (int) std::size (screws); ++i)
            drawScrew (bg, screws[i], 5.0f, slots[i]);
    }
    g.setOpacity (1.0f);
    g.drawImage (background, getLocalBounds().toFloat());
}

void VariMuEditor::resized()
{
    meter.setBounds (juce::Rectangle<int> (340, 194).withCentre ({ 400, 128 }));

    auto knob = [] (int i) { return juce::Rectangle<int> ((int) (2 * kPlateR), (int) (2 * kPlateR)).withCentre ({ (int) kKnobX[i], (int) kKnobY }); };
    inSlider.setBounds  (knob (0));
    thrSlider.setBounds (knob (1));
    satSlider.setBounds (juce::Rectangle<int> (60, 60).withCentre ({ 400, (int) kKnobY + 34 }));
    timeKnob.setBounds  (knob (2));
    outSlider.setBounds (knob (3));

    // BYPASS a direita do medidor, sob o emblema (a esquerda fica a lampada piloto, desenhada no fundo)
    bypassButton.setBounds (juce::Rectangle<int> (92, 76).withCentre ({ 682, 150 }));
}
