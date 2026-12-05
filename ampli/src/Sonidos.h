#pragma once
#include <juce_core/juce_core.h>
#include "Cadena.h"

// Biblioteca de sonidos: unos de fábrica por estilo y los que guarda el usuario.
// Los del usuario van a un XML en la carpeta de datos del usuario (en Windows: %APPDATA%\Ampli\sonidos.xml).
namespace sonidos
{

struct Sonido
{
    juce::String nombre;
    ampli::Ajustes ajustes;
    bool deFabrica = false;
};

inline const juce::StringArray& estilos()
{
    static const juce::StringArray lista { "Limpio", "Blues", "Rock", "Hard rock", "Metal" };
    return lista;
}

inline ampli::Ajustes hacer (ampli::Canal c, float g, float gr, float me, float ag, float puerta, float vol = 5.0f)
{
    ampli::Ajustes a;
    a.canal = c; a.ganancia = g; a.graves = gr; a.medios = me; a.agudos = ag;
    a.puertaDb = puerta; a.pantalla = true; a.volumen = vol;
    return a;
}

// Sonidos de fábrica: puntos de partida para ajustar a oído.
inline std::vector<Sonido> deFabrica (const juce::String& estilo)
{
    using C = ampli::Canal;
    auto s = [] (const char* n, ampli::Ajustes a) { return Sonido { juce::String::fromUTF8 (n), a, true }; };
    if (estilo == "Limpio")
        return { s ("Cristalino",            hacer (C::limpio, 3.0f, 5.0f, 4.5f, 7.0f, -80.0f)),
                 s ("Cálido (jazz)",         hacer (C::limpio, 3.0f, 6.0f, 5.0f, 3.5f, -80.0f)),
                 s ("Funk",                  hacer (C::limpio, 4.5f, 4.0f, 6.0f, 7.0f, -80.0f)) };
    if (estilo == "Blues")
        return { s ("Blues suave",           hacer (C::crunch, 2.5f, 5.0f, 6.0f, 5.0f, -80.0f)),
                 s ("Blues sucio",           hacer (C::crunch, 5.0f, 5.5f, 6.5f, 5.5f, -75.0f)) };
    if (estilo == "Rock")
        return { s ("Rock clásico",          hacer (C::crunch, 7.0f, 5.0f, 6.5f, 6.0f, -70.0f)),
                 s ("Estilo AC/DC",          hacer (C::crunch, 5.0f, 4.0f, 7.0f, 6.5f, -75.0f)),
                 s ("Indie",                 hacer (C::crunch, 4.0f, 4.5f, 6.0f, 7.0f, -80.0f)) };
    if (estilo == "Hard rock")
        return { s ("Hard rock",             hacer (C::distorsion, 4.0f, 5.5f, 6.0f, 6.0f, -65.0f)),
                 s ("Solos con sustain",     hacer (C::distorsion, 6.0f, 5.0f, 6.5f, 6.0f, -65.0f)) };
    if (estilo == "Metal")
        return { s ("Metal clásico (80s)",   hacer (C::distorsion, 7.0f, 6.0f, 4.5f, 6.5f, -58.0f)),
                 s ("Metal moderno",         hacer (C::distorsion, 8.5f, 6.0f, 3.5f, 6.5f, -55.0f)),
                 s ("Nu metal",              hacer (C::distorsion, 8.0f, 6.5f, 3.0f, 6.0f, -52.0f)) };
    return {};
}

inline bool parecidos (const ampli::Ajustes& a, const ampli::Ajustes& b)
{
    auto cerca = [] (float x, float y) { return std::abs (x - y) < 0.02f; };
    return a.canal == b.canal && a.pantalla == b.pantalla && cerca (a.ganancia, b.ganancia)
        && cerca (a.graves, b.graves) && cerca (a.medios, b.medios) && cerca (a.agudos, b.agudos)
        && std::abs (a.puertaDb - b.puertaDb) < 0.2f && cerca (a.volumen, b.volumen);
}

class Biblioteca
{
public:
    explicit Biblioteca (juce::File archivoXml = porDefecto()) : archivo (std::move (archivoXml)) { cargar(); }

    static juce::File porDefecto()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Ampli").getChildFile ("sonidos.xml");
    }

    // Sonidos del usuario de un estilo, en el orden en que se guardaron.
    std::vector<Sonido> delUsuario (const juce::String& estilo) const
    {
        std::vector<Sonido> v;
        for (auto& [e, s] : usuario) if (e == estilo) v.push_back (s);
        return v;
    }

    std::vector<Sonido> todos (const juce::String& estilo) const
    {
        auto v = deFabrica (estilo);
        for (auto& s : delUsuario (estilo)) v.push_back (s);
        return v;
    }

    bool existe (const juce::String& estilo, const juce::String& nombre) const
    {
        for (auto& [e, s] : usuario) if (e == estilo && s.nombre == nombre) return true;
        return false;
    }

    // Guarda (o sobrescribe si ya hay uno con ese nombre en ese estilo).
    bool guardar (const juce::String& estilo, const juce::String& nombre, const ampli::Ajustes& a)
    {
        for (auto& [e, s] : usuario)
            if (e == estilo && s.nombre == nombre) { s.ajustes = a; return escribir(); }
        usuario.push_back ({ estilo, Sonido { nombre, a, false } });
        return escribir();
    }

    bool borrar (const juce::String& estilo, const juce::String& nombre)
    {
        usuario.erase (std::remove_if (usuario.begin(), usuario.end(),
                                       [&] (auto& p) { return p.first == estilo && p.second.nombre == nombre; }),
                       usuario.end());
        return escribir();
    }

    const juce::File& ruta() const { return archivo; }

private:
    void cargar()
    {
        usuario.clear();
        auto xml = juce::XmlDocument::parse (archivo);
        if (xml == nullptr || ! xml->hasTagName ("SONIDOS")) return;
        for (auto* e : xml->getChildWithTagNameIterator ("SONIDO"))
        {
            ampli::Ajustes a;
            a.canal    = (ampli::Canal) juce::jlimit (0, 2, e->getIntAttribute ("canal", 1));
            a.ganancia = (float) e->getDoubleAttribute ("ganancia", 5.0);
            a.graves   = (float) e->getDoubleAttribute ("graves", 5.0);
            a.medios   = (float) e->getDoubleAttribute ("medios", 5.0);
            a.agudos   = (float) e->getDoubleAttribute ("agudos", 5.0);
            a.puertaDb = (float) e->getDoubleAttribute ("puerta", -65.0);
            a.pantalla = e->getBoolAttribute ("pantalla", true);
            a.volumen  = (float) e->getDoubleAttribute ("volumen", 5.0);
            usuario.push_back ({ e->getStringAttribute ("estilo"), Sonido { e->getStringAttribute ("nombre"), a, false } });
        }
    }

    bool escribir() const
    {
        juce::XmlElement raiz ("SONIDOS");
        for (auto& [estilo, s] : usuario)
        {
            auto* e = raiz.createNewChildElement ("SONIDO");
            e->setAttribute ("estilo", estilo);
            e->setAttribute ("nombre", s.nombre);
            e->setAttribute ("canal", (int) s.ajustes.canal);
            e->setAttribute ("ganancia", s.ajustes.ganancia);
            e->setAttribute ("graves", s.ajustes.graves);
            e->setAttribute ("medios", s.ajustes.medios);
            e->setAttribute ("agudos", s.ajustes.agudos);
            e->setAttribute ("puerta", s.ajustes.puertaDb);
            e->setAttribute ("pantalla", s.ajustes.pantalla);
            e->setAttribute ("volumen", s.ajustes.volumen);
        }
        archivo.getParentDirectory().createDirectory();
        return raiz.writeTo (archivo);
    }

    juce::File archivo;
    std::vector<std::pair<juce::String, Sonido>> usuario;
};

} // namespace sonidos
