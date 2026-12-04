#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Procesador.h"
#include "Afinador.h"
#include "Aspecto.h"

// Panel del afinador: elige afinación (estándar, drop D…), la referencia del La y si silenciar el ampli mientras afinas.
class PanelAfinador : public juce::Component, private juce::Timer
{
public:
    explicit PanelAfinador (Procesador&);
    ~PanelAfinador() override;

    std::function<void()> alCerrar;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void guardarAjustes();
    const afinador::Afinacion& afinacionActual() const;

    Procesador& proc;
    afinador::Detector detector;
    std::vector<float> ventana = std::vector<float> (4096);

    juce::ComboBox selector;
    juce::Slider la { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Label etiquetaLa;
    juce::ToggleButton silenciar;
    juce::TextButton cerrar;

    // Lectura actual (suavizada) y memoria corta para que no parpadee.
    float hz = 0.0f;
    float ultimas[5] {};
    int numUltimas = 0;
    int sinSenal = 100;

    juce::Rectangle<int> zonaNota, zonaDial, zonaCuerdas;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelAfinador)
};
