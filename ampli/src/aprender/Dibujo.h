#pragma once
// Dibujos de los problemas: tabs, diagramas de acordes y mástil (como en la web, con el aspecto de papel y tinta).
#include <juce_gui_basics/juce_gui_basics.h>

namespace dibujo
{
/** Tamaño que ocupa una tab de esas líneas. */
juce::Rectangle<int> tamTab (const juce::StringArray& lineas);
void tab (juce::Graphics&, juce::Point<int> origen, const juce::StringArray& lineas);

juce::Rectangle<int> tamAcorde (const juce::String& nombre);
void acorde (juce::Graphics&, juce::Point<int> origen, const juce::String& nombre, const juce::String& trastes, int cejilla);

struct Marca { int cuerda, traste; juce::String texto; };
juce::Rectangle<int> tamMastil();
void mastil (juce::Graphics&, juce::Point<int> origen, int cuerdaResaltada, const std::vector<Marca>& marcas);

/** Altura que necesita un texto con ese ancho (para maquetar párrafos). */
int altoTexto (const juce::String& texto, const juce::Font& letra, int ancho);
}
