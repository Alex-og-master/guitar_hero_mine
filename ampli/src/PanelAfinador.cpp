#include "PanelAfinador.h"
#include <algorithm>

namespace
{
    juce::String u8 (const char* t) { return juce::String::fromUTF8 (t); }
    juce::Font letra (float tam, bool negrita = false)
    {
        return juce::Font (juce::FontOptions (tam, negrita ? juce::Font::bold : juce::Font::plain));
    }
    const char* ordinal[6] = { "6.ª", "5.ª", "4.ª", "3.ª", "2.ª", "1.ª" };
}

PanelAfinador::PanelAfinador (Procesador& p) : proc (p)
{
    int i = 1;
    for (auto& a : afinador::afinaciones())
        selector.addItem (u8 (a.nombre), i++);
    auto& estado = proc.parametros.state;
    selector.setSelectedItemIndex (juce::jlimit (0, (int) afinador::afinaciones().size() - 1,
                                                 (int) estado.getProperty ("afinacion", 0)), juce::dontSendNotification);
    selector.onChange = [this] { guardarAjustes(); repaint(); };
    addAndMakeVisible (selector);

    etiquetaLa.setText ("La =", juce::dontSendNotification);
    etiquetaLa.setFont (letra (15.0f, true));
    etiquetaLa.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (etiquetaLa);
    la.setRange (430.0, 450.0, 1.0);
    la.setValue ((double) estado.getProperty ("la", 440), juce::dontSendNotification);
    la.setTextValueSuffix (" Hz");
    la.setColour (juce::Slider::textBoxTextColourId, colores::tinta);
    la.setColour (juce::Slider::textBoxOutlineColourId, colores::tinta);
    la.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 26);
    la.onValueChange = [this] { guardarAjustes(); };
    addAndMakeVisible (la);

    silenciar.setButtonText (u8 ("Silenciar el ampli mientras afino"));
    silenciar.setToggleState ((bool) estado.getProperty ("silenciarAfinando", true), juce::dontSendNotification);
    silenciar.onClick = [this] { guardarAjustes(); proc.silenciarSalida.store (isVisible() && silenciar.getToggleState()); };
    addAndMakeVisible (silenciar);

    cerrar.setButtonText ("Cerrar");
    cerrar.onClick = [this] { if (alCerrar) alCerrar(); };
    addAndMakeVisible (cerrar);
}

PanelAfinador::~PanelAfinador() { proc.silenciarSalida.store (false); }

const afinador::Afinacion& PanelAfinador::afinacionActual() const
{
    const int i = juce::jlimit (0, (int) afinador::afinaciones().size() - 1, selector.getSelectedItemIndex());
    return afinador::afinaciones()[(size_t) i];
}

void PanelAfinador::guardarAjustes()
{
    auto& estado = proc.parametros.state;
    estado.setProperty ("afinacion", selector.getSelectedItemIndex(), nullptr);
    estado.setProperty ("la", (int) la.getValue(), nullptr);
    estado.setProperty ("silenciarAfinando", silenciar.getToggleState(), nullptr);
}

void PanelAfinador::visibilityChanged()
{
    proc.silenciarSalida.store (isVisible() && silenciar.getToggleState());
    if (isVisible()) startTimerHz (20); else stopTimer();
}

void PanelAfinador::timerCallback()
{
    proc.copiarUltimas (ventana.data(), (int) ventana.size());
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const float f = detector.detectar (ventana.data(), (int) ventana.size(), fs);

    if (f > 0.0f)
    {
        // Mediana de las últimas lecturas (quita saltos sueltos) y suavizado ligero.
        if (numUltimas > 0 && std::abs (std::log2 (f / ultimas[(numUltimas - 1) % 5])) > 0.04)
            numUltimas = 0;                                  // nota nueva: empezar de cero
        ultimas[numUltimas % 5] = f;
        ++numUltimas;
        float copia[5];
        const int k = std::min (numUltimas, 5);
        std::copy (ultimas, ultimas + k, copia);
        std::sort (copia, copia + k);
        const float mediana = copia[k / 2];
        hz = (sinSenal > 2 || hz <= 0.0f) ? mediana : hz * 0.6f + mediana * 0.4f;
        sinSenal = 0;
    }
    else
    {
        ++sinSenal;
    }
    repaint();
}

void PanelAfinador::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (r.reduced (2.0f).translated (5.0f, 5.0f), 6.0f);
    r = r.reduced (2.0f).withTrimmedRight (5.0f).withTrimmedBottom (5.0f);
    g.setColour (colores::papel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colores::tinta);
    g.drawRoundedRectangle (r, 6.0f, 2.0f);
    g.setFont (letra (12.0f, true));
    g.drawText ("AFINADOR", getLocalBounds().reduced (16, 12).removeFromTop (16), juce::Justification::topLeft);

    const auto& af = afinacionActual();
    const double ref = la.getValue();
    const bool hay = hz > 0.0f && sinSenal < 12;                // mantiene la lectura ~0,6 s al dejar de sonar
    afinador::Cuerda cuerda { -1, 0, 0.0 };
    if (hay) cuerda = afinador::cuerdaMasCercana (af, hz, ref);
    const bool cerca = hay && std::abs (cuerda.cents) < 300.0;  // si estás a más de 3 semitonos, se muestra la nota sin más
    const double cents = cerca ? cuerda.cents : 0.0;
    const bool afinada = cerca && std::abs (cents) <= 4.0;

    // Nota grande
    {
        auto z = zonaNota;
        if (hay)
        {
            const int midiReal = (int) std::lround (afinador::hzAMidi (hz, ref));
            const int midiMostrar = cerca ? cuerda.midi : midiReal;
            g.setColour (afinada ? colores::verde.darker (0.35f) : colores::tinta);
            g.setFont (letra (78.0f, true));
            auto zNombre = z.removeFromTop (86);
            g.drawText (u8 (afinador::nombreNota (midiMostrar)) + juce::String (afinador::octava (midiMostrar)),
                        zNombre, juce::Justification::centred);
            g.setFont (letra (16.0f));
            g.setColour (colores::tinta);
            juce::String linea = cerca ? u8 ("Cuerda ") + u8 (ordinal[cuerda.indice]) + "   " : juce::String();
            linea += juce::String (hz, 1) + " Hz";
            g.drawText (linea, z.removeFromTop (22), juce::Justification::centred);

            g.setFont (letra (22.0f, true));
            juce::String consejo = ! cerca   ? u8 ("Toca una cuerda al aire")
                                 : afinada   ? u8 ("¡Afinada!")
                                 : cents < 0 ? u8 ("Aprieta (sube) ↑")
                                             : u8 ("Afloja (baja) ↓");
            g.setColour (afinada ? colores::verde.darker (0.35f) : cerca ? colores::rojo.darker (0.1f) : colores::gris);
            g.drawText (consejo, z.removeFromTop (30), juce::Justification::centred);
        }
        else
        {
            g.setColour (colores::gris);
            g.setFont (letra (22.0f, true));
            g.drawText (u8 ("Toca una cuerda al aire"), z.withSizeKeepingCentre (z.getWidth(), 40), juce::Justification::centred);
        }
    }

    // Dial de −50 a +50 cents
    {
        auto d = zonaDial.toFloat();
        const float y = d.getCentreY() + 10.0f;
        g.setColour (colores::verde.withAlpha (0.35f));
        const float x0 = d.getX(), w = d.getWidth();
        auto xDe = [&] (double c) { return x0 + w * (float) ((juce::jlimit (-50.0, 50.0, c) + 50.0) / 100.0); };
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xDe (-4), y - 26.0f, xDe (4), y));
        g.setColour (colores::tinta);
        g.drawLine (x0, y, x0 + w, y, 2.0f);
        for (int c = -50; c <= 50; c += 5)
        {
            const float alto = c == 0 ? 26.0f : c % 25 == 0 ? 18.0f : 9.0f;
            g.drawLine (xDe (c), y, xDe (c), y - alto, c % 25 == 0 ? 2.0f : 1.0f);
        }
        g.setFont (letra (12.0f));
        g.drawText ("-50", juce::Rectangle<float> (x0 - 20.0f, y + 4.0f, 40.0f, 16.0f), juce::Justification::centred);
        g.drawText ("0", juce::Rectangle<float> (xDe (0) - 20.0f, y + 4.0f, 40.0f, 16.0f), juce::Justification::centred);
        g.drawText ("+50", juce::Rectangle<float> (x0 + w - 20.0f, y + 4.0f, 40.0f, 16.0f), juce::Justification::centred);
        if (cerca)
        {
            const float x = xDe (cents);
            g.setColour (afinada ? colores::verde.darker (0.2f) : colores::rojo);
            g.fillRoundedRectangle (x - 3.0f, y - 44.0f, 6.0f, 44.0f, 3.0f);
            g.setFont (letra (13.0f, true));
            g.drawText ((cents > 0 ? "+" : "") + juce::String (cents, 0) + " cents",
                        juce::Rectangle<float> (x - 50.0f, y - 64.0f, 100.0f, 18.0f), juce::Justification::centred);
        }
    }

    // Las 6 cuerdas de la afinación elegida
    {
        auto z = zonaCuerdas;
        const int w = z.getWidth() / 6;
        for (int i = 0; i < 6; ++i)
        {
            auto chip = z.removeFromLeft (w).reduced (5, 0).toFloat();
            const bool esta = cerca && cuerda.indice == i;
            g.setColour (esta ? (afinada ? colores::verde : colores::ambar) : colores::papel.brighter (0.3f));
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (colores::tinta);
            g.drawRoundedRectangle (chip, 5.0f, esta ? 2.5f : 1.5f);
            const int m = af.midi[(size_t) i];
            g.setFont (letra (12.0f));
            g.drawText (u8 (ordinal[i]), chip.removeFromTop (chip.getHeight() * 0.4f), juce::Justification::centredBottom);
            g.setFont (letra (17.0f, true));
            g.drawText (u8 (afinador::nombreNota (m)) + juce::String (afinador::octava (m)), chip, juce::Justification::centredTop);
        }
    }
}

void PanelAfinador::resized()
{
    auto r = getLocalBounds().reduced (16, 12).withTrimmedRight (5).withTrimmedBottom (5);
    r.removeFromTop (20);
    auto fila = r.removeFromTop (30);
    cerrar.setBounds (fila.removeFromRight (100));
    fila.removeFromRight (12);
    selector.setBounds (fila.removeFromLeft (300));
    fila.removeFromLeft (12);
    etiquetaLa.setBounds (fila.removeFromLeft (44));
    la.setBounds (fila.removeFromLeft (140));
    fila.removeFromLeft (12);
    silenciar.setBounds (fila);

    r.removeFromTop (6);
    zonaCuerdas = r.removeFromBottom (54);
    r.removeFromBottom (8);
    zonaNota = r.removeFromLeft (r.getWidth() * 42 / 100);
    zonaDial = r.reduced (24, 0).withSizeKeepingCentre (r.getWidth() - 48, 100);
}
