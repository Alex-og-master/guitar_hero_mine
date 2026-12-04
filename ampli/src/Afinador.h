#pragma once
#include <array>
#include <cmath>
#include <vector>

// Afinador: afinaciones, nombres de notas y detección de la nota (autocorrelación normalizada, método McLeod).
// No depende de JUCE para poder probarlo solo.
namespace afinador
{

struct Afinacion
{
    const char* nombre;          // en UTF-8
    std::array<int, 6> midi;     // de la 6.ª (la más gorda) a la 1.ª
};

inline const std::array<Afinacion, 8>& afinaciones()
{
    static const std::array<Afinacion, 8> lista {{
        { "Estándar (Mi La Re Sol Si Mi)",        { 40, 45, 50, 55, 59, 64 } },
        { "Drop D (Re La Re Sol Si Mi)",          { 38, 45, 50, 55, 59, 64 } },
        { "Medio tono abajo (Mi♭)",               { 39, 44, 49, 54, 58, 63 } },
        { "Un tono abajo (Re Sol Do Fa La Re)",   { 38, 43, 48, 53, 57, 62 } },
        { "Drop C (Do Sol Do Fa La Re)",          { 36, 43, 48, 53, 57, 62 } },
        { "Open G (Re Sol Re Sol Si Re)",         { 38, 43, 50, 55, 59, 62 } },
        { "Open D (Re La Re Fa♯ La Re)",          { 38, 45, 50, 54, 57, 62 } },
        { "DADGAD (Re La Re Sol La Re)",          { 38, 45, 50, 55, 57, 62 } },
    }};
    return lista;
}

inline const char* nombreNota (int midi)
{
    static const char* nombres[12] = { "Do", "Do♯", "Re", "Re♯", "Mi", "Fa", "Fa♯", "Sol", "Sol♯", "La", "La♯", "Si" };
    return nombres[((midi % 12) + 12) % 12];
}

inline int octava (int midi) { return midi / 12 - 1; }

inline double midiAHz (double midi, double la = 440.0) { return la * std::pow (2.0, (midi - 69.0) / 12.0); }
inline double hzAMidi (double hz, double la = 440.0)   { return 69.0 + 12.0 * std::log2 (hz / la); }

// Cuerda más cercana de la afinación (en cents) y cuánto se desvía.
struct Cuerda { int indice; int midi; double cents; };

inline Cuerda cuerdaMasCercana (const Afinacion& a, double hz, double la = 440.0)
{
    const double m = hzAMidi (hz, la);
    Cuerda mejor { 0, a.midi[0], 1e9 };
    for (int i = 0; i < 6; ++i)
    {
        const double c = (m - a.midi[(size_t) i]) * 100.0;
        if (std::abs (c) < std::abs (mejor.cents)) mejor = { i, a.midi[(size_t) i], c };
    }
    return mejor;
}

// Detector de nota para guitarra (Do grave de Drop C, 65 Hz, hasta ~1300 Hz).
class Detector
{
public:
    // Devuelve la frecuencia en Hz, o 0 si no hay una nota clara.
    float detectar (const float* x, int n, double fs)
    {
        // Diezmado ×2 (media de cada par): menos trabajo y suficiente para la fundamental.
        const int m = n / 2;
        buf.resize ((size_t) m);
        double energia = 0.0;
        for (int i = 0; i < m; ++i)
        {
            buf[(size_t) i] = 0.5f * (x[2 * i] + x[2 * i + 1]);
            energia += (double) buf[(size_t) i] * buf[(size_t) i];
        }
        const double f = fs / 2.0;
        if (std::sqrt (energia / m) < 0.003) return 0.0f;             // casi silencio

        const int minLag = (int) (f / 1400.0);
        const int maxLag = std::min ((int) (f / 55.0), m / 2);
        nsdf.assign ((size_t) maxLag + 2, 0.0f);
        float maximo = 0.0f;
        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            double ac = 0.0, e = 0.0;
            for (int i = 0; i < m - lag; ++i)
            {
                const double a = buf[(size_t) i], b = buf[(size_t) (i + lag)];
                ac += a * b;
                e  += a * a + b * b;
            }
            nsdf[(size_t) lag] = e > 0.0 ? (float) (2.0 * ac / e) : 0.0f;
            maximo = std::max (maximo, nsdf[(size_t) lag]);
        }
        if (maximo < 0.7f) return 0.0f;

        // Primer pico que llegue al 90 % del máximo: así no salta una octava.
        const float umbral = 0.9f * maximo;
        int lag = minLag;
        while (lag < maxLag && nsdf[(size_t) lag] < umbral) ++lag;
        while (lag < maxLag && nsdf[(size_t) lag + 1] > nsdf[(size_t) lag]) ++lag;

        const float y0 = nsdf[(size_t) std::max (lag - 1, 0)], y1 = nsdf[(size_t) lag], y2 = nsdf[(size_t) lag + 1];
        const float den = y0 - 2.0f * y1 + y2;
        const float desplaz = std::abs (den) > 1e-9f ? 0.5f * (y0 - y2) / den : 0.0f;
        return (float) (f / ((double) lag + desplaz));
    }

private:
    std::vector<float> buf, nsdf;
};

} // namespace afinador
