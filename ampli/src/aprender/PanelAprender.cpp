#include "PanelAprender.h"
#include "Dibujo.h"
#include <BinaryData.h>
#include "../Sonidos.h"

namespace aprender
{
namespace
{
    juce::String u8 (const char* t) { return juce::String::fromUTF8 (t); }
    juce::Font letra (float tam, bool negrita = false) { return juce::Font (juce::FontOptions (tam, negrita ? juce::Font::bold : juce::Font::plain)); }
    juce::Font mono (float tam, bool negrita = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), tam, negrita ? juce::Font::bold : juce::Font::plain));
    }
    void texto (juce::Graphics& g, const juce::String& t, const juce::Font& f, juce::Rectangle<int> r, juce::Colour c)
    {
        juce::AttributedString a;
        a.append (t, f, c);
        a.setWordWrap (juce::AttributedString::byWord);
        a.draw (g, r.toFloat());
    }
    void tarjeta (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fondo = colores::papel)
    {
        auto f = r.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (f.translated (5, 5), 6.0f);
        g.setColour (fondo); g.fillRoundedRectangle (f, 6.0f);
        g.setColour (colores::tinta); g.drawRoundedRectangle (f, 6.0f, 2.0f);
    }
    void etiqueta (juce::Graphics& g, juce::Rectangle<int>& fila, const juce::String& t, bool ambar)
    {
        auto f = mono (12, true);
        const int w = juce::GlyphArrangement::getStringWidthInt (f, t) + 14;
        auto r = fila.removeFromLeft (w).reduced (0, 2).toFloat();
        fila.removeFromLeft (6);
        g.setColour (ambar ? colores::ambar : juce::Colour (0xfffffaf0)); g.fillRoundedRectangle (r, 3);
        g.setColour (colores::tinta); g.drawRoundedRectangle (r, 3, 1.5f);
        g.setFont (f); g.drawText (t, r, juce::Justification::centred);
    }

    /** Problemas y clases desde los JSON metidos en el programa (aprender/problemas/indice.json manda el orden). */
    void cargarDesdeBinario (Biblioteca& b)
    {
        auto recurso = [] (const juce::String& archivo) -> juce::String
        {
            for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
                if (juce::String (BinaryData::originalFilenames[i]) == archivo)
                {
                    int tam = 0;
                    if (auto* d = BinaryData::getNamedResource (BinaryData::namedResourceList[i], tam)) return juce::String::fromUTF8 (d, tam);
                }
            return {};
        };
        juce::StringArray textos;
        auto indice = juce::JSON::parse (recurso ("indice.json"));
        if (auto* a = indice["archivos"].getArray()) for (auto& x : *a) textos.add (recurso (x.toString()));
        b.cargar (textos, recurso ("clases.json"));
    }
}

// ======================= VistaProblema =======================

VistaProblema::VistaProblema (Procesador& pr, const Problema& prob, Opciones o) : proc (pr), p (prob), op (std::move (o))
{
    auto mostrar = [this] (juce::Button& b, std::function<void()> f) { addAndMakeVisible (b); b.onClick = std::move (f); };
    if (p.tipo == Tipo::oido || (p.tipo == Tipo::acorde && p.deOido))
        mostrar (escuchar, [this] { tocarNotas (p.tipo == Tipo::acorde ? p.midisAcorde() : p.midis, 0.55, p.tipo == Tipo::acorde); });
    if (p.tipo == Tipo::secuencia || p.tipo == Tipo::bend)
        mostrar (oir, [this] {
            if (p.tipo == Tipo::bend) tocarNotas ({ p.midis[0], p.midis[0] + p.semitonos }, 0.42, false);
            else tocarNotas (p.midis, 0.42, false);
        });
    tituloBase = p.titulo;
    if (op.ponerSonido && p.sonido.isNotEmpty()) op.ponerSonido (p.sonido);
    if (p.tipo == Tipo::secuencia)
    {
        botonMetro.setButtonText (juce::String::fromUTF8 ("Metrónomo ") + juce::String (p.bpm) + " bpm");
        mostrar (botonMetro, [this] {
            metronomo = ! metronomo;
            botonMetro.setToggleState (metronomo, juce::dontSendNotification);
            if (! metronomo) { proc.sinte.pararTodo(); return; }
            const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
            const int64_t t0 = proc.muestrasTotales() + (int64_t) (0.1 * fs);
            const double beat = 60.0 / p.bpm;
            for (int b = 0; b < 64; ++b) proc.sinte.programar (t0 + (int64_t) (b * beat * fs), b % 4 == 0 ? -1600 : -1100, b % 4 == 0 ? 0.45f : 0.3f);
        });
        botonMetro.setVisible (p.bpm > 0);
    }
    if (p.tipo == Tipo::ritmo) mostrar (empezarRitmoBoton, [this] { empezarRitmo(); });
    if (p.pista.isNotEmpty()) mostrar (pista, [this] { verPista = true; pista.setVisible (false); anchoMaquetado = -1; if (auto* c = getParentComponent()) c->resized(); resized(); repaint(); });
    for (auto* b : { &escuchar, &oir, &botonMetro, &empezarRitmoBoton }) b->setColour (juce::TextButton::buttonColourId, colores::ambar);
    addChildComponent (otraVez);
    addChildComponent (verSolucion);
    addChildComponent (siguiente);
    addChildComponent (masRapido);
    masRapido.setColour (juce::TextButton::buttonColourId, colores::verde);
    masRapido.onClick = [this] { subirVelocidad(); };
    otraVez.onClick = [this] { solucion = false; empezar(); pedirVer (true); };
    verSolucion.onClick = [this] { solucion = true; repaint(); };
    siguiente.setButtonText (op.textoSiguiente);
    siguiente.setColour (juce::TextButton::buttonColourId, colores::ambar);
    siguiente.onClick = [this] { if (op.alSiguiente) juce::MessageManager::callAsync ([f = op.alSiguiente] { f(); }); };
    empezar();
}

VistaProblema::~VistaProblema() { if (metronomo || ritmo.activo) proc.sinte.pararTodo(); }

double VistaProblema::ahora() const
{
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    return proc.muestrasTotales() / fs;
}

void VistaProblema::empezar()
{
    comp = std::make_unique<Comprobador> (p, proc.latenciaDispositivo.load());
    chips.clear();
    decidido = false; mostrado = {}; cambio = INT_MIN; semisBend = -1; acordePendiente = -1;
    ritmo.activo = false; ritmo.casilla = -1;
    otraVez.setVisible (false); verSolucion.setVisible (false); siguiente.setVisible (false); masRapido.setVisible (false);
    recordTexto = {};
    empezarRitmoBoton.setEnabled (true);
    anchoMaquetado = -1;
    if (auto* c = getParentComponent()) c->resized();
    resized();
    repaint();
}

void VistaProblema::tocarNotas (const std::vector<int>& midis, double paso, bool junto)
{
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const int64_t t0 = proc.muestrasTotales() + (int64_t) (0.05 * fs);
    for (size_t k = 0; k < midis.size(); ++k)
        proc.sinte.programar (t0 + (int64_t) ((junto ? k * 0.015 : k * paso) * fs), midis[k], junto ? 0.22f : 0.35f);
}

void VistaProblema::empezarRitmo()
{
    empezar();
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const double beat = 60.0 / p.bpm;
    const int64_t s0 = proc.muestrasTotales() + (int64_t) (0.3 * fs);
    const int total = 4 + p.compases * 4;
    for (int b = 0; b < total; ++b)
        proc.sinte.programar (s0 + (int64_t) std::lround (b * beat * fs), b % 4 == 0 ? -1600 : -1100, b < 4 ? 0.45f : 0.3f);
    ritmo.activo = true;
    ritmo.inicio = s0 / fs + 4 * beat;
    ritmo.corchea = beat / 2;
    ritmo.fin = ritmo.inicio + p.compases * 4 * beat;
    ritmo.esperados.clear();
    for (int m = 0; m < p.compases; ++m)
        for (int k = 0; k < p.patron.size(); ++k)
            if (p.patron[k] == "x") ritmo.esperados.push_back (ritmo.inicio + m * 4 * beat + k * ritmo.corchea);
    empezarRitmoBoton.setEnabled (false);
}

void VistaProblema::evento (const Evento& e)
{
    if (e.tipo == Evento::cuadro)
    {
        nivel = juce::jlimit (0.0, 1.0, (20.0 * std::log10 (e.c.rms + 1e-9) + 60.0) / 60.0);
        if (p.tipo == Tipo::bend && comp->bendActivo()) { const double s = comp->cuadro (e.c); if (s >= 0) semisBend = s; }
        if (comp->resultado().decidido && ! decidido) decidir (comp->resultado());
        return;
    }
    if (decidido) return;
    if (e.tipo == Evento::golpe)
    {
        if (p.tipo == Tipo::ritmo && ritmo.activo) comp->golpe (e.g);
        if (p.tipo == Tipo::acorde) acordePendiente = juce::Time::getMillisecondCounterHiRes() + 180.0;
        return;
    }
    if (p.tipo == Tipo::ritmo || p.tipo == Tipo::acorde) return;
    const auto& r = comp->nota (e.n);
    chips.push_back ({ nombreCompleto (e.n.midi), r.decidido && ! r.bien });
    if (r.decidido) decidir (r);
    repaint();
}

void VistaProblema::tick()
{
    if (acordePendiente > 0 && juce::Time::getMillisecondCounterHiRes() >= acordePendiente && ! decidido)
    {
        acordePendiente = -1;
        std::vector<float> trozo (8192);
        proc.copiarUltimas (trozo.data(), 8192);
        const auto a = reconocerAcorde (trozo.data(), 8192, proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0);
        chips.push_back ({ a.nombre(), false });
        decidir (comp->acorde (a));
    }
    if (ritmo.activo)
    {
        const double t = ahora();
        ritmo.casilla = t >= ritmo.inicio && t < ritmo.fin ? (int) ((t - ritmo.inicio) / ritmo.corchea) % 8 : -1;
        ritmo.compas = t >= ritmo.inicio ? std::min (p.compases, (int) ((t - ritmo.inicio) / (ritmo.corchea * 8)) + 1) : 0;
        if (t > ritmo.fin + 0.35)
        {
            ritmo.activo = false;
            empezarRitmoBoton.setEnabled (true);
            decidir (comp->cerrarRitmo (ritmo.esperados));
        }
    }
    repaint();
}

void VistaProblema::decidir (const Resultado& r)
{
    if (! r.decidido || decidido) return;
    decidido = true;
    mostrado = r;
    if (op.alResultado) cambio = op.alResultado (r.bien, primero);
    primero = false;
    if (r.bien) solucion = true;
    otraVez.setVisible (! r.bien);
    verSolucion.setVisible (! r.bien && p.tipo != Tipo::ritmo);
    siguiente.setVisible (op.alSiguiente && (r.bien || ! op.soloSiguienteSiBien));

    // Récord de tempo y reto de «más rápido» (frases, escalas, riffs y ritmo)
    const bool conTempo = (p.tipo == Tipo::secuencia && p.midis.size() > 1) || p.tipo == Tipo::ritmo;
    if (r.bien && conTempo)
    {
        const int tempo = p.tipo == Tipo::ritmo ? p.bpm : (int) std::floor (r.ppm);
        if (tempo > 0 && op.leerRecord && op.guardarRecord)
        {
            const int antes = op.leerRecord (p.id);
            if (tempo > antes) op.guardarRecord (p.id, tempo);
            recordTexto = juce::String::fromUTF8 ("Tempo: ") + juce::String (tempo) + juce::String::fromUTF8 (" bpm · tu récord: ") + juce::String (std::max (antes, tempo)) + " bpm"
                        + (tempo > antes && antes > 0 ? juce::String::fromUTF8 ("  ¡nuevo récord!") : juce::String());
        }
        objetivoRapido = p.tipo == Tipo::ritmo ? p.bpm + 10
                                               : std::max (60, std::max (p.bpmMinimo, ((int) std::floor (r.ppm) / 5) * 5) + 10);
        masRapido.setButtonText (juce::String::fromUTF8 ("Más rápido: ") + juce::String (objetivoRapido) + " bpm");
        masRapido.setVisible (true);
    }
    anchoMaquetado = -1;
    if (auto* c = getParentComponent()) c->resized();
    resized();
    repaint();
    pedirVer (false);
}

void VistaProblema::pedirVer (bool arriba)
{
    if (! op.alPedirVer) return;
    juce::Component::SafePointer<VistaProblema> seguro (this);
    juce::MessageManager::callAsync ([seguro, arriba]
    {
        if (seguro == nullptr) return;
        seguro->maquetar (seguro->getWidth());
        const auto zona = arriba ? seguro->getLocalBounds().withHeight (60)
                                 : seguro->getLocalBounds().withTop (seguro->decidido ? seguro->rResultado.getY() - 70 : seguro->rVivo.getY());
        seguro->op.alPedirVer (zona, arriba);
    });
}

void VistaProblema::subirVelocidad()
{
    nivelVelocidad++;
    if (p.tipo == Tipo::ritmo) p.bpm = objetivoRapido;
    else { p.bpmMinimo = objetivoRapido; p.bpm = objetivoRapido; }
    p.titulo = tituloBase + juce::String::fromUTF8 ("  ·  a ") + juce::String (objetivoRapido) + " bpm";
    if (p.tipo == Tipo::secuencia)
    {
        p.enunciado = juce::String::fromUTF8 ("Ahora más rápido: ") + juce::String (objetivoRapido)
                    + (p.notasPorTiempo == 2 ? juce::String::fromUTF8 (" bpm, dos notas por clic. ") : juce::String::fromUTF8 (" bpm, una nota por clic. "))
                    + juce::String::fromUTF8 ("Pon el metrónomo y toca la frase entera sin parar.");
        botonMetro.setButtonText (juce::String::fromUTF8 ("Metrónomo ") + juce::String (p.bpm) + " bpm");
        botonMetro.setVisible (true);
        if (metronomo) { metronomo = false; botonMetro.setToggleState (false, juce::dontSendNotification); proc.sinte.pararTodo(); }
    }
    primero = false;                 // las repeticiones no cuentan para los puntos
    solucion = false;
    empezar();
    pedirVer (true);
}

bool VistaProblema::pulsarSiguiente()
{
    if (siguiente.isVisible()) { siguiente.triggerClick(); return true; }
    return false;
}

// ---- Maquetación ----
void VistaProblema::maquetar (int ancho)
{
    if (ancho == anchoMaquetado) return;
    anchoMaquetado = ancho;
    auto r = juce::Rectangle<int> (0, 0, ancho, 10000).reduced (18, 14).withTrimmedRight (5);
    rCab = r.removeFromTop (20);
    rTitulo = r.removeFromTop (dibujo::altoTexto (p.titulo, letra (22, true), r.getWidth()) + 4);
    rEnunciado = r.removeFromTop (dibujo::altoTexto (p.enunciado, letra (16), r.getWidth()) + 8);
    int altoVisual = 0;
    switch (p.tipo)
    {
        case Tipo::nota: altoVisual = dibujo::tamMastil().getHeight(); break;
        case Tipo::secuencia: altoVisual = dibujo::tamTab (p.tab).getHeight(); break;
        case Tipo::bend: altoVisual = dibujo::tamTab (p.tab).getHeight() + 56; break;
        case Tipo::acorde: altoVisual = dibujo::tamAcorde ("Sol menor").getHeight(); break;
        case Tipo::oido: altoVisual = 26; break;
        case Tipo::ritmo: altoVisual = 74; break;
        case Tipo::desconocido: break;
    }
    rVisual = r.removeFromTop (altoVisual + 8);
    rBotones = r.removeFromTop (36);
    rPista = verPista ? r.removeFromTop (dibujo::altoTexto (p.pista, letra (15), r.getWidth() - 20) + 14) : juce::Rectangle<int>();
    r.removeFromTop (6);
    rVivo = r.removeFromTop (54);
    if (decidido)
    {
        auto alto = dibujo::altoTexto (mostrado.mensaje, letra (17, true), r.getWidth() - 90) + 16;
        if (mostrado.bien && p.explicacion.isNotEmpty()) alto += dibujo::altoTexto (p.explicacion, letra (15), r.getWidth() - 30) + 6;
        if (! mostrado.erroresRitmo.empty()) alto += 26;
        if (recordTexto.isNotEmpty()) alto += 22;
        rResultado = r.removeFromTop (alto + 44);
        rBotonesResultado = rResultado.removeFromBottom (40).reduced (12, 4);
    }
    else rResultado = rBotonesResultado = {};
}

int VistaProblema::altoNecesario (int ancho)
{
    maquetar (ancho);
    return (decidido ? rResultado.getBottom() : rVivo.getBottom()) + 22;
}

void VistaProblema::resized()
{
    maquetar (getWidth());
    auto fila = rBotones.withTrimmedTop (4);
    for (auto* b : { &escuchar, &oir, &botonMetro, &empezarRitmoBoton, &pista })
        if (b->isVisible())
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (letra (15, true), b->getButtonText()) + 34;
            b->setBounds (fila.removeFromLeft (w)); fila.removeFromLeft (10);
        }
    auto fr = rBotonesResultado;
    for (auto* b : { &otraVez, &verSolucion, &masRapido, &siguiente })
        if (b->isVisible())
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (letra (15, true), b->getButtonText()) + 34;
            b->setBounds (fr.removeFromLeft (w)); fr.removeFromLeft (10);
        }
}

void VistaProblema::paint (juce::Graphics& g)
{
    tarjeta (g, getLocalBounds().reduced (2).withTrimmedRight (5).withTrimmedBottom (5));
    auto cab = rCab;
    etiqueta (g, cab, nombreTema (p.tema), true);
    etiqueta (g, cab, "nivel " + juce::String (p.dificultad), false);
    if (p.sonido.isNotEmpty()) etiqueta (g, cab, "Ampli: " + p.sonido, false);
    texto (g, p.titulo, letra (22, true), rTitulo, colores::tinta);
    texto (g, p.enunciado, letra (16), rEnunciado, colores::tinta);

    auto v = rVisual.getTopLeft();
    const auto marron = juce::Colour (0xff5a4e40);
    switch (p.tipo)
    {
        case Tipo::nota:
        {
            std::vector<dibujo::Marca> marcas;
            if (solucion && p.traste >= 0) marcas.push_back ({ p.cuerda, p.traste, nombreCompleto (p.midis[0]) });
            dibujo::mastil (g, v, p.cuerda, marcas);
            break;
        }
        case Tipo::secuencia: dibujo::tab (g, v, p.tab); break;
        case Tipo::bend:
        {
            dibujo::tab (g, v, p.tab);
            auto m = juce::Rectangle<int> (v.x, v.y + dibujo::tamTab (p.tab).getHeight() + 22, std::min (560, rVisual.getWidth()), 24);
            g.setFont (mono (12)); g.setColour (marron);
            const char* marcas[] { "0", "½ tono", "1 tono", "1½" };
            for (int k = 0; k < 4; ++k)
                g.drawText (u8 (marcas[k]), juce::Rectangle<int> (m.getX() + m.getWidth() * k / 3 - 30, m.getY() - 18, 60, 14),
                            k == 0 ? juce::Justification::centredLeft : k == 3 ? juce::Justification::centredRight : juce::Justification::centred);
            g.setColour (juce::Colour (0xfffffaf0)); g.fillRoundedRectangle (m.toFloat(), 4);
            const float xo = (float) m.getX() + m.getWidth() * p.semitonos / 3.0f;
            g.setColour (juce::Colour (0xffbfe3b0)); g.fillRect (xo - 9, (float) m.getY(), 18.0f, (float) m.getHeight());
            g.setColour (colores::tinta); g.drawRoundedRectangle (m.toFloat(), 4, 2);
            if (semisBend >= 0)
            {
                const float xa = (float) m.getX() + m.getWidth() * (float) juce::jlimit (0.0, 3.0, semisBend) / 3.0f;
                g.setColour (colores::rojo); g.fillRect (xa - 2, (float) m.getY() - 6, 4.0f, (float) m.getHeight() + 12);
            }
            break;
        }
        case Tipo::acorde:
            if (! p.deOido || solucion)
                dibujo::acorde (g, v, nombreNota (p.raiz) + (p.menor ? " menor" : ""), p.trastes, p.cejilla);
            else { g.setColour (marron); g.setFont (letra (15).italicised()); g.drawText (u8 ("Pulsa «Escuchar» para oír el acorde."), rVisual, juce::Justification::topLeft); }
            break;
        case Tipo::oido:
        {
            juce::String t = solucion ? "Eran: " : u8 ("Pulsa «Escuchar» las veces que quieras.");
            if (solucion) for (size_t k = 0; k < p.midis.size(); ++k) t << (k ? juce::String::fromUTF8 (" – ") : juce::String()) << nombreCompleto (p.midis[k]);
            g.setColour (solucion ? colores::tinta : marron); g.setFont (solucion ? mono (17, true) : letra (15).italicised());
            g.drawText (t, rVisual, juce::Justification::topLeft);
            break;
        }
        case Tipo::ritmo:
        {
            const char* silabas[] { "1", "y", "2", "y", "3", "y", "4", "y" };
            for (int k = 0; k < 8 && k < p.patron.size(); ++k)
            {
                auto c = juce::Rectangle<int> (v.x + k * 58, v.y, 52, 50).toFloat();
                g.setColour (ritmo.casilla == k ? colores::ambar : juce::Colour (0xfffffaf0)); g.fillRoundedRectangle (c, 5);
                g.setColour (colores::tinta); g.drawRoundedRectangle (c, 5, 2);
                const bool toca = p.patron[k] == "x";
                g.setColour (toca ? colores::tinta : juce::Colour (0xffb5a891)); g.setFont (letra (22, true));
                g.drawText (toca ? u8 ("●") : u8 ("·"), c.withTrimmedBottom (18), juce::Justification::centred);
                g.setColour (colores::tinta); g.setFont (mono (12));
                g.drawText (silabas[k], c.withTrimmedTop (30), juce::Justification::centred);
            }
            g.setColour (marron); g.setFont (letra (14).italicised());
            g.drawText (juce::String (p.bpm) + " bpm · " + juce::String (p.compases) + juce::String::fromUTF8 (" compases · 4 clics de entrada"),
                        juce::Rectangle<int> (v.x, v.y + 54, 400, 18), juce::Justification::centredLeft);
            break;
        }
        case Tipo::desconocido: break;
    }

    if (verPista && ! rPista.isEmpty())
    {
        auto r = rPista.reduced (0, 3);
        g.setColour (juce::Colour (0xfffff1c9)); g.fillRect (r);
        g.setColour (colores::ambar); g.fillRect (r.removeFromLeft (4));
        texto (g, p.pista, letra (15), r.reduced (8, 4), colores::tinta);
    }

    // En vivo: nivel, estado y notas oídas
    auto vv = rVivo;
    g.setColour (juce::Colour (0xffb5a891));
    for (int x = vv.getX(); x < vv.getRight(); x += 8) g.drawLine ((float) x, (float) vv.getY(), (float) x + 4, (float) vv.getY(), 1.5f);
    vv.removeFromTop (8);
    auto filaNivel = vv.removeFromTop (18);
    auto barra = filaNivel.removeFromLeft (120).reduced (0, 3).toFloat();
    g.setColour (colores::fondo); g.fillRoundedRectangle (barra, 3);
    g.setColour (nivel > 0.9 ? colores::rojo : nivel > 0.7 ? colores::ambar : colores::verde);
    g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * (float) nivel), 3);
    g.setColour (colores::tinta); g.drawRoundedRectangle (barra, 3, 1.5f);
    juce::String estado;
    if (! decidido)
    {
        if (p.tipo == Tipo::ritmo) estado = ritmo.activo ? (ritmo.compas == 0 ? juce::String ("Entrada: 1, 2, 3, 4…") : juce::String::fromUTF8 ("Compás ") + juce::String (ritmo.compas) + " de " + juce::String (p.compases))
                                                         : u8 ("Pulsa «Empezar» cuando estés listo.");
        else estado = u8 ("Escuchando… toca cuando quieras.");
    }
    g.setColour (marron); g.setFont (mono (13));
    g.drawText (estado, filaNivel.withTrimmedLeft (12), juce::Justification::centredLeft);
    auto filaChips = vv.removeFromTop (26).withTrimmedTop (2);
    for (auto& c : chips)
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (mono (14, true), c.texto) + 20;
        if (w > filaChips.getWidth()) break;
        auto rc = filaChips.removeFromLeft (w).toFloat(); filaChips.removeFromLeft (6);
        g.setColour (c.mal ? juce::Colour (0xfff6c9bf) : juce::Colour (0xffd9efcf)); g.fillRoundedRectangle (rc, 11);
        g.setColour (colores::tinta); g.drawRoundedRectangle (rc, 11, 1.5f);
        g.setFont (mono (14, true)); g.drawText (c.texto, rc, juce::Justification::centred);
    }

    if (decidido)
    {
        auto r = rResultado.withBottom (rBotonesResultado.getBottom() + 4);
        g.setColour (mostrado.bien ? juce::Colour (0xffd9efcf) : juce::Colour (0xfff6d5cc)); g.fillRoundedRectangle (r.toFloat(), 6);
        g.setColour (colores::tinta); g.drawRoundedRectangle (r.toFloat(), 6, 2);
        auto in = r.reduced (12, 10);
        const auto msg = (mostrado.bien ? u8 ("✔ ") : u8 ("✘ ")) + mostrado.mensaje;
        auto filaMsg = in.removeFromTop (dibujo::altoTexto (msg, letra (17, true), in.getWidth() - 90) + 4);
        if (cambio != INT_MIN)
        {
            auto rc = filaMsg.removeFromRight (64).withSizeKeepingCentre (56, 22).toFloat();
            g.setColour (cambio >= 0 ? colores::verde : juce::Colour (0xfff19a88)); g.fillRoundedRectangle (rc, 11);
            g.setColour (colores::tinta); g.drawRoundedRectangle (rc, 11, 1.5f);
            g.setFont (mono (14, true)); g.drawText ((cambio >= 0 ? "+" : "") + juce::String (cambio), rc, juce::Justification::centred);
        }
        texto (g, msg, letra (17, true), filaMsg, colores::tinta);
        if (! mostrado.erroresRitmo.empty())
        {
            auto fila = in.removeFromTop (26);
            int x = fila.getX() + 14;
            for (auto& e : mostrado.erroresRitmo)
            {
                const float dx = e ? (float) juce::jlimit (-1.0, 1.0, *e / 0.12) * 14.0f : 0.0f;
                auto pt = juce::Rectangle<float> ((float) x - 7 + dx, (float) fila.getCentreY() - 7, 14, 14);
                if (e) { g.setColour (std::abs (*e) <= 0.04 ? colores::verde : colores::ambar); g.fillEllipse (pt); }
                g.setColour (colores::tinta); g.drawEllipse (pt, 1.5f);
                x += 26;
            }
        }
        if (recordTexto.isNotEmpty())
        {
            g.setColour (colores::tinta); g.setFont (mono (14, true));
            g.drawText (recordTexto, in.removeFromTop (22), juce::Justification::centredLeft);
        }
        if (mostrado.bien && p.explicacion.isNotEmpty())
            texto (g, p.explicacion, letra (15), in.removeFromTop (dibujo::altoTexto (p.explicacion, letra (15), in.getWidth()) + 4), colores::tinta);
    }
}

// ======================= Clases =======================

class VistaClases : public juce::Component
{
public:
    VistaClases (PanelAprender& pa, const juce::String& idClase) : panel (pa)
    {
        if (idClase.isEmpty())
        {
            for (auto& c : panel.biblioteca.clases)
            {
                auto* b = botones.add (new juce::TextButton());
                const bool hecha = panel.progreso.clasesHechas.count (c.id) > 0, abierta = panel.biblioteca.claseAbierta (c, panel.progreso);
                b->setButtonText (juce::String (c.orden) + ". " + c.titulo + (hecha ? juce::String::fromUTF8 ("  ✔") : abierta ? juce::String() : juce::String::fromUTF8 ("  (bloqueada)")));
                b->setEnabled (abierta);
                if (hecha) b->setColour (juce::TextButton::buttonColourId, juce::Colour (0xffd9efcf));
                const auto id = c.id;
                b->onClick = [this, id] { juce::MessageManager::callAsync ([p = &panel, id] { p->abrirClase (id); }); };
                b->getProperties().set ("tema", c.tema);
                addAndMakeVisible (b);
            }
            return;
        }
        for (auto& c : panel.biblioteca.clases) if (c.id == idClase) clase = &c;
        if (clase == nullptr) return;
        volver.onClick = [this] { juce::MessageManager::callAsync ([p = &panel] { p->mostrarClases(); }); };
        addAndMakeVisible (volver);
        siguienteProblema();
    }

    int altoNecesario (int ancho)
    {
        ancho -= 10;
        if (clase == nullptr)
        {
            int y = 0;
            for (auto& t : temas())
            {
                bool hay = false;
                for (auto* b : botones) if (b->getProperties()["tema"].toString() == t.id) hay = true;
                if (! hay) continue;
                y += 34;
                int x = 0, fila = 0;
                for (auto* b : botones)
                    if (b->getProperties()["tema"].toString() == t.id)
                    {
                        const int w = std::min (ancho, juce::GlyphArrangement::getStringWidthInt (letra (15, true), b->getButtonText()) + 40);
                        if (x + w > ancho) { x = 0; fila += 44; }
                        x += w + 10;
                    }
                y += fila + 50;
            }
            return y + 10;
        }
        return altoCabecera (ancho) + (problema ? problema->altoNecesario (ancho) : 160) + 30;
    }

    int altoCabecera (int ancho)
    {
        int h = 14 + 34 + 22 + 34;
        for (auto& t : clase->texto) h += dibujo::altoTexto (t, letra (16), ancho - 40) + 10;
        if (! clase->acordes.empty()) h += dibujo::tamAcorde ("Si menor").getHeight() + 12;
        for (auto& t : clase->tabs) h += 20 + dibujo::tamTab (t.lineas).getHeight() + 8;
        return h + 24;
    }

    void resized() override
    {
        const int ancho = getWidth() - 10;
        if (clase == nullptr)
        {
            int y = 0;
            for (auto& t : temas())
            {
                bool hay = false;
                for (auto* b : botones) if (b->getProperties()["tema"].toString() == t.id) hay = true;
                if (! hay) continue;
                y += 34;
                int x = 0;
                for (auto* b : botones)
                    if (b->getProperties()["tema"].toString() == t.id)
                    {
                        const int w = std::min (ancho, juce::GlyphArrangement::getStringWidthInt (letra (15, true), b->getButtonText()) + 40);
                        if (x + w > ancho) { x = 0; y += 44; }
                        b->setBounds (x, y, w, 36);
                        x += w + 10;
                    }
                y += 50;
            }
            return;
        }
        volver.setBounds (18, 14, 110, 30);
        if (problema) problema->setBounds (0, altoCabecera (ancho), getWidth(), problema->altoNecesario (getWidth()));
    }

    void paint (juce::Graphics& g) override
    {
        if (clase == nullptr)
        {
            int y = 0;
            for (auto& t : temas())
            {
                int hechas = 0, total = 0;
                for (auto& c : panel.biblioteca.clases) if (c.tema == t.id) { ++total; hechas += (int) panel.progreso.clasesHechas.count (c.id); }
                if (! total) continue;
                g.setColour (colores::papel); g.setFont (letra (18, true));
                g.drawText (u8 (t.nombre) + "  " + juce::String (hechas) + "/" + juce::String (total), 0, y + 4, getWidth(), 24, juce::Justification::centredLeft);
                int abajo = y + 34;
                for (auto* b : botones) if (b->getProperties()["tema"].toString() == t.id) abajo = std::max (abajo, b->getBottom());
                y = abajo + 14;
            }
            return;
        }
        const int ancho = getWidth() - 10;
        auto r = juce::Rectangle<int> (0, 0, getWidth(), altoCabecera (ancho) - 18);
        tarjeta (g, r.reduced (2).withTrimmedRight (5).withTrimmedBottom (5));
        auto in = r.reduced (20, 14).withTrimmedTop (36);
        g.setColour (juce::Colour (0xff5a4e40)); g.setFont (mono (12, true));
        g.drawText (nombreTema (clase->tema).toUpperCase() + " · CLASE " + juce::String (clase->orden), in.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (colores::tinta); g.setFont (letra (24, true));
        g.drawText (clase->titulo, in.removeFromTop (34), juce::Justification::centredLeft);
        for (auto& t : clase->texto)
        {
            const int h = dibujo::altoTexto (t, letra (16), in.getWidth());
            texto (g, t, letra (16), in.removeFromTop (h), colores::tinta);
            in.removeFromTop (10);
        }
        if (! clase->acordes.empty())
        {
            int x = in.getX();
            for (auto& a : clase->acordes) { dibujo::acorde (g, { x, in.getY() }, a.nombre, a.trastes, a.cejilla); x += dibujo::tamAcorde (a.nombre).getWidth() + 8; }
            in.removeFromTop (dibujo::tamAcorde ("Si menor").getHeight() + 12);
        }
        for (auto& t : clase->tabs)
        {
            g.setColour (juce::Colour (0xff5a4e40)); g.setFont (mono (13, true));
            g.drawText (t.titulo, in.removeFromTop (20), juce::Justification::centredLeft);
            dibujo::tab (g, in.getTopLeft(), t.lineas);
            in.removeFromTop (dibujo::tamTab (t.lineas).getHeight() + 8);
        }
        g.setColour (colores::ambar); g.setFont (mono (14, true));
        const juce::String avance = indice < clase->problemas.size() ? "Problema " + juce::String (indice + 1) + " de " + juce::String (clase->problemas.size())
                                                                     : juce::String::fromUTF8 ("✔ ¡Clase completada!");
        g.drawText (avance, 0, r.getBottom() - 2, getWidth(), 18, juce::Justification::centredLeft);
    }

    VistaProblema* problemaVisible() { return problema.get(); }

private:
    void siguienteProblema()
    {
        if (problema) { removeChildComponent (problema.get()); problema.reset(); }
        panel.problemaActual = nullptr;
        if (indice >= clase->problemas.size())
        {
            panel.progreso.clasesHechas.insert (clase->id);
            panel.progreso.guardar();
            fin.setButtonText ("Volver a las clases");
            fin.onClick = [this] { juce::MessageManager::callAsync ([p = &panel] { p->mostrarClases(); }); };
            addAndMakeVisible (fin);
            fin.setBounds (18, altoCabecera (getWidth() - 10), 200, 36);
            if (auto* pa = getParentComponent()) pa->resized();
            repaint();
            return;
        }
        auto prob = panel.biblioteca.buscar (clase->problemas[indice]);
        if (! prob) { ++indice; siguienteProblema(); return; }
        auto op = panel.opcionesComunes();
        op.soloSiguienteSiBien = true;
        op.textoSiguiente = indice + 1 < clase->problemas.size() ? juce::String ("Siguiente problema") : juce::String ("Terminar la clase");
        op.alResultado = [this, pr = *prob] (bool bien, bool primero) { if (! primero) return INT_MIN; const int c = panel.progreso.puntuar (pr, bien); panel.actualizarMarcador(); return c; };
        op.alSiguiente = [this] { ++indice; siguienteProblema(); if (auto* pa = getParentComponent()) pa->resized(); resized(); };
        problema = std::make_unique<VistaProblema> (panel.proc, *prob, op);
        addAndMakeVisible (*problema);
        panel.problemaActual = problema.get();
        resized();
    }

    PanelAprender& panel;
    const Clase* clase = nullptr;
    juce::OwnedArray<juce::TextButton> botones;
    juce::TextButton volver { juce::String::fromUTF8 ("← Clases") }, fin;
    std::unique_ptr<VistaProblema> problema;
    int indice = 0;
};

// ======================= Panel =======================

/** Contenedor desplazable: ajusta su alto a lo que pida la vista de dentro. */
class Envoltorio : public juce::Component
{
public:
    explicit Envoltorio (std::unique_ptr<juce::Component> c) : dentro (std::move (c)) { addAndMakeVisible (*dentro); }
    int altoPara (int ancho)
    {
        if (auto* v = dynamic_cast<VistaProblema*> (dentro.get())) return v->altoNecesario (ancho) + extraArriba;
        if (auto* v = dynamic_cast<VistaClases*> (dentro.get())) return v->altoNecesario (ancho) + extraArriba;
        return 400;
    }
    void resized() override
    {
        const int h = altoPara (getWidth());
        if (getHeight() != h) { setSize (getWidth(), h); return; }
        dentro->setBounds (0, extraArriba, getWidth(), h - extraArriba);
    }
    juce::Component* vista() { return dentro.get(); }
    int extraArriba = 0;
private:
    std::unique_ptr<juce::Component> dentro;
};

PanelAprender::PanelAprender (Procesador& p)
    : proc (p),
      hilo ([&p] { return p.muestrasTotales(); }, [&p] (int64_t desde, float* d, int n) { p.leerDesde (desde, d, n); })
{
    cargarDesdeBinario (biblioteca);
    progreso.cargar();

    for (auto* b : { &botonProblemas, &botonClases })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (2001);
        addAndMakeVisible (*b);
    }
    botonProblemas.onClick = [this] { if (botonProblemas.getToggleState()) mostrarProblemas(); };
    botonClases.onClick = [this] { if (botonClases.getToggleState()) mostrarClases(); };
    botonCerrar.onClick = [this] { if (alCerrar) alCerrar(); };
    botonPantalla.onClick = [this] { if (alPantallaCompleta) alPantallaCompleta(); };
    addAndMakeVisible (botonPantalla);
    botonContrarreloj.onClick = [this] { empezarContrarreloj(); };
    addAndMakeVisible (botonCerrar);
    addAndMakeVisible (botonContrarreloj);

    tema.addItem ("Todos los temas", 1);
    int i = 2;
    for (auto& t : temas()) tema.addItem (u8 (t.nombre), i++);
    tema.setSelectedId (1, juce::dontSendNotification);
    tema.onChange = [this]
    {
        const int k = tema.getSelectedId() - 2;
        temaElegido = k >= 0 ? juce::String (temas()[(size_t) k].id) : juce::String ("todos");
        mostrarProblemas();
    };
    addAndMakeVisible (tema);

    for (auto* l : { &marcador, &reloj })
    {
        l->setFont (mono (14, true));
        l->setColour (juce::Label::textColourId, colores::papel);
        addAndMakeVisible (*l);
    }
    reloj.setColour (juce::Label::textColourId, colores::ambar);

    vista.setScrollBarsShown (true, false);
    addAndMakeVisible (vista);
    setWantsKeyboardFocus (true);
    botonProblemas.setToggleState (true, juce::dontSendNotification);
    mostrarProblemas();
    actualizarMarcador();
}

PanelAprender::~PanelAprender()
{
    stopTimer();
    hilo.stopThread (500);
    problemaActual = nullptr;
    vista.setViewedComponent (nullptr, false);
}

void PanelAprender::visibilityChanged()
{
    if (isVisible())
    {
        hilo.empezar (proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0);
        startTimerHz (60);
        grabKeyboardFocus();
    }
    else
    {
        stopTimer(); hilo.stopThread (500); proc.sinte.pararTodo();
        // Al salir de Aprender vuelve el sonido que tenías antes de que los problemas lo cambiaran
        if (sonidoCambiado) { proc.ponerAjustes (ajustesPrevios); sonidoCambiado = false; }
    }
}

void PanelAprender::actualizarMarcador()
{
    marcador.setText ("Puntos " + juce::String (progreso.global()) + "   Racha " + juce::String (progreso.racha), juce::dontSendNotification);
    for (int i = 0; i < (int) temas().size(); ++i)
        tema.changeItemText (i + 2, u8 (temas()[(size_t) i].nombre) + "  (" + juce::String (progreso.puntos[temas()[(size_t) i].id]) + ")");
}

void PanelAprender::ponerContenido (std::unique_ptr<juce::Component> c)
{
    problemaActual = nullptr;
    vista.setViewedComponent (nullptr, false);
    contenido = std::make_unique<Envoltorio> (std::move (c));
    vista.setViewedComponent (contenido.get(), false);
    ajustarContenido();
    vista.setViewPosition (0, 0);
}

void PanelAprender::ajustarContenido()
{
    if (! contenido) return;
    const int ancho = vista.getWidth() - vista.getScrollBarThickness() - 2;
    auto* env = static_cast<Envoltorio*> (contenido.get());
    contenido->setSize (ancho, env->altoPara (ancho));
    contenido->resized();
}

void PanelAprender::mostrarProblemas()
{
    enClases = false;
    botonProblemas.setToggleState (true, juce::dontSendNotification);
    tema.setVisible (true); botonContrarreloj.setVisible (true);
    siguienteProblema();
}

void PanelAprender::siguienteProblema()
{
    auto p = biblioteca.elegirSiguiente (progreso, temaElegido);
    auto op = opcionesComunes();
    op.alResultado = [this, p] (bool bien, bool primero)
    {
        if (finContrarreloj > 0 && bien) ++aciertosContrarreloj;
        if (! primero) return INT_MIN;
        const int c = progreso.puntuar (p, bien);
        actualizarMarcador();
        return c;
    };
    op.alSiguiente = [this] { siguienteProblema(); };
    auto v = std::make_unique<VistaProblema> (proc, p, op);
    auto* raw = v.get();
    ponerContenido (std::move (v));
    problemaActual = raw;
}

VistaProblema::Opciones PanelAprender::opcionesComunes()
{
    VistaProblema::Opciones op;
    op.ponerSonido = [this] (const juce::String& s) { ponerSonido (s); };
    op.leerRecord = [this] (const juce::String& id) { auto it = progreso.records.find (id); return it == progreso.records.end() ? 0 : it->second; };
    op.guardarRecord = [this] (const juce::String& id, int bpm) { progreso.records[id] = bpm; progreso.guardar(); };
    op.alPedirVer = [this] (juce::Rectangle<int> zona, bool arriba) { verEnVista (problemaActual, zona, arriba); };
    return op;
}

void PanelAprender::ponerSonido (const juce::String& nombre)
{
    const auto estilo = nombre.upToFirstOccurrenceOf (" / ", false, false).trim();
    const auto sonido = nombre.fromFirstOccurrenceOf (" / ", false, false).trim();
    for (auto& f : sonidos::deFabrica (estilo))
        if (f.nombre == sonido)
        {
            if (! sonidoCambiado) { ajustesPrevios = proc.leerAjustes(); sonidoCambiado = true; }
            proc.ponerAjustes (f.ajustes);
            return;
        }
}

void PanelAprender::verEnVista (juce::Component* origen, juce::Rectangle<int> zona, bool arriba)
{
    if (origen == nullptr || contenido == nullptr) return;
    ajustarContenido();
    const auto r = contenido->getLocalArea (origen, zona);
    const int alto = vista.getViewHeight();
    int y = vista.getViewPositionY();
    if (arriba) y = r.getY() - 10;
    else if (r.getBottom() > y + alto) y = std::min (r.getY(), r.getBottom() - alto + 12);
    vista.setViewPosition (0, std::max (0, y));
}

bool PanelAprender::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::returnKey && problemaActual != nullptr) return problemaActual->pulsarSiguiente();
    return false;
}

void PanelAprender::mostrarClases()
{
    enClases = true;
    finContrarreloj = 0; reloj.setText ({}, juce::dontSendNotification);
    botonClases.setToggleState (true, juce::dontSendNotification);
    tema.setVisible (false); botonContrarreloj.setVisible (false);
    ponerContenido (std::make_unique<VistaClases> (*this, juce::String()));
}

void PanelAprender::abrirClase (const juce::String& id)
{
    ponerContenido (std::make_unique<VistaClases> (*this, id));
    if (auto* env = static_cast<Envoltorio*> (contenido.get()))
        if (auto* vc = dynamic_cast<VistaClases*> (env->vista())) problemaActual = vc->problemaVisible();
}

void PanelAprender::empezarContrarreloj()
{
    finContrarreloj = juce::Time::getMillisecondCounterHiRes() + 180000.0;
    aciertosContrarreloj = 0;
    siguienteProblema();
}

void PanelAprender::timerCallback()
{
    for (auto& e : hilo.recoger()) if (problemaActual) problemaActual->evento (e);
    if (problemaActual) problemaActual->tick();
    ajustarContenido();
    if (finContrarreloj > 0)
    {
        const double resta = (finContrarreloj - juce::Time::getMillisecondCounterHiRes()) / 1000.0;
        if (resta <= 0)
        {
            finContrarreloj = 0;
            const bool record = aciertosContrarreloj > progreso.contrarreloj;
            if (record) { progreso.contrarreloj = aciertosContrarreloj; progreso.guardar(); }
            reloj.setText (juce::String::fromUTF8 ("¡Tiempo! ") + juce::String (aciertosContrarreloj) + " resueltos" + (record ? juce::String::fromUTF8 (" · ¡récord!") : juce::String()),
                           juce::dontSendNotification);
        }
        else
        {
            const int s = (int) std::ceil (resta);
            reloj.setText (juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2) + "  " + juce::String (aciertosContrarreloj)
                           + juce::String::fromUTF8 (" resueltos · récord ") + juce::String (progreso.contrarreloj), juce::dontSendNotification);
        }
    }
}

void PanelAprender::paint (juce::Graphics& g)
{
    g.fillAll (colores::fondo);
    g.setColour (colores::madera);
    for (int x = 0; x < getWidth(); x += 11) g.fillRect (x, 0, 3, getHeight());
}

void PanelAprender::resized()
{
    auto r = getLocalBounds().reduced (20, 8);
    auto barra = r.removeFromTop (34);
    botonProblemas.setBounds (barra.removeFromLeft (110)); barra.removeFromLeft (8);
    botonClases.setBounds (barra.removeFromLeft (90)); barra.removeFromLeft (16);
    botonCerrar.setBounds (barra.removeFromRight (90)); barra.removeFromRight (10);
    botonPantalla.setBounds (barra.removeFromRight (getWidth() > 1100 ? 160 : 44)); barra.removeFromRight (10);
    botonPantalla.setButtonText (getWidth() > 1100 ? juce::String ("Pantalla completa") : juce::String::fromUTF8 ("[ ]"));
    botonPantalla.setTooltip ("Pantalla completa (F11)");
    if (tema.isVisible()) { tema.setBounds (barra.removeFromLeft (230)); barra.removeFromLeft (10); }
    if (botonContrarreloj.isVisible()) { botonContrarreloj.setBounds (barra.removeFromLeft (170)); barra.removeFromLeft (10); }
    marcador.setBounds (barra);
    reloj.setBounds (r.removeFromTop (22));
    vista.setBounds (r);
    ajustarContenido();
}

} // namespace aprender
