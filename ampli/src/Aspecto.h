#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// Aspecto propio: papel, tinta y ámbar, como dibujado a mano. Nada copiado de amplis reales.
namespace colores
{
    const juce::Colour papel   { 0xffefe6d4 };
    const juce::Colour papelOscuro { 0xffe2d6bf };
    const juce::Colour tinta   { 0xff1d1712 };
    const juce::Colour madera  { 0xff2a211a };
    const juce::Colour fondo   { 0xff1d1712 };
    const juce::Colour ambar   { 0xfff0a636 };
    const juce::Colour verde   { 0xff7fbf6a };
    const juce::Colour rojo    { 0xffe0533d };
    const juce::Colour gris    { 0xff8a7e6d };
}

class AspectoTinta : public juce::LookAndFeel_V4
{
public:
    AspectoTinta()
    {
        setColour (juce::ComboBox::backgroundColourId, colores::papel.brighter (0.3f));
        setColour (juce::ComboBox::textColourId, colores::tinta);
        setColour (juce::ComboBox::outlineColourId, colores::tinta);
        setColour (juce::ComboBox::arrowColourId, colores::tinta);
        setColour (juce::PopupMenu::backgroundColourId, colores::papel);
        setColour (juce::PopupMenu::textColourId, colores::tinta);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, colores::ambar);
        setColour (juce::PopupMenu::highlightedTextColourId, colores::tinta);
        setColour (juce::TextButton::buttonColourId, colores::papel.brighter (0.3f));
        setColour (juce::TextButton::buttonOnColourId, colores::ambar);
        setColour (juce::TextButton::textColourOffId, colores::tinta);
        setColour (juce::TextButton::textColourOnId, colores::tinta);
        setColour (juce::Label::textColourId, colores::tinta);
        setColour (juce::ToggleButton::textColourId, colores::tinta);
        setColour (juce::ToggleButton::tickColourId, colores::tinta);
        setColour (juce::ToggleButton::tickDisabledColourId, colores::gris);
    }

    // Un trazo "a mano": círculo con un temblor fijo (siempre el mismo para cada perilla).
    static juce::Path circuloAMano (juce::Point<float> c, float r, int semilla)
    {
        juce::Path p;
        juce::Random rnd (semilla);
        const int puntos = 48;
        float fase1 = rnd.nextFloat() * 6.28f, fase2 = rnd.nextFloat() * 6.28f;
        for (int i = 0; i <= puntos; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) puntos;
            const float rr = r * (1.0f + 0.018f * std::sin (3.0f * a + fase1) + 0.012f * std::sin (5.0f * a + fase2));
            const auto pt = c.getPointOnCircumference (rr, a);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        p.closeSubPath();
        return p;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float inicio, float fin, juce::Slider& s) override
    {
        const auto zona = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
        const float r = juce::jmin (zona.getWidth(), zona.getHeight()) * 0.5f;
        const auto c = zona.getCentre();
        const int semilla = s.getName().hashCode();

        // Marcas 0..10 alrededor
        g.setColour (colores::tinta);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = inicio + (fin - inicio) * (float) i / 10.0f;
            const float largo = (i % 5 == 0) ? 0.22f : 0.12f;
            g.drawLine ({ c.getPointOnCircumference (r * 0.98f, a), c.getPointOnCircumference (r * (0.98f - largo), a) },
                        i % 5 == 0 ? 2.0f : 1.2f);
        }

        // Arco de ámbar hasta la posición
        const float rArco = r * 0.80f;
        juce::Path arco;
        arco.addCentredArc (c.x, c.y, rArco, rArco, 0.0f, inicio, inicio + (fin - inicio) * pos, true);
        g.setColour (colores::ambar);
        g.strokePath (arco, juce::PathStrokeType (r * 0.10f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Botón: sombra dura, cuerpo de papel, doble trazo de tinta
        const float rb = r * 0.64f;
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillPath (circuloAMano (c.translated (3.0f, 3.0f), rb, semilla));
        g.setColour (colores::papel.brighter (0.25f));
        g.fillPath (circuloAMano (c, rb, semilla));
        g.setColour (colores::tinta);
        g.strokePath (circuloAMano (c, rb, semilla), juce::PathStrokeType (2.2f));
        g.strokePath (circuloAMano (c, rb * 0.82f, semilla + 7), juce::PathStrokeType (0.9f));

        // Aguja
        const float a = inicio + (fin - inicio) * pos;
        g.drawLine ({ c.getPointOnCircumference (rb * 0.15f, a), c.getPointOnCircumference (rb * 0.95f, a) }, 3.2f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& fondoBoton,
                               bool encima, bool pulsado) override
    {
        auto zona = b.getLocalBounds().toFloat().reduced (2.0f);
        const float desplaz = pulsado ? 2.0f : 0.0f;
        auto cuerpo = zona.withTrimmedRight (3.0f).withTrimmedBottom (3.0f).translated (desplaz, desplaz);
        if (! pulsado)
        {
            g.setColour (colores::tinta);
            g.fillRoundedRectangle (cuerpo.translated (3.0f, 3.0f), 4.0f);
        }
        auto color = b.getToggleState() ? colores::ambar : fondoBoton;
        if (encima) color = color.brighter (0.08f);
        g.setColour (color);
        g.fillRoundedRectangle (cuerpo, 4.0f);
        g.setColour (colores::tinta);
        g.drawRoundedRectangle (cuerpo, 4.0f, 2.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int alto) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (15.0f, (float) alto * 0.46f), juce::Font::bold));
    }
};
