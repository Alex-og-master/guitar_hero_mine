#pragma once
// Guitarra sintética para las pruebas (igual que aprender/pruebas/sintetico.mjs).
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace sintetico
{
constexpr double FS = 48000.0;

struct Rng { uint32_t s; double operator()() { s = s * 1664525u + 1013904223u; return s / 4294967296.0; } };

inline std::vector<float> vacio (double segundos) { return std::vector<float> ((size_t) std::lround (segundos * FS), 0.0f); }

/** Nota pulsada con armónicos que decaen y golpe de púa. curva(t) da la altura en MIDI (para bends y ligados). */
inline void nota (std::vector<float>& salida, double inicio, double dur, std::function<double (double)> curva,
                  double amp = 0.25, bool pua = true, uint32_t semilla = 1)
{
    Rng r { semilla };
    const double pesos[8] { 1, 0.8, 0.55, 0.35, 0.25, 0.15, 0.1, 0.06 };
    double fases[8], acum[8] {};
    for (auto& f : fases) f = r() * 6.283185307;
    const size_t i0 = (size_t) std::lround (inicio * FS), n = (size_t) std::lround (dur * FS);
    for (size_t i = 0; i < n && i0 + i < salida.size(); ++i)
    {
        const double t = i / FS;
        const double f0 = 440.0 * std::pow (2.0, (curva (t) - 69.0) / 12.0);
        double v = 0;
        for (int h = 0; h < 8; ++h)
        {
            acum[h] += 2 * 3.14159265358979 * f0 * (h + 1) / FS;
            if (f0 * (h + 1) < FS / 2) v += pesos[h] * std::exp (-t * (1.2 + h * 0.6)) * std::sin (acum[h] + fases[h]);
        }
        const double ataque = std::min (1.0, t / 0.003);
        const double golpe = pua && t < 0.006 ? (r() * 2 - 1) * 0.5 * (1 - t / 0.006) : 0.0;
        const double final = i > n - 480 ? (double) (n - i) / 480.0 : 1.0;
        salida[i0 + i] += (float) (amp * (v * ataque + golpe) * final);
    }
}
inline void nota (std::vector<float>& s, double inicio, double dur, double midi, double amp = 0.25, uint32_t semilla = 1)
{
    nota (s, inicio, dur, [midi] (double) { return midi; }, amp, true, semilla);
}

inline void ruido (std::vector<float>& s, double nivel = 0.001, uint32_t semilla = 9)
{
    Rng r { semilla };
    for (auto& x : s) x += (float) ((r() * 2 - 1) * nivel);
}
}
