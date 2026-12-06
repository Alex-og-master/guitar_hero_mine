#include "Dibujo.h"
#include "../Aspecto.h"

namespace dibujo
{
namespace
{
    juce::Font mono (float tam, bool negrita = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), tam, negrita ? juce::Font::bold : juce::Font::plain));
    }
    const juce::Colour papelClaro { 0xfffffaf0 };
    const juce::Colour lapiz { 0xff8a7e6d };
    const juce::Colour marron { 0xff5a4e40 };
}

int altoTexto (const juce::String& texto, const juce::Font& letra, int ancho)
{
    juce::AttributedString a;
    a.append (texto, letra);
    a.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout t;
    t.createLayout (a, (float) ancho);
    return (int) std::ceil (t.getHeight());
}

// ---------- Tab ----------
static constexpr int tabAnchoCol = 11, tabAlto = 16, tabMargen = 22, tabArriba = 14;

juce::Rectangle<int> tamTab (const juce::StringArray& lineas)
{
    int columnas = 0;
    for (auto& l : lineas) columnas = std::max (columnas, l.length() - 2);
    return { 0, 0, tabMargen + columnas * tabAnchoCol + 8, tabArriba * 2 + tabAlto * 5 };
}

void tab (juce::Graphics& g, juce::Point<int> o, const juce::StringArray& lineas)
{
    const auto r = tamTab (lineas).withPosition (o).toFloat();
    g.setColour (papelClaro); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (colores::tinta); g.drawRoundedRectangle (r, 4.0f, 1.5f);
    const float x0 = r.getX() + tabMargen, y0 = r.getY() + tabArriba;
    const float fin = r.getRight() - 6;
    for (int i = 0; i < 6 && i < lineas.size(); ++i)
    {
        const float y = y0 + i * tabAlto;
        g.setColour (marron); g.setFont (mono (11, true));
        g.drawText (lineas[i].substring (0, 1), juce::Rectangle<float> (r.getX() + 3, y - 7, 14, 14), juce::Justification::centredLeft);
        g.setColour (lapiz); g.drawLine (x0 - 4, y, fin, y, 1.0f);
    }
    g.setColour (colores::tinta);
    g.drawLine (x0 - 4, y0, x0 - 4, y0 + 5 * tabAlto, 1.5f);
    if (lineas.size() > 0)
    {
        const auto cuerpo = lineas[0].substring (2);
        for (int j = 0; j < cuerpo.length(); ++j)
            if (cuerpo[j] == '|') { const float x = x0 + j * tabAnchoCol + tabAnchoCol / 2.0f; g.drawLine (x, y0, x, y0 + 5 * tabAlto, 1.5f); }
    }
    for (int i = 0; i < 6 && i < lineas.size(); ++i)
    {
        const auto cuerpo = lineas[i].substring (2);
        const float y = y0 + i * tabAlto;
        for (int j = 0; j < cuerpo.length(); ++j)
        {
            const auto c = cuerpo[j];
            if (c == '-' || c == '|' || c == ' ') continue;
            juce::String token = juce::String::charToString (c);
            const bool numero = juce::CharacterFunctions::isDigit (c);
            if (numero) while (j + 1 < cuerpo.length() && juce::CharacterFunctions::isDigit (cuerpo[j + 1])) token << cuerpo[++j];
            const float cx = x0 + (j - token.length() + 1) * tabAnchoCol + token.length() * tabAnchoCol / 2.0f;
            const float w = numero ? 7.0f * token.length() + 5 : 9.0f;
            g.setColour (papelClaro); g.fillRect (cx - w / 2, y - 7, w, 14.0f);
            g.setColour (numero ? colores::tinta : juce::Colour (0xffa0522d));
            g.setFont (numero ? mono (13, true) : mono (12).italicised());
            g.drawText (token, juce::Rectangle<float> (cx - 12, y - 8, 24, 16), juce::Justification::centred);
        }
    }
}

// ---------- Acorde ----------
juce::Rectangle<int> tamAcorde (const juce::String& nombre)
{
    return { 0, 0, std::max (22 + 14 * 5 + 18, nombre.length() * 8 + 14), 40 + 18 * 4 + 10 };
}

void acorde (juce::Graphics& g, juce::Point<int> o, const juce::String& nombre, const juce::String& trastes, int cejilla)
{
    const auto caja = tamAcorde (nombre).withPosition (o).toFloat();
    g.setColour (papelClaro); g.fillRoundedRectangle (caja, 4.0f);
    g.setColour (colores::tinta); g.drawRoundedRectangle (caja, 4.0f, 1.5f);
    juce::StringArray partes;
    if (trastes.containsChar ('-')) partes = juce::StringArray::fromTokens (trastes, "-", "");
    else for (int i = 0; i < trastes.length(); ++i) partes.add (juce::String::charToString (trastes[i]));
    int maximo = 0, minimo = 99;
    for (auto& p : partes) if (p != "x" && p.getIntValue() > 0) { maximo = std::max (maximo, p.getIntValue()); minimo = std::min (minimo, p.getIntValue()); }
    const int base = maximo > 4 ? minimo : 1;
    const float sep = 14, trasteH = 18, y0 = caja.getY() + 40;
    const float x0 = caja.getX() + std::round ((caja.getWidth() - sep * 5) / 2) + 2;
    g.setFont (mono (13, true));
    g.drawText (nombre, juce::Rectangle<float> (caja.getX(), caja.getY() + 3, caja.getWidth(), 14), juce::Justification::centred);
    if (base == 1) g.fillRect (x0 - 1, y0 - 4, sep * 5 + 2, 4.0f);
    else { g.setFont (mono (11, true)); g.drawText (juce::String (base), juce::Rectangle<float> (x0 - 22, y0 + 4, 16, 12), juce::Justification::centredRight); }
    for (int f = 0; f <= 4; ++f) g.drawLine (x0, y0 + f * trasteH, x0 + sep * 5, y0 + f * trasteH, 1.2f);
    for (int s = 0; s < 6; ++s) g.drawLine (x0 + s * sep, y0, x0 + s * sep, y0 + 4 * trasteH, 1.2f);
    if (cejilla > 0)
    {
        int a = 9, b = -1;
        for (int s = 0; s < partes.size() && s < 6; ++s) if (partes[s] != "x" && partes[s].getIntValue() == cejilla) { a = std::min (a, s); b = std::max (b, s); }
        const int fila = cejilla - base;
        if (b >= 0 && fila >= 0 && fila < 4)
            g.fillRoundedRectangle (x0 + a * sep - 5, y0 + fila * trasteH + trasteH / 2 - 5, (b - a) * sep + 10, 10, 5);
    }
    for (int s = 0; s < partes.size() && s < 6; ++s)
    {
        const float x = x0 + s * sep;
        if (partes[s] == "x") { g.setFont (mono (13, true)); g.drawText (juce::String::fromUTF8 ("×"), juce::Rectangle<float> (x - 6, y0 - 20, 12, 12), juce::Justification::centred); continue; }
        const int v = partes[s].getIntValue();
        if (v == 0) { g.drawEllipse (x - 4, y0 - 17, 8, 8, 1.5f); continue; }
        if (cejilla > 0 && v == cejilla) continue;
        g.fillEllipse (x - 5.5f, y0 + (v - base) * trasteH + trasteH / 2 - 5.5f, 11, 11);
    }
}

// ---------- Mástil ----------
static constexpr int mSep = 54, mAlto = 16, mX0 = 34, mY0 = 16, mTrastes = 12;

juce::Rectangle<int> tamMastil() { return { 0, 0, mX0 + mSep * mTrastes + 16, mY0 * 2 + mAlto * 5 + 12 }; }

void mastil (juce::Graphics& g, juce::Point<int> o, int resaltada, const std::vector<Marca>& marcas)
{
    const auto caja = tamMastil().withPosition (o).toFloat();
    g.setColour (papelClaro); g.fillRoundedRectangle (caja, 4.0f);
    g.setColour (colores::tinta); g.drawRoundedRectangle (caja, 4.0f, 1.5f);
    const float x0 = caja.getX() + mX0, y0 = caja.getY() + mY0;
    g.setColour (juce::Colour (0xffe2d6bf));
    for (int t : { 3, 5, 7, 9 }) g.fillEllipse (x0 + (t - 0.5f) * mSep - 5, y0 + 2.5f * mAlto - 5, 10, 10);
    g.fillEllipse (x0 + 11.5f * mSep - 5, y0 + 1.5f * mAlto - 5, 10, 10);
    g.fillEllipse (x0 + 11.5f * mSep - 5, y0 + 3.5f * mAlto - 5, 10, 10);
    g.setColour (colores::tinta); g.fillRect (x0 - 4, y0, 5.0f, mAlto * 5.0f);
    for (int t = 1; t <= mTrastes; ++t)
    {
        g.setColour (lapiz); g.drawLine (x0 + t * mSep, y0, x0 + t * mSep, y0 + mAlto * 5, 2.0f);
        g.setFont (mono (11)); g.drawText (juce::String (t), juce::Rectangle<float> (x0 + (t - 1) * mSep, caja.getBottom() - 16, (float) mSep, 14), juce::Justification::centred);
    }
    const char* nombres[] { "e", "B", "G", "D", "A", "E" };
    for (int i = 0; i < 6; ++i)
    {
        const float y = y0 + i * mAlto;
        const bool r = resaltada == i + 1;
        g.setColour (r ? colores::tinta : marron); g.setFont (mono (11, r));
        g.drawText (juce::String (i + 1) + " " + nombres[i], juce::Rectangle<float> (caja.getX() + 3, y - 7, 30, 14), juce::Justification::centredLeft);
        g.setColour (r ? colores::ambar : juce::Colour (0xff6b5d4c));
        g.drawLine (x0, y, x0 + mTrastes * mSep, y, r ? 4.0f : 0.8f + i * 0.35f);
    }
    for (auto& m : marcas)
    {
        const float cx = m.traste == 0 ? x0 - 16 : x0 + (m.traste - 0.5f) * mSep, cy = y0 + (m.cuerda - 1) * mAlto;
        g.setColour (colores::verde); g.fillEllipse (cx - 8, cy - 8, 16, 16);
        g.setColour (colores::tinta); g.drawEllipse (cx - 8, cy - 8, 16, 16, 1.5f);
        if (m.texto.isNotEmpty()) { g.setFont (mono (12, true)); g.drawText (m.texto, juce::Rectangle<float> (cx - 30, cy - 24, 60, 14), juce::Justification::centred); }
    }
}
}
