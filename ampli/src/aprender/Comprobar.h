#pragma once
// Problemas y su corrección (versión C++ de aprender/comprobar.js).
#include "Analisis.h"

namespace aprender
{

enum class Tipo { nota, secuencia, bend, oido, acorde, ritmo, desconocido };

struct Problema
{
    juce::String id, tema, titulo, enunciado, pista, explicacion, sonido;
    Tipo tipo = Tipo::desconocido;
    int dificultad = 800;
    bool generado = false;
    // nota / bend
    int cuerda = 0, traste = -1, semitonos = 0, claseNota = -1;
    // secuencia / oido
    juce::StringArray tab;
    std::vector<int> midis;
    bool octavaLibre = false;
    int bpm = 0, bpmMinimo = 0, notasPorTiempo = 1;
    // acorde
    int raiz = -1; bool menor = false; juce::String trastes; int cejilla = 0; bool deOido = false;
    // ritmo
    juce::StringArray patron; int compases = 2;

    static Tipo tipoDe (const juce::String& s)
    {
        if (s == "nota") return Tipo::nota;
        if (s == "secuencia") return Tipo::secuencia;
        if (s == "bend") return Tipo::bend;
        if (s == "oido") return Tipo::oido;
        if (s == "acorde") return Tipo::acorde;
        if (s == "ritmo") return Tipo::ritmo;
        return Tipo::desconocido;
    }

    /** Desde el JSON de los archivos de aprender/problemas. */
    static Problema desdeVar (const juce::var& v)
    {
        Problema p;
        p.id = v["id"].toString(); p.tema = v["tema"].toString(); p.titulo = v["titulo"].toString();
        p.enunciado = v["enunciado"].toString(); p.pista = v["pista"].toString(); p.explicacion = v["explicacion"].toString();
        p.sonido = v["sonido"].toString();
        p.tipo = tipoDe (v["tipo"].toString());
        p.dificultad = (int) v.getProperty ("dificultad", 800);
        if (auto* t = v["tab"].getArray()) for (auto& l : *t) p.tab.add (l.toString());
        if (auto* n = v["notas"].getArray()) for (auto& m : *n) p.midis.push_back ((int) m);
        p.octavaLibre = (bool) v.getProperty ("octavaLibre", false);
        p.bpm = (int) v.getProperty ("bpm", 0);
        p.bpmMinimo = (int) v.getProperty ("bpm_minimo", 0);
        p.notasPorTiempo = (int) v.getProperty ("notas_por_tiempo", 1);
        p.compases = (int) v.getProperty ("compases", 2);
        p.patron = juce::StringArray::fromTokens (v["patron"].toString(), " ", "");
        p.patron.removeEmptyStrings();
        const auto& o = v["objetivo"];
        if (o.isObject())
        {
            p.cuerda = (int) o.getProperty ("cuerda", 0);
            p.traste = o.hasProperty ("traste") ? (int) o["traste"] : -1;
            p.semitonos = (int) o.getProperty ("semitonos", 0);
            if (o.hasProperty ("nota")) p.claseNota = indiceNombre (o["nota"].toString());
            if (o.hasProperty ("raiz")) p.raiz = indiceNombre (o["raiz"].toString());
            p.menor = o["calidad"].toString() == "menor";
            p.trastes = o["trastes"].toString();
            p.cejilla = (int) o.getProperty ("cejilla", 0);
        }
        p.deOido = v["mostrar"].toString() == "oido";
        p.preparar();
        return p;
    }

    /** Calcula lo que hace falta para corregir (notas esperadas). */
    void preparar()
    {
        if (tipo == Tipo::nota && cuerda > 0)
        {
            if (traste < 0 && claseNota >= 0)
                for (int t = 0; t <= 12; ++t) if (claseDe (aireCuerda (cuerda) + t) == claseNota) { traste = t; break; }
            if (traste >= 0) midis = { aireCuerda (cuerda) + traste };
        }
        if ((tipo == Tipo::secuencia || tipo == Tipo::oido) && midis.empty())
            for (auto& n : notasDeTab (tab)) midis.push_back (n.midi);
        if (tipo == Tipo::bend) midis = { aireCuerda (cuerda) + traste };
    }

    /** Notas MIDI de un acorde dado por trastes ("x32010" o "x-10-12-…"), de la 6.ª a la 1.ª. */
    std::vector<int> midisAcorde() const
    {
        juce::StringArray partes;
        if (trastes.containsChar ('-')) partes = juce::StringArray::fromTokens (trastes, "-", "");
        else for (int i = 0; i < trastes.length(); ++i) partes.add (juce::String::charToString (trastes[i]));
        std::vector<int> v;
        for (int i = 0; i < partes.size() && i < 6; ++i)
            if (partes[i] != "x") v.push_back (aireCuerda (6 - i) + partes[i].getIntValue());
        return v;
    }
};

struct Resultado
{
    bool decidido = false, bien = false;
    juce::String mensaje;
    int fallo = -1;                       // índice de la nota que falló (secuencias)
    double ppm = 0;                       // tempo medido al completar una frase (notas por minuto / notas por tiempo)
    std::vector<std::optional<double>> erroresRitmo;
};

class Comprobador
{
public:
    Comprobador (const Problema& prob, double latenciaS) : p (prob), latencia (latenciaS) {}

    const Resultado& resultado() const { return res; }
    bool bendActivo() const { return bend.activo; }

    const Resultado& nota (const NotaOida& n)
    {
        if (res.decidido) return res;
        oidas.push_back (n);
        using T = Tipo;
        if (p.tipo == T::nota)
        {
            const bool vale = ! p.midis.empty() ? n.midi == p.midis[0] : claseDe (n.midi) == p.claseNota;
            if (vale) return fin (true, juce::String::fromUTF8 ("¡Bien! Eso es un ") + nombreCompleto (n.midi) + ".");
            juce::String pista = (! p.midis.empty() && claseDe (n.midi) == claseDe (p.midis[0]))
                ? juce::String::fromUTF8 (" Es la nota correcta, pero en otra octava: mira la cuerda.") : juce::String();
            return fin (false, "Has tocado " + nombreCompleto (n.midi) + "." + pista);
        }
        if (p.tipo == T::secuencia || p.tipo == T::oido)
        {
            const int i = (int) oidas.size() - 1;
            const int esperada = p.midis[(size_t) i];
            const bool igual = p.octavaLibre ? claseDe (n.midi - esperada) == 0 : n.midi == esperada;
            if (! igual)
            {
                if (n.legato) { oidas.pop_back(); return res; }       // nota de paso de un deslizado
                auto& r = fin (false, "La nota " + juce::String (i + 1) + " tenía que ser " + nombreCompleto (esperada)
                                      + " y ha sonado " + nombreCompleto (n.midi) + ".");
                res.fallo = i;
                return r;
            }
            if (oidas.size() == p.midis.size())
            {
                double ppm = 0;
                if (oidas.size() > 1)
                {
                    const double dur = std::max (0.05, oidas.back().t - oidas.front().t);
                    ppm = ((double) (oidas.size() - 1) / dur) * 60.0 / std::max (1, p.notasPorTiempo);
                    res.ppm = ppm;
                }
                if (p.bpmMinimo > 0 && oidas.size() > 1)
                {
                    if (ppm < p.bpmMinimo * 0.9)
                        return fin (false, "Todas las notas bien, pero a unos " + juce::String ((int) std::lround (ppm))
                                           + " bpm; el reto pide " + juce::String (p.bpmMinimo) + ".");
                }
                return fin (true, juce::String::fromUTF8 (p.tipo == T::oido ? "¡Bien sacada de oído!" : "¡Frase limpia, todas las notas bien!"));
            }
            return res;
        }
        if (p.tipo == T::bend && ! bend.activo)
        {
            if (n.midi == p.midis[0]) { bend = { true, (double) n.midi, 0, n.t }; return res; }
            return fin (false, "Para el bend, empieza en " + nombreCompleto (p.midis[0]) + " (cuerda " + juce::String (p.cuerda)
                               + ", traste " + juce::String (p.traste) + "); ha sonado " + nombreCompleto (n.midi) + ".");
        }
        return res;
    }

    /** Para los bends: cada cuadro de análisis. Devuelve los semitonos subidos (para el medidor) o -1. */
    double cuadro (const Cuadro& c)
    {
        if (res.decidido || p.tipo != Tipo::bend || ! bend.activo) return -1;
        const double objetivo = p.midis[0] + p.semitonos;
        double semis = -1;
        if (c.hz > 0 && c.claridad > 0.75)
        {
            const double m = hzAMidi (c.hz);
            semis = m - p.midis[0];
            bend.max = std::max (bend.max, m);
            if (std::abs (m - objetivo) <= 0.3) ++bend.enObjetivo; else bend.enObjetivo = 0;
            if (bend.enObjetivo >= 14) { fin (true, juce::String::fromUTF8 ("¡Bend afinado! Llegas a ") + nombreCompleto ((int) objetivo) + " y lo aguantas."); return semis; }
            if (m > objetivo + 0.6 && c.t - bend.inicio > 0.2)
            {
                fin (false, juce::String::fromUTF8 ("Te has pasado: has llegado a ") + juce::String ((int) std::lround ((m - p.midis[0]) * 100))
                            + " cents y eran " + juce::String (p.semitonos * 100) + ".");
                return semis;
            }
        }
        if (c.rms < 0.004 && c.t - bend.inicio > 0.3)
        {
            const int falta = (int) std::lround ((objetivo - bend.max) * 100);
            fin (false, falta > 0 ? juce::String::fromUTF8 ("Te has quedado corto: te faltaron unos ") + juce::String (falta) + " cents para llegar a " + nombreCompleto ((int) objetivo) + "."
                                  : juce::String::fromUTF8 ("Has llegado pero sin aguantar: sujeta el bend un momento arriba."));
        }
        return semis;
    }

    void golpe (const Golpe& g) { if (! res.decidido) golpes.push_back (g.t - latencia); }

    const Resultado& acorde (const Acorde& a)
    {
        if (res.decidido || p.tipo != Tipo::acorde) return res;
        if (a.raiz == p.raiz && a.menor == p.menor) return fin (true, juce::String::fromUTF8 ("¡Eso es un ") + a.nombre() + "!");
        return fin (false, juce::String::fromUTF8 ("Ha sonado más bien a ") + a.nombre() + juce::String::fromUTF8 (". Toca cuerda a cuerda para ver cuál no suena bien."));
    }

    const Resultado& cerrarRitmo (const std::vector<double>& esperados, double tolerancia = 0.065)
    {
        if (res.decidido || esperados.empty()) return res;
        std::vector<bool> usado (golpes.size(), false);
        std::vector<std::optional<double>> errores;
        for (double t : esperados)
        {
            int mejor = -1; double dMejor = 1e9;
            for (size_t k = 0; k < golpes.size(); ++k) if (! usado[k] && std::abs (golpes[k] - t) < dMejor) { dMejor = std::abs (golpes[k] - t); mejor = (int) k; }
            if (mejor < 0 || dMejor > 0.18) { errores.push_back (std::nullopt); continue; }
            usado[(size_t) mejor] = true;
            errores.push_back (golpes[(size_t) mejor] - t);
        }
        int sobran = 0;
        for (size_t k = 0; k < golpes.size(); ++k)
            if (! usado[k] && golpes[k] > esperados.front() - 0.15 && golpes[k] < esperados.back() + 0.15) ++sobran;
        int faltan = 0; double suma = 0, sumaAbs = 0; int buenos = 0;
        for (auto& e : errores) { if (! e) ++faltan; else { suma += *e; sumaAbs += std::abs (*e); ++buenos; } }
        const double media = buenos ? suma / buenos : 0, mediaAbs = buenos ? sumaAbs / buenos : 0;
        const juce::String tendencia = std::abs (media) < 0.015 ? juce::String ("justo en el pulso")
            : media < 0 ? "adelantado (" + juce::String ((int) std::lround (-media * 1000)) + " ms)"
                        : "retrasado (" + juce::String ((int) std::lround (media * 1000)) + " ms)";
        const auto plural = [] (int n, const char* s) { return juce::String (n) + " " + s + (n > 1 ? "s" : ""); };
        if (faltan) fin (false, "Faltaron " + plural (faltan, "golpe") + ". Vas " + tendencia + " de media.");
        else if (sobran) fin (false, "Sobraron " + plural (sobran, "golpe") + ": toca solo en las marcas.");
        else if (mediaAbs > tolerancia) fin (false, juce::String::fromUTF8 ("Todos los golpes, pero vas ") + tendencia + juce::String::fromUTF8 ("; desvío medio ") + juce::String ((int) std::lround (mediaAbs * 1000)) + " ms.");
        else fin (true, juce::String::fromUTF8 ("¡A tiempo! Desvío medio ") + juce::String ((int) std::lround (mediaAbs * 1000)) + " ms, " + tendencia + ".");
        res.erroresRitmo = errores;
        return res;
    }

private:
    const Resultado& fin (bool bien, const juce::String& m)
    {
        res.decidido = true; res.bien = bien; res.mensaje = m;
        return res;
    }

    Problema p;
    double latencia;
    Resultado res;
    std::vector<NotaOida> oidas;
    std::vector<double> golpes;
    struct { bool activo = false; double max = -1e9; int enObjetivo = 0; double inicio = 0; } bend;
};

} // namespace aprender
