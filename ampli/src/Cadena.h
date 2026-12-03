#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

// La cadena del ampli, separada de JUCE-plugin para poder probarla sin tarjeta de sonido.
// Mono: entra la guitarra, sale la guitarra con el ampli.
//
//   puerta → filtro de entrada → previo (distorsión con sobremuestreo ×4)
//   → graves / medios / agudos → etapa de potencia → pantalla → volumen → limitador de seguridad

namespace ampli
{

enum class Canal { limpio = 0, crunch = 1, distorsion = 2 };

struct Ajustes
{
    float puertaDb   = -65.0f;   // umbral de la puerta (−80 = apagada)
    Canal canal      = Canal::crunch;
    float ganancia   = 5.0f;     // 0..10
    float graves     = 5.0f;     // 0..10 (5 = plano)
    float medios     = 5.0f;
    float agudos     = 5.0f;
    bool  pantalla   = true;
    float volumen    = 6.0f;     // 0..10

    bool operator== (const Ajustes& o) const
    {
        JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wfloat-equal")
        return puertaDb == o.puertaDb && canal == o.canal && ganancia == o.ganancia && graves == o.graves
            && medios == o.medios && agudos == o.agudos && pantalla == o.pantalla && volumen == o.volumen;
        JUCE_END_IGNORE_WARNINGS_GCC_LIKE
    }
    bool operator!= (const Ajustes& o) const { return ! (*this == o); }
};

class Cadena
{
public:
    void preparar (double fs, int maxBloque)
    {
        sampleRate = fs;
        sobremuestreo.initProcessing ((size_t) maxBloque);
        sobremuestreo.reset();

        const juce::dsp::ProcessSpec specOS { fs * 4.0, (juce::uint32) maxBloque * 4, 1 };
        entreEtapas.prepare (specOS);
        entreEtapas.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (fs * 4.0, 7500.0f, 0.6f);

        const juce::dsp::ProcessSpec spec { fs, (juce::uint32) maxBloque, 1 };
        for (auto* f : { &filtroEntrada, &graves, &medios, &agudos,
                         &panHP, &panCuerpo, &panCaja, &panBrillo, &panLP1, &panLP2 })
        {
            f->coefficients = juce::dsp::IIR::Coefficients<float>::makeAllPass (fs, 1000.0f);
            f->prepare (spec);
        }

        sobre = 0.0f; gananciaPuerta = 0.0f;
        volumenSuave.reset (fs, 0.03);
        driveSuave.reset (fs * 4.0, 0.05);
        aplicarAjustes (ajustes, true);
    }

    int latenciaMuestras() const { return (int) std::ceil (sobremuestreo.getLatencyInSamples()); }

    // Recalcula los filtros solo si algo ha cambiado (se llama una vez por bloque desde el hilo de audio).
    void aplicarAjustes (const Ajustes& a, bool forzar = false)
    {
        if (! forzar && a == ajustes) return;
        const bool cambiaCanal = forzar || a.canal != ajustes.canal;
        ajustes = a;
        const auto fs = (float) sampleRate;
        using C = juce::dsp::IIR::Coefficients<float>;

        if (cambiaCanal)
        {
            // Cuanto más distorsión, más se recortan los graves antes del previo: así no "embarra".
            const float corte[] = { 70.0f, 110.0f, 160.0f };
            *filtroEntrada.coefficients = *C::makeHighPass (fs, corte[(int) a.canal], 0.7f);
        }

        // Graves / medios / agudos: ±12 dB, ±10 dB, ±12 dB.
        auto db = [] (float v, float rango) { return (v - 5.0f) / 5.0f * rango; };
        *graves.coefficients = *C::makeLowShelf  (fs, 120.0f, 0.7f, juce::Decibels::decibelsToGain (db (a.graves, 12.0f)));
        *medios.coefficients = *C::makePeakFilter (fs, 750.0f, 0.8f, juce::Decibels::decibelsToGain (db (a.medios, 10.0f)));
        *agudos.coefficients = *C::makeHighShelf (fs, 3200.0f, 0.7f, juce::Decibels::decibelsToGain (db (a.agudos, 12.0f)));

        // Pantalla 1×12 inventada: corte de graves, cuerpo, un hueco en medios-graves, brillo y caída fuerte arriba.
        *panHP.coefficients     = *C::makeHighPass  (fs, 80.0f, 0.75f);
        *panCuerpo.coefficients = *C::makePeakFilter (fs, 115.0f, 1.2f, juce::Decibels::decibelsToGain (3.5f));
        *panCaja.coefficients   = *C::makePeakFilter (fs, 420.0f, 1.0f, juce::Decibels::decibelsToGain (-3.0f));
        *panBrillo.coefficients = *C::makePeakFilter (fs, 2400.0f, 1.1f, juce::Decibels::decibelsToGain (2.5f));
        *panLP1.coefficients    = *C::makeLowPass   (fs, 5200.0f, 0.7f);
        *panLP2.coefficients    = *C::makeLowPass   (fs, 6500.0f, 0.6f);

        // Ganancia del previo según el canal (en dB) y compensación para que los tres suenen parecido de fuerte.
        const float minimo[] = { 0.0f, 12.0f, 26.0f };
        const float rango[]  = { 18.0f, 24.0f, 24.0f };
        driveSuave.setTargetValue (juce::Decibels::decibelsToGain (minimo[(int) a.canal] + rango[(int) a.canal] * a.ganancia / 10.0f));

        // Volumen: 0 → silencio, 6 ≈ −6 dB, 10 = +6 dB.
        volumenSuave.setTargetValue (a.volumen <= 0.01f ? 0.0f
                                     : juce::Decibels::decibelsToGain (-36.0f + 42.0f * a.volumen / 10.0f));
        if (forzar) { volumenSuave.setCurrentAndTargetValue (volumenSuave.getTargetValue());
                      driveSuave.setCurrentAndTargetValue (driveSuave.getTargetValue()); }
    }

    // Procesa en el sitio un bloque mono.
    void procesar (float* x, int n)
    {
        // 1) Puerta de ruido y filtro de entrada
        const float umbral   = juce::Decibels::decibelsToGain (ajustes.puertaDb);
        const bool  conPuerta = ajustes.puertaDb > -79.5f;
        const float atqEnv = coef (0.001f), relEnv = coef (0.050f);
        const float abrir  = coef (0.002f), cerrar = coef (0.080f);

        for (int i = 0; i < n; ++i)
        {
            float s = x[i];
            const float a = std::abs (s);
            sobre = a > sobre ? atqEnv * sobre + (1.0f - atqEnv) * a
                              : relEnv * sobre + (1.0f - relEnv) * a;
            float objetivo = 1.0f;
            if (conPuerta)
            {
                // Histéresis: abre por encima del umbral, cierra un poco por debajo.
                if (puertaAbierta && sobre < umbral * 0.5f) puertaAbierta = false;
                else if (! puertaAbierta && sobre > umbral) puertaAbierta = true;
                objetivo = puertaAbierta ? 1.0f : 0.0f;
            }
            const float k = objetivo > gananciaPuerta ? abrir : cerrar;
            gananciaPuerta = k * gananciaPuerta + (1.0f - k) * objetivo;
            x[i] = filtroEntrada.processSample (s * gananciaPuerta);
        }

        // 2) Previo con sobremuestreo ×4 (evita el "ruido digital" de la distorsión)
        float* canales[] = { x };
        juce::dsp::AudioBlock<float> bloque (canales, 1, (size_t) n);
        auto arriba = sobremuestreo.processSamplesUp (bloque);
        float* y = arriba.getChannelPointer (0);
        const auto m = (int) arriba.getNumSamples();
        const auto canal = ajustes.canal;

        for (int i = 0; i < m; ++i)
        {
            const float g = driveSuave.getNextValue();
            float s = y[i] * g;
            switch (canal)
            {
                case Canal::limpio:     s = suave (s, 0.0f) * 0.9f; break;
                case Canal::crunch:     s = suave (s, 0.18f); break;
                case Canal::distorsion: s = suave (s, 0.25f);
                                        s = entreEtapas.processSample (s);
                                        s = suave (s * 3.0f, -0.1f); break;
            }
            y[i] = s;
        }
        sobremuestreo.processSamplesDown (bloque);

        // 3) Tono, potencia, pantalla, volumen y limitador
        const float compensa[] = { 3.1f, 0.8f, 0.4f };
        const float c = compensa[(int) canal];
        for (int i = 0; i < n; ++i)
        {
            float s = x[i] * c;
            s = agudos.processSample (medios.processSample (graves.processSample (s)));
            s = std::tanh (1.4f * s) / 1.4f;                    // etapa de potencia: empuja un poco al tocar fuerte
            if (ajustes.pantalla)
                s = panLP2.processSample (panLP1.processSample (panBrillo.processSample (
                    panCaja.processSample (panCuerpo.processSample (panHP.processSample (s)))))) * 1.4f;
            s *= volumenSuave.getNextValue();
            x[i] = limitar (s);
        }
    }

private:
    // Saturación asimétrica suave: tanh desplazada (b) y recentrada, con su pendiente normalizada a 1 en reposo.
    static float suave (float s, float b)
    {
        const float t = std::tanh (b);
        return (std::tanh (s + b) - t) / (1.0f - t * t);
    }

    // Limitador de seguridad para los oídos: deja pasar hasta ~0.8 y redondea por encima, nunca pasa de 0.95.
    static float limitar (float s)
    {
        const float a = std::abs (s);
        if (a <= 0.8f) return s;
        const float r = 0.8f + 0.15f * std::tanh ((a - 0.8f) / 0.15f);
        return std::copysign (r, s);
    }

    float coef (float segundos) const { return std::exp (-1.0f / (segundos * (float) sampleRate)); }

    double sampleRate = 48000.0;
    Ajustes ajustes;

    juce::dsp::Oversampling<float> sobremuestreo { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false };
    juce::dsp::IIR::Filter<float> entreEtapas;
    juce::dsp::IIR::Filter<float> filtroEntrada, graves, medios, agudos;
    juce::dsp::IIR::Filter<float> panHP, panCuerpo, panCaja, panBrillo, panLP1, panLP2;

    juce::SmoothedValue<float> volumenSuave, driveSuave;
    float sobre = 0.0f, gananciaPuerta = 0.0f;
    bool puertaAbierta = false;
};

} // namespace ampli
