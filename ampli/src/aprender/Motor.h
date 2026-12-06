#pragma once
// Piezas de los problemas que viven junto al audio:
//  - Sinte: guitarra sintética (Karplus-Strong) y clics de metrónomo, mezclados en la salida sin retraso.
//  - HiloEscucha: lee la entrada de la guitarra que guarda el procesador y la analiza en segundo plano.
#include "Analisis.h"
#include <deque>
#include <mutex>

namespace aprender
{

class Sinte
{
public:
    void preparar (double fsIn) { fs = fsIn; voces.clear(); voces.reserve (32); }

    /** Programa una nota (MIDI) o un clic (midi = -frecuencia) en la muestra absoluta `cuando`. Hilo de la interfaz. */
    void programar (int64_t cuando, int midi, float vol = 0.35f)
    {
        auto v = crearVoz ({ cuando, midi, vol });          // la memoria se reserva aquí, no en el hilo de audio
        std::lock_guard<std::mutex> g (cerrojo);
        pendientes.push_back (std::move (v));
    }
    void pararTodo() { std::lock_guard<std::mutex> g (cerrojo); pendientes.clear(); borrar = true; }

    /** Hilo de audio: suma al buffer las voces que suenan. `inicio` = muestra absoluta de la primera muestra del bloque. */
    void render (juce::AudioBuffer<float>& buffer, int64_t inicio)
    {
        {
            std::unique_lock<std::mutex> g (cerrojo, std::try_to_lock);
            if (g.owns_lock())
            {
                if (borrar) { voces.clear(); borrar = false; }
                for (auto& p : pendientes) if (voces.size() < 32) voces.push_back (std::move (p));
                pendientes.clear();
            }
        }
        const int n = buffer.getNumSamples();
        for (auto& v : voces)
        {
            for (int i = 0; i < n; ++i)
            {
                const int64_t s = inicio + i;
                if (s < v.cuando) continue;
                const float x = v.siguiente();
                for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.addSample (c, i, x);
            }
        }
        voces.erase (std::remove_if (voces.begin(), voces.end(), [] (const Voz& v) { return v.restantes <= 0; }), voces.end());
    }

private:
    struct Pendiente { int64_t cuando; int midi; float vol; };
    struct Voz
    {
        int64_t cuando = 0;
        int restantes = 0;
        bool clic = false;
        double fase = 0, paso = 0, env = 1, caida = 0.999;
        std::vector<float> linea; size_t idx = 0; float amort = 0.996f, vol = 0.35f, lp = 0;
        float siguiente()
        {
            --restantes;
            if (clic) { env *= caida; fase += paso; return (float) (std::sin (fase) * env) * vol; }
            const size_t sig = (idx + 1) % linea.size();
            const float v = linea[idx];
            linea[idx] = amort * 0.5f * (v + linea[sig]);
            idx = sig;
            lp += 0.45f * (v - lp);                          // filtro suave: suena más a guitarra limpia
            return lp * vol * (restantes < 2000 ? restantes / 2000.0f : 1.0f);
        }
    };

    Voz crearVoz (const Pendiente& p)
    {
        Voz v; v.cuando = p.cuando; v.vol = p.vol;
        if (p.midi < 0)
        {
            v.clic = true; v.paso = 2 * juce::MathConstants<double>::pi * (-p.midi) / fs;
            v.caida = std::exp (-1.0 / (0.012 * fs)); v.restantes = (int) (0.06 * fs);
            return v;
        }
        const int periodo = std::max (2, (int) std::lround (fs / midiAHz (p.midi)));
        v.linea.resize ((size_t) periodo);
        juce::Random r;
        for (auto& x : v.linea) x = r.nextFloat() * 2.0f - 1.0f;
        v.amort = (float) std::pow (0.5, 1.0 / (fs * 0.9 / periodo));
        v.restantes = (int) (1.8 * fs);
        return v;
    }

    double fs = 48000;
    std::mutex cerrojo;
    std::vector<Voz> pendientes;
    std::vector<Voz> voces;
    bool borrar = false;
};

/** Evento para la interfaz. */
struct Evento
{
    enum Tipo { nota, golpe, cuadro } tipo;
    NotaOida n {};
    Golpe g {};
    Cuadro c {};
};

/**
 * Hilo que analiza la entrada. `leer(desde, destino, n)` copia muestras absolutas del anillo del procesador
 * y devuelve cuántas hay disponibles; `total()` es el número de muestras escritas hasta ahora.
 */
class HiloEscucha : public juce::Thread
{
public:
    HiloEscucha (std::function<int64_t()> totalFn, std::function<void (int64_t, float*, int)> leerFn)
        : juce::Thread ("Aprender: escucha"), total (std::move (totalFn)), leer (std::move (leerFn)) {}
    ~HiloEscucha() override { stopThread (500); }

    void empezar (double fsIn)
    {
        stopThread (500);
        fs = fsIn;
        analizador = std::make_unique<Analizador> (fs);
        analizador->segmentador.alNota  = [this] (const NotaOida& n) { meter ({ Evento::nota, n, {}, {} }); };
        analizador->segmentador.alGolpe = [this] (const Golpe& g)    { meter ({ Evento::golpe, {}, g, {} }); };
        analizador->alCuadro            = [this] (const Cuadro& c)   { meter ({ Evento::cuadro, {}, {}, c }); };
        leido = total();
        startThread();
    }

    /** La interfaz recoge lo que ha llegado. */
    std::vector<Evento> recoger()
    {
        std::lock_guard<std::mutex> g (cerrojo);
        std::vector<Evento> v (cola.begin(), cola.end());
        cola.clear();
        return v;
    }

    double frecuencia() const { return fs; }

    void run() override
    {
        std::vector<float> trozo (4096);
        while (! threadShouldExit())
        {
            const int64_t hay = total();
            if (hay - leido > 12000) leido = hay - 4096;     // si se atrasa (p. ej. al cambiar de dispositivo), salta
            while (hay - leido >= 512)
            {
                const int n = (int) std::min<int64_t> (4096, hay - leido);
                leer (leido, trozo.data(), n);
                analizador->empujar (trozo.data(), n, leido / fs);
                leido += n;
            }
            wait (4);
        }
    }

private:
    void meter (const Evento& e)
    {
        std::lock_guard<std::mutex> g (cerrojo);
        cola.push_back (e);
        if (cola.size() > 2000) cola.pop_front();
    }

    std::function<int64_t()> total;
    std::function<void (int64_t, float*, int)> leer;
    std::unique_ptr<Analizador> analizador;
    std::mutex cerrojo;
    std::deque<Evento> cola;
    int64_t leido = 0;
    double fs = 48000;
};

} // namespace aprender
