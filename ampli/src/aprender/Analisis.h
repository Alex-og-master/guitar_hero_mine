#pragma once
// Análisis de la guitarra para los problemas (versión C++ de aprender/analisis.js, con los mismos números):
// altura de la nota, inicios de nota (púa y ligados), varias notas a la vez y acordes.
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>

namespace aprender
{

inline const std::array<const char*, 12>& nombres()
{
    static const std::array<const char*, 12> n { "Do", "Do♯", "Re", "Re♯", "Mi", "Fa", "Fa♯", "Sol", "Sol♯", "La", "La♯", "Si" };
    return n;
}
inline int aireCuerda (int cuerda) { static const int a[7] { 0, 64, 59, 55, 50, 45, 40 }; return a[cuerda]; }   // 1.ª … 6.ª
inline int claseDe (int midi) { return ((midi % 12) + 12) % 12; }
inline juce::String nombreNota (int midi) { return juce::String::fromUTF8 (nombres()[(size_t) claseDe (midi)]); }
inline juce::String nombreCompleto (int midi) { return nombreNota (midi) + juce::String (midi / 12 - 1); }
inline double hzAMidi (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
inline double midiAHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }
inline int indiceNombre (juce::String n)
{
    n = n.replace ("#", juce::String::fromUTF8 ("♯"));
    for (int i = 0; i < 12; ++i) if (n == juce::String::fromUTF8 (nombres()[(size_t) i])) return i;
    return -1;
}

struct Altura { double hz; double claridad; };

/** Altura por autocorrelación normalizada (McLeod) sobre un trozo ya diezmado a fs. */
inline std::optional<Altura> detectarAltura (const float* x, int n, double fs, double fMin = 65.0, double fMax = 1400.0)
{
    double e = 0;
    for (int i = 0; i < n; ++i) e += (double) x[i] * x[i];
    if (std::sqrt (e / n) < 0.002) return std::nullopt;
    const int minLag = (int) (fs / fMax), maxLag = std::min ((int) (fs / fMin), n / 2);
    std::vector<double> nsdf ((size_t) maxLag + 2, 0.0);
    double maximo = 0;
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        double ac = 0, m = 0;
        for (int i = 0; i < n - lag; ++i) { const double a = x[i], b = x[i + lag]; ac += a * b; m += a * a + b * b; }
        nsdf[(size_t) lag] = m > 0 ? 2 * ac / m : 0;
        maximo = std::max (maximo, nsdf[(size_t) lag]);
    }
    if (maximo < 0.6) return std::nullopt;
    const double umbral = 0.88 * maximo;
    int lag = minLag;
    while (lag < maxLag && nsdf[(size_t) lag] < umbral) ++lag;
    while (lag < maxLag && nsdf[(size_t) lag + 1] > nsdf[(size_t) lag]) ++lag;
    const double y0 = nsdf[(size_t) std::max (lag - 1, 0)], y1 = nsdf[(size_t) lag], y2 = nsdf[(size_t) lag + 1];
    const double den = y0 - 2 * y1 + y2;
    const double d = std::abs (den) > 1e-9 ? 0.5 * (y0 - y2) / den : 0.0;
    return Altura { fs / (lag + d), maximo };
}

struct Cuadro { double t; double rms; double hz; double claridad; };       // hz = 0 si no hay altura
struct NotaOida { double t; int midi; int cents; bool legato; };
struct Golpe { double t; double rms; };

/** Convierte cuadros en notas: nota nueva con cada golpe de púa o con un cambio estable de altura (ligados). */
class Segmentador
{
public:
    double puerta = 0.006;
    std::function<void (const NotaOida&)> alNota;
    std::function<void (const Golpe&)> alGolpe;

    void reset() { activa = false; tieneActual = false; esperando = false; historia.clear(); estables.clear(); silencio = 0; tUltimoGolpe = -1; }

    void cuadro (const Cuadro& c)
    {
        double minReciente = 0;
        if (! historia.empty())
        {
            minReciente = 1e9;
            for (size_t k = historia.size() >= 4 ? historia.size() - 4 : 0; k < historia.size(); ++k) minReciente = std::min (minReciente, historia[k]);
        }
        historia.push_back (c.rms);
        if (historia.size() > 8) historia.erase (historia.begin());

        if (c.rms < puerta) { if (++silencio >= 3) { activa = false; tieneActual = false; esperando = false; } }
        else silencio = 0;

        const bool golpe = c.rms > puerta && c.rms > 2 * std::max (minReciente, puerta * 0.3) && c.t - tUltimoGolpe > 0.06;
        if (golpe)
        {
            if (alGolpe) alGolpe ({ c.t, c.rms });
            esperando = true; tEspera = c.t; cuadrosEspera = 0;
            tUltimoGolpe = c.t;
            activa = true;
            estables.clear();
        }

        if (c.hz > 0 && c.claridad > 0.75) { estables.push_back (hzAMidi (c.hz)); if (estables.size() > 3) estables.erase (estables.begin()); }
        else estables.clear();

        std::optional<double> midiEstable;
        if (estables.size() >= 2)
        {
            const double a = estables[estables.size() - 2], b = estables.back();
            if (std::abs (a - b) < 0.4) midiEstable = (a + b) / 2;
        }

        if (esperando)
        {
            ++cuadrosEspera;
            if (midiEstable) { emitir (tEspera, *midiEstable, false); esperando = false; }
            else if (cuadrosEspera > 12) esperando = false;
            return;
        }

        if (activa && tieneActual && estables.size() == 3)
        {
            const double lo = std::min ({ estables[0], estables[1], estables[2] }), hi = std::max ({ estables[0], estables[1], estables[2] });
            if (hi - lo < 0.4)
            {
                const double m = (estables[0] + estables[1] + estables[2]) / 3;
                if (std::abs (m - actual) >= 0.8) emitir (c.t, m, true);
            }
        }
    }

private:
    void emitir (double t, double midiF, bool legato)
    {
        const int midi = (int) std::lround (midiF);
        actual = midiF; tieneActual = true;
        if (alNota) alNota ({ t, midi, (int) std::lround ((midiF - midi) * 100), legato });
    }

    bool activa = false, tieneActual = false, esperando = false;
    double actual = 0, tEspera = 0, tUltimoGolpe = -1;
    int cuadrosEspera = 0, silencio = 0;
    std::vector<double> historia, estables;
};

/** Audio a trozos → cuadros cada 512 muestras (volumen y altura sobre 2048 muestras diezmadas ×2). */
class Analizador
{
public:
    explicit Analizador (double fsIn) : fs (fsIn) { anillo.assign ((size_t) tam, 0.0f); }

    Segmentador segmentador;
    std::function<void (const Cuadro&)> alCuadro;

    /** t0 = tiempo (s) de la primera muestra del trozo. */
    void empujar (const float* x, int n, double t0)
    {
        for (int i = 0; i < n; ++i)
        {
            anillo[(size_t) (pos % tam)] = x[i];
            ++pos;
            if (++pendiente >= 512) { pendiente = 0; analizar (t0 + (i + 1) / fs); }
        }
    }

    void ultimas (float* destino, int n) const
    {
        for (int i = 0; i < n; ++i) destino[i] = anillo[(size_t) ((pos - n + i + (int64_t) tam * 4) % tam)];
    }

    double frecuencia() const { return fs; }

private:
    void analizar (double t)
    {
        ultimas (ventana.data(), 2048);
        double e = 0;
        for (int i = 1536; i < 2048; ++i) e += (double) ventana[(size_t) i] * ventana[(size_t) i];
        const double rms = std::sqrt (e / 512);
        for (int i = 0; i < 1024; ++i) diezmada[(size_t) i] = 0.5f * (ventana[(size_t) (2 * i)] + ventana[(size_t) (2 * i + 1)]);
        Cuadro c { t, rms, 0, 0 };
        if (rms > segmentador.puerta * 0.7)
            if (auto a = detectarAltura (diezmada.data(), 1024, fs / 2)) { c.hz = a->hz; c.claridad = a->claridad; }
        segmentador.cuadro (c);
        if (alCuadro) alCuadro (c);
    }

    double fs;
    static constexpr int tam = 32768;
    std::vector<float> anillo;
    int64_t pos = 0;
    int pendiente = 0;
    std::array<float, 2048> ventana {};
    std::array<float, 1024> diezmada {};
};

// ---------- Acordes ----------

struct NotaPeso { int midi; double peso; };

/** Varias notas a la vez: la fundamental con más «saliencia», se quita del espectro y se repite. */
inline std::vector<NotaPeso> notasSimultaneas (const float* x, int n, double fs, int maxNotas = 6)
{
    int orden = 0; while ((1 << orden) < n && orden < 14) ++orden;
    const int N = 1 << orden;
    juce::dsp::FFT fft (orden);
    std::vector<float> datos ((size_t) N * 2, 0.0f);
    const int largo = std::min (N, n);
    for (int i = 0; i < largo; ++i) datos[(size_t) i] = x[i] * (float) (0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (largo - 1)));
    fft.performFrequencyOnlyForwardTransform (datos.data(), true);
    std::vector<double> mag ((size_t) N / 2);
    for (int k = 0; k < N / 2; ++k) mag[(size_t) k] = datos[(size_t) k];
    auto bin = [&] (double f) { return f * N / fs; };
    auto pico = [&] (double f)
    {
        const int a = std::max (1, (int) std::floor (bin (f * 0.985))), b = std::min (N / 2 - 1, (int) std::ceil (bin (f * 1.015)));
        double m = 0; for (int k = a; k <= b; ++k) m = std::max (m, mag[(size_t) k]);
        return m;
    };
    auto saliencia = [&] (int midi)
    {
        const double f0 = midiAHz (midi); double s = 0;
        for (int h = 1; h <= 6; ++h) { if (f0 * h > fs / 2.2) break; s += pico (f0 * h) / std::sqrt ((double) h); }
        return s;
    };
    std::vector<NotaPeso> notas;
    double primera = 0;
    for (int vuelta = 0; vuelta < maxNotas; ++vuelta)
    {
        int mejorMidi = -1; double mejorS = -1;
        for (int midi = 38; midi <= 84; ++midi) { const double s = saliencia (midi); if (s > mejorS) { mejorS = s; mejorMidi = midi; } }
        if (mejorMidi < 0 || (vuelta > 0 && mejorS < 0.18 * primera)) break;
        if (vuelta == 0) primera = mejorS;
        notas.push_back ({ mejorMidi, mejorS });
        const double f0 = midiAHz (mejorMidi);
        for (int h = 1; h <= 8; ++h)
        {
            const int a = std::max (1, (int) std::floor (bin (f0 * h * 0.98))), b = std::min (N / 2 - 1, (int) std::ceil (bin (f0 * h * 1.02)));
            for (int k = a; k <= b; ++k) mag[(size_t) k] *= 0.15;
        }
    }
    std::sort (notas.begin(), notas.end(), [] (auto& a, auto& b) { return a.midi < b.midi; });
    return notas;
}

struct Acorde { int raiz = 0; bool menor = false; double parecido = 0; juce::String nombre() const
    { return nombreNota (raiz) + (menor ? juce::String (" menor") : juce::String()); } };

/** Mejor acorde mayor o menor para un trozo de audio (raíz con un empujón si es la nota más grave). */
inline Acorde reconocerAcorde (const float* x, int n, double fs)
{
    const auto notas = notasSimultaneas (x, n, fs);
    std::array<double, 12> c {};
    double total = 0;
    for (auto& nt : notas) { c[(size_t) claseDe (nt.midi)] += nt.peso; total += nt.peso; }
    if (total > 0) for (auto& v : c) v /= total;
    const int bajo = notas.empty() ? -1 : claseDe (notas.front().midi);
    Acorde mejor; bool hay = false;
    for (int q = 0; q < 2; ++q)
        for (int r = 0; r < 12; ++r)
        {
            std::array<double, 12> p {};
            const int iv[3] { 0, q == 1 ? 3 : 4, 7 };
            for (int k = 0; k < 3; ++k) p[(size_t) ((r + iv[k]) % 12)] = k == 0 ? 1.2 : 1.0;
            double dot = 0, np = 0, nc = 0;
            for (int i = 0; i < 12; ++i) { dot += p[(size_t) i] * c[(size_t) i]; np += p[(size_t) i] * p[(size_t) i]; nc += c[(size_t) i] * c[(size_t) i]; }
            const double par = dot / (std::sqrt (np) * (std::sqrt (nc) + 1e-12)) + (bajo == r ? 0.08 : 0.0);
            if (! hay || par > mejor.parecido) { mejor = { r, q == 1, par }; hay = true; }
        }
    return mejor;
}

/** Tab ASCII (6 líneas, «e|…» arriba) → notas MIDI en orden de columna. */
struct NotaTab { int midi, cuerda, traste, col; };
inline std::vector<NotaTab> notasDeTab (const juce::StringArray& lineas)
{
    std::vector<NotaTab> v;
    for (int i = 0; i < lineas.size() && i < 6; ++i)
    {
        const auto cuerpo = lineas[i].substring (2);
        for (int j = 0; j < cuerpo.length(); ++j)
        {
            if (! juce::CharacterFunctions::isDigit (cuerpo[j])) continue;
            int k = j; juce::String t;
            while (k < cuerpo.length() && juce::CharacterFunctions::isDigit (cuerpo[k])) t << cuerpo[k++];
            v.push_back ({ aireCuerda (i + 1) + t.getIntValue(), i + 1, t.getIntValue(), j });
            j = k - 1;
        }
    }
    std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.col != b.col ? a.col < b.col : a.cuerda < b.cuerda; });
    return v;
}

} // namespace aprender
