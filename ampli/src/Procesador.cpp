#include "Procesador.h"
#include "Editor.h"

Procesador::Procesador()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Entrada", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Salida",  juce::AudioChannelSet::stereo(), true)),
      parametros (*this, nullptr, "AMPLI", crearParametros())
{
    pEntrada  = parametros.getRawParameterValue ("entrada");
    pPuerta   = parametros.getRawParameterValue ("puerta");
    pCanal    = parametros.getRawParameterValue ("canal");
    pGanancia = parametros.getRawParameterValue ("ganancia");
    pGraves   = parametros.getRawParameterValue ("graves");
    pMedios   = parametros.getRawParameterValue ("medios");
    pAgudos   = parametros.getRawParameterValue ("agudos");
    pPantalla = parametros.getRawParameterValue ("pantalla");
    pVolumen  = parametros.getRawParameterValue ("volumen");
}

juce::AudioProcessorValueTreeState::ParameterLayout Procesador::crearParametros()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout capa;
    auto perilla = [] (const char* id, const char* nombre, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, nombre,
                                                      NormalisableRange<float> (0.0f, 10.0f, 0.01f), def);
    };

    capa.add (std::make_unique<AudioParameterChoice> (ParameterID { "entrada", 1 }, "Entrada",
                                                      StringArray { "Entrada 1 (guitarra)", "Entrada 2 (micro)" }, 0));
    capa.add (std::make_unique<AudioParameterFloat> (ParameterID { "puerta", 1 }, "Puerta",
                                                     NormalisableRange<float> (-80.0f, -20.0f, 0.1f), -65.0f,
                                                     AudioParameterFloatAttributes().withLabel ("dB")));
    capa.add (std::make_unique<AudioParameterChoice> (ParameterID { "canal", 1 }, "Canal",
                                                      StringArray { "Limpio", "Crunch", "Distorsion" }, 1));
    capa.add (perilla ("ganancia", "Ganancia", 5.0f));
    capa.add (perilla ("graves",   "Graves",   5.0f));
    capa.add (perilla ("medios",   "Medios",   5.0f));
    capa.add (perilla ("agudos",   "Agudos",   5.5f));
    capa.add (std::make_unique<AudioParameterBool> (ParameterID { "pantalla", 1 }, "Pantalla", true));
    capa.add (perilla ("volumen",  "Volumen",  5.0f));
    return capa;
}

ampli::Ajustes Procesador::leerAjustes() const
{
    ampli::Ajustes a;
    a.puertaDb = pPuerta->load();
    a.canal    = (ampli::Canal) juce::jlimit (0, 2, (int) pCanal->load());
    a.ganancia = pGanancia->load();
    a.graves   = pGraves->load();
    a.medios   = pMedios->load();
    a.agudos   = pAgudos->load();
    a.pantalla = pPantalla->load() > 0.5f;
    a.volumen  = pVolumen->load();
    return a;
}

void Procesador::ponerAjustes (const ampli::Ajustes& a)
{
    auto poner = [this] (const char* id, float valor)
    {
        if (auto* p = parametros.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (valor));
            p->endChangeGesture();
        }
    };
    poner ("canal", (float) (int) a.canal);
    poner ("ganancia", a.ganancia);
    poner ("graves", a.graves);
    poner ("medios", a.medios);
    poner ("agudos", a.agudos);
    poner ("puerta", a.puertaDb);
    poner ("pantalla", a.pantalla ? 1.0f : 0.0f);
    poner ("volumen", a.volumen);
}

bool Procesador::isBusesLayoutSupported (const BusesLayout& capas) const
{
    const auto salida = capas.getMainOutputChannelSet();
    if (salida != juce::AudioChannelSet::mono() && salida != juce::AudioChannelSet::stereo())
        return false;
    const auto entrada = capas.getMainInputChannelSet();
    return entrada == juce::AudioChannelSet::mono() || entrada == juce::AudioChannelSet::stereo();
}

void Procesador::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    mono.setSize (1, samplesPerBlock, false, true, true);
    cadena.preparar (sampleRate, samplesPerBlock);
    sinte.preparar (sampleRate);
    cadena.aplicarAjustes (leerAjustes(), true);
    setLatencySamples (cadena.latenciaMuestras());
}

void Procesador::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;
    const int n = buffer.getNumSamples();
    const int entradas = getTotalNumInputChannels();
    if (n == 0) return;
    if (mono.getNumSamples() < n) mono.setSize (1, n, false, false, true);   // por si el anfitrión cambia el bloque

    // Elegir el canal de la guitarra (en la Scarlett Solo: entrada 1 = izquierdo).
    int canalEntrada = (int) pEntrada->load();
    if (canalEntrada >= entradas) canalEntrada = 0;
    float* x = mono.getWritePointer (0);
    if (entradas > 0) juce::FloatVectorOperations::copy (x, buffer.getReadPointer (canalEntrada), n);
    else              juce::FloatVectorOperations::clear (x, n);

    const float picoEntrada = juce::FloatVectorOperations::findMaximum (x, n);
    const float valleEntrada = juce::FloatVectorOperations::findMinimum (x, n);
    const float picoIn = juce::jmax (picoEntrada, -valleEntrada);
    nivelEntrada.store (juce::jmax (picoIn, nivelEntrada.load() * 0.9f));
    if (picoIn > 0.99f) saturaEntrada.store (true);

    // Copia para el afinador (la señal de la guitarra tal cual, antes del ampli).
    {
        int pos = posAnillo.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            anillo[(size_t) pos] = x[i];
            pos = (pos + 1) & (tamAnillo - 1);
        }
        posAnillo.store (pos, std::memory_order_release);
    }
    const int64_t inicioBloque = totalEntrada.load (std::memory_order_relaxed);
    totalEntrada.store (inicioBloque + n, std::memory_order_release);

    cadena.aplicarAjustes (leerAjustes());
    cadena.procesar (x, n);
    if (silenciarSalida.load()) juce::FloatVectorOperations::clear (x, n);

    for (int c = 0; c < buffer.getNumChannels(); ++c)
        buffer.copyFrom (c, 0, x, n);
    sinte.render (buffer, inicioBloque);             // metrónomo y notas de los problemas de oído

    const auto rango = juce::FloatVectorOperations::findMinAndMax (x, n);
    const float picoOut = juce::jmax (rango.getEnd(), -rango.getStart());
    nivelSalida.store (juce::jmax (picoOut, nivelSalida.load() * 0.9f));
}

void Procesador::copiarUltimas (float* destino, int n) const
{
    n = juce::jmin (n, tamAnillo);
    const int fin = posAnillo.load (std::memory_order_acquire);
    int pos = (fin - n + tamAnillo) & (tamAnillo - 1);
    for (int i = 0; i < n; ++i)
    {
        destino[i] = anillo[(size_t) pos];
        pos = (pos + 1) & (tamAnillo - 1);
    }
}

void Procesador::leerDesde (int64_t desde, float* destino, int n) const
{
    // El anillo guarda las últimas tamAnillo muestras; la muestra absoluta k está en k % tamAnillo.
    for (int i = 0; i < n; ++i)
        destino[i] = anillo[(size_t) ((desde + i) & (tamAnillo - 1))];
}

void Procesador::getStateInformation (juce::MemoryBlock& destino)
{
    if (auto xml = parametros.copyState().createXml())
        copyXmlToBinary (*xml, destino);
}

void Procesador::setStateInformation (const void* datos, int tam)
{
    if (auto xml = getXmlFromBinary (datos, tam))
        if (xml->hasTagName (parametros.state.getType()))
            parametros.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* Procesador::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Procesador(); }
