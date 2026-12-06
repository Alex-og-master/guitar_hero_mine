#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Cadena.h"
#include "aprender/Motor.h"

class Procesador : public juce::AudioProcessor
{
public:
    Procesador();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ampli"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState parametros;

    // Leer y poner todos los ajustes de golpe (para los sonidos guardados).
    ampli::Ajustes leerAjustes() const;
    void ponerAjustes (const ampli::Ajustes&);

    // Para los medidores de la interfaz (pico, 0..1), se leen desde el hilo de la interfaz.
    std::atomic<float> nivelEntrada { 0.0f }, nivelSalida { 0.0f };
    std::atomic<bool> saturaEntrada { false };

    // Afinador: el hilo de audio guarda la entrada sin procesar en un anillo; la interfaz copia lo último.
    void copiarUltimas (float* destino, int n) const;
    std::atomic<bool> silenciarSalida { false };    // «silenciar mientras afino»

    // Aprender: la entrada se cuenta en muestras absolutas para que el análisis y el metrónomo compartan reloj.
    int64_t muestrasTotales() const { return totalEntrada.load (std::memory_order_acquire); }
    void leerDesde (int64_t desde, float* destino, int n) const;
    aprender::Sinte sinte;                          // guitarra sintética y clics, mezclados en la salida
    std::atomic<double> latenciaDispositivo { 0.0 };  // entrada + salida (s), la pone la ventana en el programa suelto

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout crearParametros();

    ampli::Cadena cadena;
    juce::AudioBuffer<float> mono;

    static constexpr int tamAnillo = 16384;          // potencia de 2
    std::vector<float> anillo = std::vector<float> ((size_t) tamAnillo, 0.0f);
    std::atomic<int> posAnillo { 0 };
    std::atomic<int64_t> totalEntrada { 0 };

    std::atomic<float>* pEntrada; std::atomic<float>* pPuerta; std::atomic<float>* pCanal;
    std::atomic<float>* pGanancia; std::atomic<float>* pGraves; std::atomic<float>* pMedios;
    std::atomic<float>* pAgudos; std::atomic<float>* pPantalla; std::atomic<float>* pVolumen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Procesador)
};
