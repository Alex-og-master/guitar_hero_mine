#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <climits>
#include "../Procesador.h"
#include "../Aspecto.h"
#include "Biblioteca.h"
#include "Motor.h"

namespace aprender
{

/** Un problema en pantalla: lo dibuja, escucha la guitarra y lo corrige. */
class VistaProblema : public juce::Component
{
public:
    struct Opciones
    {
        std::function<int (bool bien, bool primero)> alResultado;   // devuelve el cambio de puntos (o INT_MIN si no cuenta)
        std::function<void()> alSiguiente;
        juce::String textoSiguiente { "Siguiente" };
        bool soloSiguienteSiBien = false;
    };

    VistaProblema (Procesador&, const Problema&, Opciones);
    ~VistaProblema() override;

    void evento (const Evento&);
    void tick();
    int altoNecesario (int ancho);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void empezar();
    void decidir (const Resultado&);
    void tocarNotas (const std::vector<int>& midis, double paso, bool junto);
    void empezarRitmo();
    void maquetar (int ancho);
    double ahora() const;

    Procesador& proc;
    Problema p;
    Opciones op;
    std::unique_ptr<Comprobador> comp;
    bool primero = true, solucion = false, verPista = false, decidido = false;
    Resultado mostrado;
    int cambio = INT_MIN;
    struct Chip { juce::String texto; bool mal; };
    std::vector<Chip> chips;
    double nivel = 0, semisBend = -1, acordePendiente = -1;
    struct { bool activo = false; std::vector<double> esperados; double inicio = 0, fin = 0, corchea = 0; int casilla = -1; int compas = 0; } ritmo;
    bool metronomo = false;

    juce::TextButton escuchar { juce::String::fromUTF8 ("▶ Escuchar") }, oir { juce::String::fromUTF8 ("Oír cómo suena") },
                     botonMetro { juce::String::fromUTF8 ("Metrónomo") }, pista { "Pista" }, empezarRitmoBoton { juce::String::fromUTF8 ("▶ Empezar") },
                     otraVez { "Otra vez" }, verSolucion { juce::String::fromUTF8 ("Ver solución") }, siguiente;

    juce::Rectangle<int> rCab, rTitulo, rEnunciado, rVisual, rBotones, rPista, rVivo, rResultado, rBotonesResultado;
    int anchoMaquetado = -1;
};

/** Lista de clases o una clase (texto, acordes, tabs y sus problemas uno detrás de otro). */
class VistaClases;

class PanelAprender : public juce::Component, private juce::Timer
{
public:
    explicit PanelAprender (Procesador&);
    ~PanelAprender() override;

    std::function<void()> alCerrar;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    // Para las vistas
    void abrirClase (const juce::String& id);
    void mostrarClases();
    void mostrarProblemas();
    Biblioteca biblioteca;
    Progreso progreso;
    Procesador& proc;
    void actualizarMarcador();

private:
    void timerCallback() override;
    void siguienteProblema();
    void ponerContenido (std::unique_ptr<juce::Component>);
    void empezarContrarreloj();
    void ajustarContenido();

    HiloEscucha hilo;
    juce::TextButton botonProblemas { "Problemas" }, botonClases { "Clases" }, botonCerrar { "Cerrar" },
                     botonContrarreloj { juce::String::fromUTF8 ("Contrarreloj 3 min") };
    juce::ComboBox tema;
    juce::Label marcador, reloj;
    juce::Viewport vista;
    std::unique_ptr<juce::Component> contenido;
    VistaProblema* problemaActual = nullptr;
    juce::String temaElegido { "todos" };
    double finContrarreloj = 0;
    int aciertosContrarreloj = 0;
    bool enClases = false;

    friend class VistaClases;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelAprender)
};

} // namespace aprender
