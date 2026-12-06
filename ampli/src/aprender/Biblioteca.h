#pragma once
// Problemas, clases y progreso. Los problemas y las clases salen de los JSON de aprender/ (los mismos que usa la web),
// metidos dentro del .exe al compilar. El progreso se guarda en %APPDATA%\Ampli\progreso.json.
#include "Comprobar.h"
#include <deque>
#include <map>
#include <set>

namespace aprender
{

struct Tema { const char* id; const char* nombre; };
inline const std::vector<Tema>& temas()
{
    static const std::vector<Tema> t {
        { "mastil", "Notas del mástil" }, { "acordes", "Acordes" }, { "escalas", "Escalas" }, { "frases", "Riffs y frases" },
        { "tecnica", "Técnica" }, { "ritmo", "Ritmo" }, { "oido", "Oído" } };
    return t;
}
inline juce::String nombreTema (const juce::String& id)
{
    for (auto& t : temas()) if (id == t.id) return juce::String::fromUTF8 (t.nombre);
    return id;
}

struct AcordeDibujo { juce::String nombre, trastes; int cejilla = 0; };
struct TabDibujo { juce::String titulo; juce::StringArray lineas; };

struct Clase
{
    juce::String id, tema, titulo;
    int orden = 1;
    juce::StringArray texto;
    std::vector<AcordeDibujo> acordes;
    std::vector<TabDibujo> tabs;
    juce::Array<juce::var> problemas;      // id (texto) o {"generador": …}
};

// ---------- Progreso ----------
struct Progreso
{
    std::map<juce::String, int> puntos;
    std::deque<juce::String> recientes;
    int racha = 0, mejorRacha = 0, contrarreloj = 0;
    std::set<juce::String> clasesHechas;
    std::map<juce::String, int> records;      // mejor tempo (bpm) por problema
    juce::File archivo;

    static juce::File porDefecto()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Ampli").getChildFile ("progreso.json");
    }

    void cargar (juce::File f = porDefecto())
    {
        archivo = f;
        for (auto& t : temas()) puntos[t.id] = 800;
        auto v = juce::JSON::parse (archivo);
        if (! v.isObject()) return;
        if (auto* o = v["puntos"].getDynamicObject())
            for (auto& p : o->getProperties()) puntos[p.name.toString()] = (int) p.value;
        if (auto* a = v["recientes"].getArray()) for (auto& x : *a) recientes.push_back (x.toString());
        if (auto* a = v["clases"].getArray()) for (auto& x : *a) clasesHechas.insert (x.toString());
        if (auto* o = v["records"].getDynamicObject())
            for (auto& p : o->getProperties()) records[p.name.toString()] = (int) p.value;
        racha = (int) v.getProperty ("racha", 0);
        mejorRacha = (int) v.getProperty ("mejorRacha", 0);
        contrarreloj = (int) v.getProperty ("contrarreloj", 0);
    }

    void guardar() const
    {
        auto* o = new juce::DynamicObject();
        auto* pts = new juce::DynamicObject();
        for (auto& [k, v] : puntos) pts->setProperty (k, v);
        o->setProperty ("puntos", juce::var (pts));
        juce::Array<juce::var> rec, cl;
        for (auto& r : recientes) rec.add (r);
        for (auto& c : clasesHechas) cl.add (c);
        auto* rc = new juce::DynamicObject();
        for (auto& [k, v] : records) rc->setProperty (k, v);
        o->setProperty ("records", juce::var (rc));
        o->setProperty ("recientes", rec);
        o->setProperty ("clases", cl);
        o->setProperty ("racha", racha);
        o->setProperty ("mejorRacha", mejorRacha);
        o->setProperty ("contrarreloj", contrarreloj);
        archivo.getParentDirectory().createDirectory();
        archivo.replaceWithText (juce::JSON::toString (juce::var (o)));
    }

    int global() const
    {
        int s = 0; for (auto& [k, v] : puntos) s += v;
        return puntos.empty() ? 800 : s / (int) puntos.size();
    }

    /** ELO tras el primer intento de un problema. Devuelve el cambio. */
    int puntuar (const Problema& p, bool bien)
    {
        auto& r = puntos[p.tema];
        if (r == 0) r = 800;
        const double esperado = 1.0 / (1.0 + std::pow (10.0, (p.dificultad - r) / 400.0));
        const int cambio = (int) std::lround (32.0 * ((bien ? 1.0 : 0.0) - esperado));
        r = std::max (100, r + cambio);
        recientes.push_back (p.id);
        while (recientes.size() > 15) recientes.pop_front();
        racha = bien ? racha + 1 : 0;
        mejorRacha = std::max (mejorRacha, racha);
        guardar();
        return cambio;
    }
};

// ---------- Biblioteca ----------
class Biblioteca
{
public:
    std::vector<Problema> problemas;
    std::vector<Clase> clases;

    /** Carga desde textos JSON: la lista de archivos de problemas (en orden) y clases.json. */
    void cargar (const juce::StringArray& jsonProblemas, const juce::String& jsonClases)
    {
        problemas.clear(); clases.clear();
        std::set<juce::String> vistos;
        for (auto& txt : jsonProblemas)
        {
            const auto datos = juce::JSON::parse (txt);          // guardado en una variable: getArray() apunta dentro
            if (auto* lista = datos.getArray())
                for (auto& v : *lista)
                {
                    auto p = Problema::desdeVar (v);
                    if (p.id.isNotEmpty() && p.tipo != Tipo::desconocido && vistos.insert (p.id).second) problemas.push_back (p);
                }
        }
        const auto datosClases = juce::JSON::parse (jsonClases);
        if (auto* lista = datosClases.getArray())
            for (auto& v : *lista)
            {
                Clase c;
                c.id = v["id"].toString(); c.tema = v["tema"].toString(); c.titulo = v["titulo"].toString();
                c.orden = (int) v.getProperty ("orden", 1);
                if (auto* t = v["texto"].getArray()) for (auto& x : *t) c.texto.add (x.toString());
                if (auto* a = v["acordes"].getArray())
                    for (auto& x : *a) c.acordes.push_back ({ x["nombre"].toString(), x["trastes"].toString(), (int) x.getProperty ("cejilla", 0) });
                if (auto* a = v["tabs"].getArray())
                    for (auto& x : *a)
                    {
                        TabDibujo td; td.titulo = x["titulo"].toString();
                        if (auto* l = x["lineas"].getArray()) for (auto& y : *l) td.lineas.add (y.toString());
                        c.tabs.push_back (td);
                    }
                if (auto* a = v["problemas"].getArray()) c.problemas = *a;
                clases.push_back (c);
            }
    }

    std::optional<Problema> buscar (const juce::var& ref)
    {
        if (ref.isString())
        {
            for (auto& p : problemas) if (p.id == ref.toString()) return p;
            return std::nullopt;
        }
        const auto g = ref["generador"].toString();
        if (g == "mastil") return generarMastil ((int) ref.getProperty ("cuerda", 0), (bool) ref.getProperty ("naturales", false), (int) ref.getProperty ("trasteMax", 12));
        if (g == "oido") return generarOido ((int) ref.getProperty ("notas", 1));
        return std::nullopt;
    }

    Problema generarMastil (int cuerda = 0, bool naturales = false, int trasteMax = 12)
    {
        static const int nat[] { 0, 2, 4, 5, 7, 9, 11 };
        auto esNatural = [] (int pc) { for (int x : nat) if (x == pc) return true; return false; };
        Problema p;
        for (int intento = 0; intento < 100; ++intento)
        {
            const int c = cuerda > 0 ? cuerda : 1 + rnd.nextInt (6);
            const int t = rnd.nextInt (trasteMax + 1);
            const int midi = aireCuerda (c) + t, pc = claseDe (midi);
            if (naturales && ! esNatural (pc)) continue;
            p.id = "gen-mastil-" + juce::String (c) + "-" + juce::String (t);
            p.tipo = Tipo::nota; p.tema = "mastil"; p.generado = true;
            p.dificultad = 550 + (t > 5 ? 200 : 0) + (t > 9 ? 100 : 0) + (esNatural (pc) ? 0 : 150) + ((c >= 2 && c <= 4) ? 100 : 0);
            p.titulo = "Encuentra el " + nombreNota (midi);
            p.enunciado = "Toca un " + nombreNota (midi) + juce::String::fromUTF8 (" en la ") + juce::String (c)
                        + juce::String::fromUTF8 (".ª cuerda (entre el traste 0 y el ") + juce::String (trasteMax) + ").";
            p.cuerda = c; p.claseNota = pc;
            p.pista = juce::String::fromUTF8 ("Cuenta desde la cuerda al aire: cada traste sube medio tono (Mi-Fa y Si-Do están pegadas).");
            p.preparar();
            break;
        }
        return p;
    }

    Problema generarOido (int notas = 1)
    {
        std::vector<int> posibles;
        for (int c : { 4, 3, 2, 1 }) for (int t = 0; t <= 5; ++t) posibles.push_back (aireCuerda (c) + t);
        int actual = posibles[(size_t) (4 + rnd.nextInt (16))];
        Problema p;
        p.midis = { actual };
        for (int k = 1; k < notas; ++k)
        {
            std::vector<int> cerca;
            for (int m : posibles) if (m != actual && std::abs (m - actual) <= 5) cerca.push_back (m);
            actual = cerca[(size_t) rnd.nextInt ((int) cerca.size())];
            p.midis.push_back (actual);
        }
        p.id = "gen-oido"; for (int m : p.midis) p.id << "-" << m;
        p.tipo = Tipo::oido; p.tema = "oido"; p.generado = true;
        p.dificultad = notas == 1 ? 900 : notas == 2 ? 1150 : 1350;
        p.titulo = notas == 1 ? juce::String ("Repite la nota") : "Repite las " + juce::String (notas) + " notas";
        p.enunciado = notas == 1 ? juce::String::fromUTF8 ("Escucha la nota y tócala en la guitarra (vale en cualquier octava).")
                                 : "Escucha las " + juce::String (notas) + juce::String::fromUTF8 (" notas y tócalas en el mismo orden.");
        p.octavaLibre = notas == 1;
        p.pista = juce::String::fromUTF8 ("Toca una cuerda al aire y escucha si la nota es más aguda o más grave; ve acercándote traste a traste.");
        return p;
    }

    /** Siguiente problema del tema («todos» = cualquiera), cerca de tu nivel y que no hayas visto hace poco. */
    Problema elegirSiguiente (const Progreso& pr, const juce::String& tema)
    {
        auto entra = [&] (const juce::String& t) { return tema == "todos" || tema == t; };
        auto puntosDe = [&] (const juce::String& t) { auto it = pr.puntos.find (t); return it == pr.puntos.end() ? 800 : it->second; };
        std::vector<Problema> candidatos;
        for (auto& p : problemas)
            if (entra (p.tema) && std::find (pr.recientes.begin(), pr.recientes.end(), p.id) == pr.recientes.end())
                candidatos.push_back (p);
        for (int k = 0; k < 6; ++k)
        {
            if (entra ("mastil")) candidatos.push_back (generarMastil (0, puntosDe ("mastil") < 900, puntosDe ("mastil") < 1000 ? 5 : 12));
            if (entra ("oido")) candidatos.push_back (generarOido (puntosDe ("oido") < 1000 ? 1 : puntosDe ("oido") < 1250 ? 2 : 3));
        }
        if (candidatos.empty())
            for (auto& p : problemas) if (entra (p.tema)) candidatos.push_back (p);
        if (candidatos.empty()) return generarMastil();
        std::vector<double> pesos;
        double total = 0;
        for (auto& p : candidatos)
        {
            const double objetivo = puntosDe (p.tema) + 50;
            pesos.push_back (std::exp (-std::pow ((p.dificultad - objetivo) / 180.0, 2.0)) + 1e-6);
            total += pesos.back();
        }
        double r = rnd.nextDouble() * total;
        for (size_t i = 0; i < candidatos.size(); ++i) { r -= pesos[i]; if (r <= 0) return candidatos[i]; }
        return candidatos.back();
    }

    bool claseAbierta (const Clase& c, const Progreso& pr) const
    {
        if (c.orden <= 1) return true;
        for (auto& o : clases) if (o.tema == c.tema && o.orden == c.orden - 1) return pr.clasesHechas.count (o.id) > 0;
        return true;
    }

private:
    juce::Random rnd;
};

} // namespace aprender
