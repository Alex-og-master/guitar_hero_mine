// Prueba del procesado sin tarjeta de sonido: genera una guitarra sintética (Karplus-Strong),
// la pasa por la cadena con cada canal y comprueba niveles, NaN, ruido con la puerta y coste de CPU.
// Si se le pasa una carpeta, guarda WAVs para escucharlos.
#include <juce_audio_formats/juce_audio_formats.h>
#include "Cadena.h"
#include "Afinador.h"
#include "Sonidos.h"
#include <chrono>
#include <cstdio>

static std::vector<float> guitarra (double fs, double segundos)
{
    std::vector<float> s ((size_t) (fs * segundos), 0.0f);
    juce::Random rnd (1234);
    auto cuerda = [&] (double f, double inicio, float amp)
    {
        const int periodo = (int) std::round (fs / f);
        std::vector<float> linea ((size_t) periodo);
        for (auto& v : linea) v = (rnd.nextFloat() * 2.0f - 1.0f) * amp;
        const size_t ini = (size_t) (inicio * fs);
        int idx = 0;
        for (size_t i = ini; i < s.size(); ++i)
        {
            const int sig = (idx + 1) % periodo;
            const float v = linea[(size_t) idx];
            linea[(size_t) idx] = 0.996f * 0.5f * (linea[(size_t) idx] + linea[(size_t) sig]);
            s[i] += v;
            idx = sig;
        }
    };
    // Mi grave suelto y luego un acorde de Mi (como tocado con pastilla de puente, nivel típico ~ -12 dBFS)
    cuerda (82.41, 0.0, 0.25f);
    for (double f : { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 })
        cuerda (f, 1.5, 0.12f);
    return s;
}

static float rmsDb (const std::vector<float>& v, size_t a, size_t b)
{
    double acc = 0; for (size_t i = a; i < b; ++i) acc += (double) v[i] * v[i];
    return juce::Decibels::gainToDecibels ((float) std::sqrt (acc / (double) (b - a)), -120.0f);
}

static void guardar (const juce::File& carpeta, const juce::String& nombre, const std::vector<float>& v, double fs)
{
    juce::WavAudioFormat wav;
    auto f = carpeta.getChildFile (nombre + ".wav");
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (auto* w = wav.createWriterFor (os.get(), fs, 1, 24, {}, 0))
    {
        os.release();
        std::unique_ptr<juce::AudioFormatWriter> escritor (w);
        const float* canales[] = { v.data() };
        escritor->writeFromFloatArrays (canales, 1, (int) v.size());
    }
}

int main (int argc, char** argv)
{
    const double fs = 48000.0;
    const int bloque = 64;
    const auto entrada = guitarra (fs, 5.0);
    juce::File carpeta = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File();
    if (carpeta != juce::File()) { carpeta.createDirectory(); guardar (carpeta, "0-seco", entrada, fs); }

    std::printf ("Entrada: %.1f dB RMS\n", rmsDb (entrada, 0, entrada.size()));
    bool ok = true;
    const char* nombres[] = { "limpio", "crunch", "distorsion" };

    for (int c = 0; c < 3; ++c)
    {
        ampli::Cadena cadena;
        ampli::Ajustes a; a.canal = (ampli::Canal) c; a.ganancia = 6.0f; a.volumen = 6.0f;
        cadena.preparar (fs, bloque);
        cadena.aplicarAjustes (a, true);
        auto x = entrada;
        const auto t0 = std::chrono::steady_clock::now();
        for (size_t i = 0; i < x.size(); i += bloque)
            cadena.procesar (x.data() + i, (int) std::min<size_t> (bloque, x.size() - i));
        const double seg = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();

        float pico = 0; bool nan = false;
        for (auto v : x) { pico = std::max (pico, std::abs (v)); nan |= ! std::isfinite (v); }
        const float rms = rmsDb (x, (size_t) (1.5 * fs), (size_t) (3.0 * fs));
        std::printf ("%-11s RMS acorde %6.1f dB  pico %.3f  CPU %.2f %% de un núcleo  latencia %d muestras%s\n",
                     nombres[c], rms, pico, 100.0 * seg / 5.0, cadena.latenciaMuestras(), nan ? "  ¡NaN!" : "");
        ok &= ! nan && pico <= 0.951f && rms > -40.0f;
        if (carpeta != juce::File()) guardar (carpeta, juce::String (c + 1) + "-" + nombres[c], x, fs);
    }

    // Puerta: ruido de fondo de −70 dB debe quedar en silencio con la distorsión al máximo.
    {
        ampli::Cadena cadena;
        ampli::Ajustes a; a.canal = ampli::Canal::distorsion; a.ganancia = 10.0f; a.puertaDb = -60.0f;
        cadena.preparar (fs, bloque); cadena.aplicarAjustes (a, true);
        juce::Random rnd (7);
        std::vector<float> ruido ((size_t) fs * 2);
        for (auto& v : ruido) v = (rnd.nextFloat() * 2.0f - 1.0f) * juce::Decibels::decibelsToGain (-70.0f);
        auto sinPuerta = ruido;
        for (size_t i = 0; i < ruido.size(); i += bloque) cadena.procesar (ruido.data() + i, bloque);
        a.puertaDb = -80.0f;
        ampli::Cadena c2; c2.preparar (fs, bloque); c2.aplicarAjustes (a, true);
        for (size_t i = 0; i < sinPuerta.size(); i += bloque) c2.procesar (sinPuerta.data() + i, bloque);
        const float con = rmsDb (ruido, (size_t) fs, ruido.size());
        const float sin = rmsDb (sinPuerta, (size_t) fs, sinPuerta.size());
        std::printf ("Puerta: ruido -70 dB con distorsión a tope -> sin puerta %.1f dB, con puerta %.1f dB\n", sin, con);
        ok &= con < sin - 30.0f;
    }

    // Afinador: cuerdas sintéticas de todas las afinaciones, leídas a mitad de la nota.
    {
        afinador::Detector det;
        int fallos = 0, total = 0;
        double peor = 0.0;
        for (auto& af : afinador::afinaciones())
            for (int c = 0; c < 6; ++c)
            {
                const double f = afinador::midiAHz (af.midi[(size_t) c]);
                // Nota de guitarra sintética exacta: armónicos con más fuerza en el 2.º y el 3.º (como una pastilla de puente)
                std::vector<float> s ((size_t) fs, 0.0f);
                const float pesos[] = { 0.6f, 1.0f, 0.7f, 0.45f, 0.3f, 0.2f, 0.12f, 0.08f };
                for (size_t i = 0; i < s.size(); ++i)
                {
                    const double t = (double) i / fs;
                    double v = 0.0;
                    for (int h = 1; h <= 8; ++h)
                        if (f * h < fs / 2) v += pesos[h - 1] * std::exp (-t * (1.5 + h)) * std::sin (juce::MathConstants<double>::twoPi * f * h * t + h);
                    s[i] = (float) (0.15 * v);
                }
                const float hz = det.detectar (s.data() + (size_t) (0.3 * fs), 4096, fs);
                const double cents = hz > 0 ? 1200.0 * std::log2 (hz / f) : 9999.0;
                peor = std::max (peor, std::abs (cents));
                ++total;
                if (std::abs (cents) > 5.0) { ++fallos; std::printf ("  fallo %s cuerda %d: %.1f Hz (esperado %.1f)\n", af.nombre, 6 - c, hz, f); }
            }
        std::printf ("Afinador: %d/%d cuerdas bien, peor error %.1f cents\n", total - fallos, total, peor);
        ok &= fallos == 0;
    }

    // Sonidos: guardar, leer de nuevo desde el archivo, sobrescribir y borrar.
    {
        auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ampli-prueba-sonidos.xml");
        tmp.deleteFile();
        auto a = sonidos::hacer (ampli::Canal::distorsion, 7.3f, 6.1f, 3.4f, 6.6f, -57.0f, 4.2f);
        bool bien = true;
        {
            sonidos::Biblioteca b (tmp);
            bien &= b.guardar ("Metal", juce::String::fromUTF8 ("Mi riff ñandú"), a);
            bien &= b.guardar ("Blues", "Otro", sonidos::hacer (ampli::Canal::crunch, 3, 5, 6, 5, -80));
        }
        {
            sonidos::Biblioteca b (tmp);
            auto metal = b.delUsuario ("Metal");
            bien &= metal.size() == 1 && metal[0].nombre == juce::String::fromUTF8 ("Mi riff ñandú") && sonidos::parecidos (metal[0].ajustes, a);
            bien &= b.todos ("Metal").size() == sonidos::deFabrica ("Metal").size() + 1;
            bien &= b.guardar ("Metal", juce::String::fromUTF8 ("Mi riff ñandú"), sonidos::hacer (ampli::Canal::limpio, 1, 1, 1, 1, -80));
            bien &= b.delUsuario ("Metal").size() == 1 && b.delUsuario ("Metal")[0].ajustes.canal == ampli::Canal::limpio;
            bien &= b.borrar ("Metal", juce::String::fromUTF8 ("Mi riff ñandú"));
        }
        {
            sonidos::Biblioteca b (tmp);
            bien &= b.delUsuario ("Metal").empty() && b.delUsuario ("Blues").size() == 1;
        }
        int fabrica = 0;
        for (auto& e : sonidos::estilos()) fabrica += (int) sonidos::deFabrica (e).size();
        std::printf ("Sonidos: %d de fábrica en %d estilos; guardar/leer/sobrescribir/borrar %s\n",
                     fabrica, sonidos::estilos().size(), bien ? "bien" : "MAL");
        tmp.deleteFile();
        ok &= bien;
    }

    std::printf (ok ? "OK\n" : "FALLO\n");
    return ok ? 0 : 1;
}
