#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Procesador.h"
#include "Aspecto.h"
#include "PanelAfinador.h"
#include "Sonidos.h"
#include "aprender/PanelAprender.h"

class Medidor : public juce::Component
{
public:
    void poner (float pico) { nivel = pico; repaint(); }
    void paint (juce::Graphics&) override;
private:
    float nivel = 0.0f;
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Procesador&);
    ~Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void usarScarlett();
    void abrirAjustesAudio();
    juce::String textoLatencia() const;
    bool esPrograma() const;

    struct Perilla
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label etiqueta;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> enlace;
    };
    void prepararPerilla (Perilla&, const juce::String& id, const juce::String& texto);
    void colocarPerilla (Perilla&, juce::Rectangle<int>);

    Procesador& proc;
    AspectoTinta aspecto;

    Perilla puerta, ganancia, graves, medios, agudos, volumen;
    juce::ComboBox entrada;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> enlaceEntrada;
    juce::TextButton botonesCanal[3];
    juce::ToggleButton pantalla { "Pantalla" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enlacePantalla;

    juce::TextButton botonScarlett { "Usar la Scarlett (ASIO)" };
    juce::TextButton botonAjustes  { "Ajustes de audio" };
    juce::TextButton botonAfinador { "Afinador" };
    juce::TextButton botonAprender { "Aprender" };
    std::unique_ptr<aprender::PanelAprender> panelAprender;
    void mostrarAprender (bool);
    juce::TextButton botonPantalla { "Pantalla completa" };
    void pantallaCompleta (bool);
    juce::Rectangle<int> limitesAntes;         // tamaño de la ventana antes de la pantalla completa
    PanelAfinador panelAfinador;
    void mostrarAfinador (bool);

    // Estilos y sonidos guardados
    sonidos::Biblioteca biblioteca;
    std::vector<sonidos::Sonido> listaSonidos;
    int sonidoCargado = -1;
    juce::Label etiquetaEstilo, etiquetaSonido, modificado;
    juce::ComboBox estilo, sonido;
    juce::TextButton botonGuardar { "Guardar" }, botonBorrar { "Borrar" };
    juce::String estiloActual() const;
    void rellenarSonidos (const juce::String& seleccionar = {});
    void elegirSonido();
    void guardarSonido();
    void borrarSonido();
    void pedirNombre (const juce::String& sugerido, std::function<void (juce::String)> alAceptar);
    void confirmar (const juce::String& titulo, const juce::String& texto, const juce::String& si, std::function<void()> alAceptar);
    juce::Label latencia, aviso, estado;
    Medidor medidorEntrada, medidorSalida;

    juce::Rectangle<int> cajaEntrada, cajaCanal, cajaTono, cajaSalida;
    int contadorSatura = 0;
    bool entradaDesmuteada = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
