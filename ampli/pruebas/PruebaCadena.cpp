// Prueba del procesado sin tarjeta de sonido: genera una guitarra sintética (Karplus-Strong),
// la pasa por la cadena con cada canal y comprueba niveles, NaN, ruido con la puerta y coste de CPU.
// Si se le pasa una carpeta, guarda WAVs para escucharlos.
#include <juce_audio_formats/juce_audio_formats.h>
#include "Cadena.h"
#include "Afinador.h"
#include "Sonidos.h"
#include "aprender/Comprobar.h"
#include "aprender/Motor.h"
#include "Sintetico.h"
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

// ---- Aprender: guitarra sintética → análisis → corrección (mismos casos que aprender/pruebas/prueba.mjs) ----
static aprender::Resultado corregir (const aprender::Problema& p, const std::vector<float>& audio, double latencia = 0,
                                     const std::vector<double>& esperados = {}, std::vector<int>* oidas = nullptr)
{
    using namespace aprender;
    Comprobador c (p, latencia);
    Analizador an (sintetico::FS);
    double pendienteAcorde = -1;
    an.segmentador.alNota = [&] (const NotaOida& n) { if (oidas) oidas->push_back (n.midi); if (p.tipo != Tipo::acorde && p.tipo != Tipo::ritmo) c.nota (n); };
    an.segmentador.alGolpe = [&] (const Golpe& g) { c.golpe (g); if (p.tipo == Tipo::acorde && ! c.resultado().decidido) pendienteAcorde = g.t + 0.18; };
    an.alCuadro = [&] (const Cuadro& q) { c.cuadro (q); };
    std::vector<float> trozo (8192);
    for (size_t i = 0; i < audio.size(); i += 128)
    {
        an.empujar (audio.data() + i, (int) std::min<size_t> (128, audio.size() - i), i / sintetico::FS);
        if (pendienteAcorde >= 0 && i / sintetico::FS >= pendienteAcorde)
        {
            an.ultimas (trozo.data(), 8192);
            c.acorde (reconocerAcorde (trozo.data(), 8192, sintetico::FS));
            pendienteAcorde = -1;
        }
    }
    if (p.tipo == Tipo::ritmo) c.cerrarRitmo (esperados);
    return c.resultado();
}

static bool pruebaAprender()
{
    using namespace aprender;
    using namespace sintetico;
    int fallos = 0;
    auto ok = [&] (bool cond, const juce::String& texto) { std::printf ("  %s %s\n", cond ? "bien" : "MAL ", texto.toRawUTF8()); if (! cond) ++fallos; };
    std::printf ("Aprender:\n");
    {   // Frase con notas repetidas
        const int midis[] { 57, 60, 62, 62, 64, 67, 64, 45 };
        auto a = vacio (8 * 0.4 + 0.5);
        for (int k = 0; k < 8; ++k) nota (a, 0.2 + k * 0.4, 0.38, midis[k], 0.25, (uint32_t) k + 1);
        ruido (a);
        Problema p; p.tipo = Tipo::secuencia; p.midis.assign (std::begin (midis), std::end (midis));
        std::vector<int> oidas;
        auto r = corregir (p, a, 0, {}, &oidas);
        ok (r.decidido && r.bien, "frase de 8 notas con repetidas (" + juce::String ((int) oidas.size()) + " notas oídas)");
    }
    {   // Ligados
        auto a = vacio (1.6);
        nota (a, 0.2, 1.2, [] (double t) { return t < 0.4 ? 57.0 : t < 0.8 ? 59.0 : 60.0; }, 0.25, true, 3);
        Problema p; p.tipo = Tipo::secuencia; p.midis = { 57, 59, 60 };
        ok (corregir (p, a).bien, "ligados La-Si-Do");
    }
    {   // Nota en el mástil
        auto a = vacio (1); nota (a, 0.2, 0.6, 43);
        Problema p; p.tipo = Tipo::nota; p.cuerda = 6; p.claseNota = indiceNombre ("Sol"); p.preparar();
        ok (corregir (p, a).bien, "Sol en la 6.ª");
        Problema q = p; q.cuerda = 4; q.traste = -1; q.preparar();
        ok (! corregir (q, a).bien, "Sol en la 4.ª tocando el de la 6.ª da fallo");
    }
    {   // Bends
        auto bend = [] (double llega) { auto a = vacio (1.8); nota (a, 0.2, 1.4, [llega] (double t) { return 62 + llega * std::min (1.0, std::max (0.0, (t - 0.25) / 0.3)); }, 0.25, true, 4); return a; };
        Problema p; p.tipo = Tipo::bend; p.cuerda = 3; p.traste = 7; p.semitonos = 2; p.preparar();
        ok (corregir (p, bend (2)).bien, "bend de un tono afinado");
        auto r = corregir (p, bend (1.4)); ok (r.decidido && ! r.bien, "bend corto: " + r.mensaje);
        r = corregir (p, bend (3)); ok (r.decidido && ! r.bien, "bend pasado: " + r.mensaje);
    }
    {   // Acordes
        struct A { const char* raiz; bool menor; std::vector<int> midis; };
        const std::vector<A> acordes {
            { "Do", false, { 48, 52, 55, 60, 64 } }, { "Sol", false, { 43, 47, 50, 55, 59, 67 } }, { "La", true, { 45, 52, 57, 60, 64 } },
            { "Mi", false, { 40, 47, 52, 56, 59, 64 } }, { "Re", false, { 50, 57, 62, 66 } }, { "Mi", true, { 40, 47, 52, 55, 59, 64 } },
            { "Fa", false, { 41, 48, 53, 57, 60, 65 } } };
        for (auto& ac : acordes)
        {
            auto a = vacio (1.2);
            for (size_t k = 0; k < ac.midis.size(); ++k) nota (a, 0.1 + k * 0.012, 1.0, ac.midis[k], 0.12, (uint32_t) k + 11);
            ruido (a);
            Problema p; p.tipo = Tipo::acorde; p.raiz = indiceNombre (ac.raiz); p.menor = ac.menor;
            auto r = corregir (p, a);
            ok (r.bien, juce::String::fromUTF8 (ac.raiz) + (ac.menor ? " menor" : "") + ": " + r.mensaje);
        }
    }
    {   // Ritmo
        const double beat = 60.0 / 80, lat = 0.04;
        std::vector<double> esp; for (int k = 0; k < 8; ++k) esp.push_back (0.5 + k * beat);
        auto tocar = [&] (double desvio) { auto a = vacio (6); for (size_t k = 0; k < esp.size(); ++k) nota (a, esp[k] + lat + desvio, 0.25, 52, 0.25, (uint32_t) k); return a; };
        Problema p; p.tipo = Tipo::ritmo;
        ok (corregir (p, tocar (0), lat, esp).bien, "ritmo a tiempo");
        auto r = corregir (p, tocar (-0.09), lat, esp); ok (r.decidido && ! r.bien, "ritmo adelantado: " + r.mensaje);
    }
    {   // Tab
        juce::StringArray tab { "e|-----0-|", "B|---1---|", "G|-------|", "D|-2-----|", "A|-------|", "E|-------|" };
        auto ns = notasDeTab (tab);
        ok (ns.size() == 3 && ns[0].midi == 52 && ns[1].midi == 60 && ns[2].midi == 64, "tab → Mi3 Do4 Mi4");
    }
    {   // Integración: anillo como el del procesador + hilo de escucha + clics del sinte en su muestra exacta
        constexpr int tam = 16384;
        std::vector<float> anillo (tam, 0.0f);
        std::atomic<int64_t> total { 0 };
        HiloEscucha hilo ([&] { return total.load(); }, [&] (int64_t desde, float* d, int n) { for (int i = 0; i < n; ++i) d[i] = anillo[(size_t) ((desde + i) & (tam - 1))]; });
        hilo.empezar (FS);
        const int midis[] { 45, 47, 48, 50, 52 };
        auto a = vacio (2.8);
        for (int k = 0; k < 5; ++k) nota (a, 0.3 + k * 0.45, 0.43, midis[k], 0.25, (uint32_t) k + 1);
        for (size_t i = 0; i < a.size(); i += 256)                // como bloques de audio de 256 muestras
        {
            const int n = (int) std::min<size_t> (256, a.size() - i);
            for (int k = 0; k < n; ++k) anillo[(size_t) ((total.load() + k) & (tam - 1))] = a[i + (size_t) k];
            total += n;
            if ((i / 256) % 8 == 0) juce::Thread::sleep (2);
        }
        juce::Thread::sleep (100);
        hilo.stopThread (500);
        std::vector<int> oidas;
        for (auto& e : hilo.recoger()) if (e.tipo == Evento::nota) oidas.push_back (e.n.midi);
        juce::String txt; for (int m : oidas) txt << nombreCompleto (m) << " ";
        ok (oidas == std::vector<int> (std::begin (midis), std::end (midis)), "hilo de escucha sobre el anillo: " + txt);

        Sinte sinte; sinte.preparar (FS);
        sinte.programar (1000, -1600, 0.5f);
        juce::AudioBuffer<float> buf (2, 2048); buf.clear();
        sinte.render (buf, 0);
        int primera = -1; for (int i = 0; i < 2048; ++i) if (std::abs (buf.getSample (0, i)) > 1e-4f) { primera = i; break; }
        ok (primera >= 1000 && primera <= 1001, "el clic del metrónomo suena en su muestra exacta (" + juce::String (primera) + ")");
    }
    std::printf ("Aprender: %s\n", fallos ? "FALLOS" : "todo bien");
    return fallos == 0;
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

    ok &= pruebaAprender();
    std::printf (ok ? "OK\n" : "FALLO\n");
    return ok ? 0 : 1;
}
