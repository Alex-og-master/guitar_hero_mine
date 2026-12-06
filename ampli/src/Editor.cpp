#include "Editor.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace
{
    juce::StandalonePluginHolder* holder()
    {
       #if JucePlugin_Build_Standalone
        return juce::StandalonePluginHolder::getInstance();
       #else
        return nullptr;
       #endif
    }

    juce::String u8 (const char* texto) { return juce::String::fromUTF8 (texto); }

    juce::Font letra (float tam, bool negrita = false)
    {
        return juce::Font (juce::FontOptions (tam, negrita ? juce::Font::bold : juce::Font::plain));
    }

    // Caja de papel con sombra dura y título, como las tarjetas del banco de pruebas.
    void dibujarCaja (juce::Graphics& g, juce::Rectangle<int> caja, const juce::String& titulo)
    {
        auto r = caja.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (r.translated (5.0f, 5.0f), 6.0f);
        g.setColour (colores::papel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (colores::tinta);
        g.drawRoundedRectangle (r, 6.0f, 2.0f);
        g.setFont (letra (12.0f, true));
        g.drawText (titulo.toUpperCase(), caja.reduced (14, 8).removeFromTop (16), juce::Justification::topLeft);
    }
}

void Medidor::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colores::fondo);
    g.fillRoundedRectangle (r, 3.0f);
    const float db = juce::Decibels::gainToDecibels (nivel, -60.0f);
    const float alto = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * r.getHeight();
    const auto relleno = r.withTop (r.getBottom() - alto);
    g.setColour (db > -3.0f ? colores::rojo : db > -12.0f ? colores::ambar : colores::verde);
    g.fillRoundedRectangle (relleno, 3.0f);
    g.setColour (colores::tinta);
    g.drawRoundedRectangle (r, 3.0f, 2.0f);
}

Editor::Editor (Procesador& p) : AudioProcessorEditor (&p), proc (p), panelAfinador (p)
{
    setLookAndFeel (&aspecto);

    prepararPerilla (puerta,   "puerta",   "Puerta");
    prepararPerilla (ganancia, "ganancia", "Ganancia");
    prepararPerilla (graves,   "graves",   "Graves");
    prepararPerilla (medios,   "medios",   "Medios");
    prepararPerilla (agudos,   "agudos",   "Agudos");
    prepararPerilla (volumen,  "volumen",  "Volumen");
    puerta.slider.textFromValueFunction = [] (double v) { return v <= -79.5 ? juce::String ("apagada")
                                                                            : juce::String (v, 0) + " dB"; };
    puerta.slider.updateText();

    entrada.addItemList ({ "Entrada 1 (guitarra)", "Entrada 2 (micro)" }, 1);
    addAndMakeVisible (entrada);
    enlaceEntrada = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.parametros, "entrada", entrada);

    // Canal: tres botones que funcionan como uno (radio) y escriben en el parámetro "canal".
    const char* nombres[] = { "Limpio", "Crunch", "Distorsión" };
    auto* parametroCanal = proc.parametros.getParameter ("canal");
    for (int i = 0; i < 3; ++i)
    {
        auto& b = botonesCanal[i];
        b.setButtonText (juce::String::fromUTF8 (nombres[i]));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (1001);
        b.onClick = [this, i, parametroCanal]
        {
            if (botonesCanal[i].getToggleState())
            {
                parametroCanal->beginChangeGesture();
                parametroCanal->setValueNotifyingHost (parametroCanal->convertTo0to1 ((float) i));
                parametroCanal->endChangeGesture();
            }
        };
        addAndMakeVisible (b);
    }

    addAndMakeVisible (pantalla);
    enlacePantalla = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.parametros, "pantalla", pantalla);

    addAndMakeVisible (medidorEntrada);
    addAndMakeVisible (medidorSalida);

    latencia.setFont (letra (15.0f, true));
    latencia.setColour (juce::Label::textColourId, colores::papel);
    latencia.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (latencia);

    estado.setFont (letra (13.0f));
    estado.setColour (juce::Label::textColourId, colores::papel.darker (0.2f));
    estado.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (estado);

    aviso.setFont (letra (14.0f));
    aviso.setColour (juce::Label::textColourId, colores::papel.darker (0.15f));
    addAndMakeVisible (aviso);

    if (esPrograma())
    {
        botonScarlett.onClick = [this] { usarScarlett(); };
        botonAjustes.onClick  = [this] { abrirAjustesAudio(); };
        addAndMakeVisible (botonScarlett);
        addAndMakeVisible (botonAjustes);
    }

    botonAprender.setClickingTogglesState (true);
    botonAprender.onClick = [this] { mostrarAprender (botonAprender.getToggleState()); };
    addAndMakeVisible (botonAprender);

    botonAfinador.setClickingTogglesState (true);
    botonAfinador.onClick = [this] { mostrarAfinador (botonAfinador.getToggleState()); };
    addAndMakeVisible (botonAfinador);
    panelAfinador.alCerrar = [this] { mostrarAfinador (false); };
    addChildComponent (panelAfinador);

    // Barra de estilos y sonidos
    for (auto* e : { &etiquetaEstilo, &etiquetaSonido })
    {
        e->setFont (letra (15.0f, true));
        e->setColour (juce::Label::textColourId, colores::papel);
        e->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (*e);
    }
    etiquetaEstilo.setText ("Estilo", juce::dontSendNotification);
    etiquetaSonido.setText ("Sonido", juce::dontSendNotification);
    estilo.addItemList (sonidos::estilos(), 1);
    auto& estadoPlugin = proc.parametros.state;
    estilo.setSelectedItemIndex (juce::jlimit (0, sonidos::estilos().size() - 1, (int) estadoPlugin.getProperty ("estilo", 2)),
                                 juce::dontSendNotification);
    estilo.onChange = [this]
    {
        proc.parametros.state.setProperty ("estilo", estilo.getSelectedItemIndex(), nullptr);
        sonidoCargado = -1;
        rellenarSonidos();
    };
    sonido.setTextWhenNothingSelected (u8 ("Elige un sonido…"));
    sonido.onChange = [this] { elegirSonido(); };
    botonGuardar.onClick = [this] { guardarSonido(); };
    botonBorrar.onClick  = [this] { borrarSonido(); };
    modificado.setFont (letra (13.0f));
    modificado.setColour (juce::Label::textColourId, colores::ambar);
    for (juce::Component* c : { (juce::Component*) &estilo, (juce::Component*) &sonido, (juce::Component*) &botonGuardar,
                                (juce::Component*) &botonBorrar, (juce::Component*) &modificado })
        addAndMakeVisible (c);
    rellenarSonidos (estadoPlugin.getProperty ("sonido", "").toString());

    botonPantalla.setClickingTogglesState (true);
    botonPantalla.onClick = [this] { pantallaCompleta (botonPantalla.getToggleState()); };
    addAndMakeVisible (botonPantalla);
    setWantsKeyboardFocus (true);

    setResizable (true, true);
    setResizeLimits (920, 550, 3840, 2160);
    setSize (920, 550);
    startTimerHz (30);
    timerCallback();
}

Editor::~Editor() { setLookAndFeel (nullptr); }

bool Editor::esPrograma() const
{
    return proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone && holder() != nullptr;
}

juce::String Editor::estiloActual() const
{
    return sonidos::estilos()[juce::jmax (0, estilo.getSelectedItemIndex())];
}

void Editor::rellenarSonidos (const juce::String& seleccionar)
{
    listaSonidos = biblioteca.todos (estiloActual());
    sonido.clear (juce::dontSendNotification);
    bool cabeceraMios = false;
    for (int i = 0; i < (int) listaSonidos.size(); ++i)
    {
        if (! listaSonidos[(size_t) i].deFabrica && ! cabeceraMios)
        {
            sonido.addSectionHeading ("Mis sonidos");
            cabeceraMios = true;
        }
        sonido.addItem (listaSonidos[(size_t) i].nombre, i + 1);
    }
    sonidoCargado = -1;
    if (seleccionar.isNotEmpty())
        for (int i = 0; i < (int) listaSonidos.size(); ++i)
            if (listaSonidos[(size_t) i].nombre == seleccionar)
            {
                sonido.setSelectedId (i + 1, juce::dontSendNotification);
                sonidoCargado = i;
            }
}

void Editor::elegirSonido()
{
    const int i = sonido.getSelectedId() - 1;
    if (i < 0 || i >= (int) listaSonidos.size()) return;
    proc.ponerAjustes (listaSonidos[(size_t) i].ajustes);
    sonidoCargado = i;
    proc.parametros.state.setProperty ("sonido", listaSonidos[(size_t) i].nombre, nullptr);
}

void Editor::guardarSonido()
{
    juce::String sugerido;
    if (sonidoCargado >= 0 && ! listaSonidos[(size_t) sonidoCargado].deFabrica)
        sugerido = listaSonidos[(size_t) sonidoCargado].nombre;
    else
        sugerido = u8 ("Mi sonido ") + juce::String ((int) biblioteca.delUsuario (estiloActual()).size() + 1);

    pedirNombre (sugerido, [this] (juce::String nombre)
    {
        nombre = nombre.trim();
        if (nombre.isEmpty()) return;
        const auto estiloGuardar = estiloActual();
        auto hacerlo = [this, nombre, estiloGuardar]
        {
            if (! biblioteca.guardar (estiloGuardar, nombre, proc.leerAjustes()))
                estado.setText ("No he podido guardar en " + biblioteca.ruta().getFullPathName(), juce::dontSendNotification);
            rellenarSonidos (nombre);
            proc.parametros.state.setProperty ("sonido", nombre, nullptr);
        };
        bool esDeFabrica = false;
        for (auto& f : sonidos::deFabrica (estiloGuardar)) if (f.nombre == nombre) esDeFabrica = true;
        if (esDeFabrica)
            estado.setText (u8 ("Ese nombre es de un sonido de fábrica: elige otro."), juce::dontSendNotification);
        else if (biblioteca.existe (estiloGuardar, nombre))
            confirmar ("Sobrescribir", u8 ("Ya tienes un sonido llamado «") + nombre + u8 ("» en ") + estiloGuardar + u8 (". ¿Lo cambias por el actual?"),
                       "Sobrescribir", hacerlo);
        else
            hacerlo();
    });
}

void Editor::borrarSonido()
{
    if (sonidoCargado < 0 || listaSonidos[(size_t) sonidoCargado].deFabrica) return;
    const auto nombre = listaSonidos[(size_t) sonidoCargado].nombre;
    const auto estiloBorrar = estiloActual();
    confirmar ("Borrar sonido", u8 ("¿Borrar «") + nombre + u8 ("» de ") + estiloBorrar + u8 ("? No se puede deshacer."), "Borrar",
               [this, nombre, estiloBorrar]
               {
                   biblioteca.borrar (estiloBorrar, nombre);
                   proc.parametros.state.setProperty ("sonido", "", nullptr);
                   rellenarSonidos();
               });
}

void Editor::pedirNombre (const juce::String& sugerido, std::function<void (juce::String)> alAceptar)
{
    auto* w = new juce::AlertWindow ("Guardar sonido", u8 ("Nombre para este sonido (se guarda en ") + estiloActual() + "):",
                                     juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("nombre", sugerido);
    w->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Editor> seguro (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([seguro, w, alAceptar] (int r)
    {
        if (r == 1 && seguro != nullptr) alAceptar (w->getTextEditorContents ("nombre"));
    }), true);
    // Que se pueda escribir directamente: el nombre sugerido seleccionado y el cursor dentro.
    if (auto* editor = w->getTextEditor ("nombre"))
    {
        editor->grabKeyboardFocus();
        editor->selectAll();
    }
}

void Editor::confirmar (const juce::String& titulo, const juce::String& texto, const juce::String& si, std::function<void()> alAceptar)
{
    auto* w = new juce::AlertWindow (titulo, texto, juce::MessageBoxIconType::QuestionIcon, this);
    w->addButton (si, 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<Editor> seguro (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([seguro, alAceptar] (int r)
    {
        if (r == 1 && seguro != nullptr) alAceptar();
    }), true);
}

void Editor::pantallaCompleta (bool si)
{
    auto& escritorio = juce::Desktop::getInstance();
    auto* ventana = getTopLevelComponent();
    if (si && escritorio.getKioskModeComponent() != ventana)
    {
        limitesAntes = ventana->getBounds();
        // En pantalla completa todo se agranda (zoom) para que se lea bien de lejos, no solo se estira.
        if (auto* pantalla = escritorio.getDisplays().getDisplayForRect (ventana->getScreenBounds()))
        {
            const auto area = pantalla->totalArea.toFloat() * escritorio.getGlobalScaleFactor();
            escritorio.setGlobalScaleFactor (juce::jlimit (1.0f, 2.5f, juce::jmin (area.getWidth() / 1000.0f, area.getHeight() / 620.0f)));
        }
        escritorio.setKioskModeComponent (ventana, false);
    }
    if (! si && escritorio.getKioskModeComponent() == ventana)
    {
        escritorio.setKioskModeComponent (nullptr, false);
        escritorio.setGlobalScaleFactor (1.0f);
        if (! limitesAntes.isEmpty()) ventana->setBounds (limitesAntes);
    }
    botonPantalla.setToggleState (escritorio.getKioskModeComponent() == ventana, juce::dontSendNotification);
    botonPantalla.setButtonText (botonPantalla.getToggleState() ? juce::String::fromUTF8 ("Salir (Esc)") : juce::String ("Pantalla completa"));
}

bool Editor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::F11Key) { pantallaCompleta (! botonPantalla.getToggleState()); return true; }
    if (k == juce::KeyPress::escapeKey && botonPantalla.getToggleState()) { pantallaCompleta (false); return true; }
    return false;
}

void Editor::mostrarAprender (bool si)
{
    botonAprender.setToggleState (si, juce::dontSendNotification);
    if (si && panelAprender == nullptr)
    {
        panelAprender = std::make_unique<aprender::PanelAprender> (proc);
        panelAprender->alCerrar = [this] { mostrarAprender (false); };
        panelAprender->alPantallaCompleta = [this] { pantallaCompleta (! botonPantalla.getToggleState()); };
        addChildComponent (*panelAprender);
        resized();
    }
    if (panelAprender)
    {
        if (si) mostrarAfinador (false);
        panelAprender->setVisible (si);
        if (si) panelAprender->toFront (false);
    }
}

void Editor::mostrarAfinador (bool si)
{
    if (si && panelAprender && panelAprender->isVisible()) mostrarAprender (false);
    botonAfinador.setToggleState (si, juce::dontSendNotification);
    panelAfinador.setVisible (si);
    if (si) panelAfinador.toFront (false);
}

void Editor::prepararPerilla (Perilla& p, const juce::String& id, const juce::String& texto)
{
    p.slider.setName (id);
    p.slider.setColour (juce::Slider::textBoxTextColourId, colores::tinta);
    p.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    p.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    p.slider.setNumDecimalPlacesToDisplay (1);
    addAndMakeVisible (p.slider);
    p.etiqueta.setText (texto, juce::dontSendNotification);
    p.etiqueta.setFont (letra (15.0f, true));
    p.etiqueta.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (p.etiqueta);
    p.enlace = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.parametros, id, p.slider);
    p.slider.textFromValueFunction = [] (double v) { return juce::String (v, 1); };
    p.slider.updateText();
}

void Editor::colocarPerilla (Perilla& p, juce::Rectangle<int> r)
{
    p.etiqueta.setBounds (r.removeFromTop (22));
    p.slider.setBounds (r);
}

void Editor::paint (juce::Graphics& g)
{
    // Fondo de madera oscura con vetas
    g.fillAll (colores::fondo);
    g.setColour (colores::madera);
    for (int x = 0; x < getWidth(); x += 11)
        g.fillRect (x, 0, 3, getHeight());

    // Cabecera
    g.setColour (colores::ambar);
    g.setFont (letra (12.0f, true));
    g.drawText (u8 ("ESTUDIO DE GUITARRA  ·  V0"), 24, 14, 300, 16, juce::Justification::left);
    g.setColour (colores::papel);
    g.setFont (letra (34.0f, true));
    g.drawText ("Ampli", 24, 30, 300, 40, juce::Justification::left);

    dibujarCaja (g, cajaEntrada, u8 ("1 · Entrada"));
    dibujarCaja (g, cajaCanal,   u8 ("2 · Canal"));
    dibujarCaja (g, cajaTono,    u8 ("3 · Tono"));
    dibujarCaja (g, cajaSalida,  u8 ("4 · Salida"));
}

void Editor::resized()
{
    auto r = getLocalBounds();
    if (panelAprender) panelAprender->setBounds (r.withTrimmedTop (88));
    auto cabecera = r.removeFromTop (88).reduced (24, 12);
    auto derecha = cabecera.removeFromRight (640);
    {
        auto botones = derecha.removeFromBottom (32);
        if (esPrograma())
        {
            botonAjustes.setBounds (botones.removeFromRight (150));
            botones.removeFromRight (10);
            botonScarlett.setBounds (botones.removeFromRight (200));
            botones.removeFromRight (10);
        }
        botonAfinador.setBounds (botones.removeFromRight (100));
        botones.removeFromRight (10);
        botonAprender.setBounds (botones.removeFromRight (100));
    }
    latencia.setBounds (derecha.removeFromTop (20));
    estado.setBounds (derecha.removeFromTop (18));

    {   // Barra de estilos y sonidos
        auto barra = r.removeFromTop (46).reduced (24, 7);
        etiquetaEstilo.setBounds (barra.removeFromLeft (52));
        barra.removeFromLeft (8);
        estilo.setBounds (barra.removeFromLeft (140));
        barra.removeFromLeft (16);
        etiquetaSonido.setBounds (barra.removeFromLeft (60));
        barra.removeFromLeft (8);
        sonido.setBounds (barra.removeFromLeft (240));
        barra.removeFromLeft (12);
        botonGuardar.setBounds (barra.removeFromLeft (96));
        barra.removeFromLeft (8);
        botonBorrar.setBounds (barra.removeFromLeft (86));
        barra.removeFromLeft (12);
        botonPantalla.setBounds (barra.removeFromRight (150));
        barra.removeFromRight (10);
        modificado.setBounds (barra);
    }

    auto pie = r.removeFromBottom (44).reduced (24, 6);
    aviso.setBounds (pie);

    auto zona = r.reduced (20, 4);
    panelAfinador.setBounds (zona.withTrimmedRight (-5).withTrimmedBottom (-5));
    const int hueco = 16;
    const int ancho = zona.getWidth() - 3 * hueco;
    cajaEntrada = zona.removeFromLeft (ancho * 23 / 100); zona.removeFromLeft (hueco);
    cajaCanal   = zona.removeFromLeft (ancho * 29 / 100); zona.removeFromLeft (hueco);
    cajaTono    = zona.removeFromLeft (ancho * 28 / 100); zona.removeFromLeft (hueco);
    cajaSalida  = zona;

    {   // Entrada: selector, medidor y puerta
        auto c = cajaEntrada.reduced (14, 10); c.removeFromTop (22);
        entrada.setBounds (c.removeFromTop (28));
        c.removeFromTop (10);
        medidorEntrada.setBounds (c.removeFromLeft (16));
        c.removeFromLeft (8);
        colocarPerilla (puerta, c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), c.getWidth() + 40, 250)));
    }
    {   // Canal: tres botones y ganancia
        auto c = cajaCanal.reduced (14, 10); c.removeFromTop (22);
        auto fila = c.removeFromTop (32);
        const int w = fila.getWidth() / 3;
        const int anchos[] = { w - 6, w - 6, fila.getWidth() - 2 * (w - 6) };
        for (int i = 0; i < 3; ++i) botonesCanal[i].setBounds (fila.removeFromLeft (anchos[i]).reduced (2, 0));
        c.removeFromTop (8);
        colocarPerilla (ganancia, c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), c.getWidth() + 40, 250)));
    }
    {   // Tono: tres perillas
        auto c = cajaTono.reduced (10, 10); c.removeFromTop (30);
        const int w = c.getWidth() / 3;
        auto alto = juce::jmin (c.getHeight(), w + 50);
        colocarPerilla (graves, c.removeFromLeft (w).withSizeKeepingCentre (w, alto));
        colocarPerilla (medios, c.removeFromLeft (w).withSizeKeepingCentre (w, alto));
        colocarPerilla (agudos, c.withSizeKeepingCentre (c.getWidth(), alto));
    }
    {   // Salida: pantalla, volumen y medidor
        auto c = cajaSalida.reduced (14, 10); c.removeFromTop (22);
        pantalla.setBounds (c.removeFromTop (28));
        c.removeFromTop (10);
        medidorSalida.setBounds (c.removeFromRight (16));
        c.removeFromRight (8);
        colocarPerilla (volumen, c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), c.getWidth() + 40, 250)));
    }
}

void Editor::timerCallback()
{
    // Botones de canal según el parámetro (por si cambia desde fuera)
    const int canal = (int) proc.parametros.getRawParameterValue ("canal")->load();
    for (int i = 0; i < 3; ++i)
        botonesCanal[i].setToggleState (i == canal, juce::dontSendNotification);

    // ¿El sonido cargado se ha tocado?
    const bool tocado = sonidoCargado >= 0 && sonidoCargado < (int) listaSonidos.size()
                        && ! sonidos::parecidos (proc.leerAjustes(), listaSonidos[(size_t) sonidoCargado].ajustes);
    modificado.setText (tocado ? u8 ("modificado · Guardar para quedártelo") : juce::String(), juce::dontSendNotification);
    botonBorrar.setEnabled (sonidoCargado >= 0 && sonidoCargado < (int) listaSonidos.size()
                            && ! listaSonidos[(size_t) sonidoCargado].deFabrica);

    medidorEntrada.poner (proc.nivelEntrada.load());
    medidorSalida.poner (proc.nivelSalida.load());

    if (proc.saturaEntrada.exchange (false)) contadorSatura = 60;
    if (contadorSatura > 0)
    {
        --contadorSatura;
        aviso.setColour (juce::Label::textColourId, colores::rojo.brighter (0.3f));
        aviso.setText (juce::String::fromUTF8 ("¡La entrada satura! Baja la ganancia del 1 en la Scarlett hasta que el aro quede verde."),
                       juce::dontSendNotification);
    }
    else
    {
        aviso.setColour (juce::Label::textColourId, colores::papel.darker (0.15f));
        aviso.setText (juce::String::fromUTF8 ("Apaga el Direct de la Scarlett para no oírte doble. Si algo pita o se acopla, baja el volumen."),
                       juce::dontSendNotification);
    }

    if (esPrograma())
    {
        // Un ampli de guitarra necesita oír la entrada: JUCE la silencia por defecto para evitar acoples con micro y altavoces.
        if (! entradaDesmuteada)
        {
            holder()->getMuteInputValue().setValue (false);
            entradaDesmuteada = true;
        }
        latencia.setText (textoLatencia(), juce::dontSendNotification);
    }
    else
    {
        latencia.setText ({}, juce::dontSendNotification);
    }
}

juce::String Editor::textoLatencia() const
{
    auto* h = holder();
    if (h == nullptr) return {};
    auto* disp = h->deviceManager.getCurrentAudioDevice();
    if (disp == nullptr) return juce::String::fromUTF8 ("Sin dispositivo de audio: pulsa «Usar la Scarlett»");

    const double fs = disp->getCurrentSampleRate();
    const int bloque = disp->getCurrentBufferSizeSamples();
    const int muestras = disp->getInputLatencyInSamples() + disp->getOutputLatencyInSamples() + proc.getLatencySamples();
    const double ms = fs > 0 ? 1000.0 * muestras / fs : 0.0;
    if (fs > 0) proc.latenciaDispositivo.store ((disp->getInputLatencyInSamples() + disp->getOutputLatencyInSamples()) / fs);
    const auto tipo = h->deviceManager.getCurrentAudioDeviceType();
    return "Latencia ~ " + juce::String (ms, 1) + u8 (" ms   ·   ") + tipo + u8 ("  ·  bloque ") + juce::String (bloque)
         + u8 ("  ·  ") + juce::String (fs / 1000.0, 1) + " kHz";
}

void Editor::usarScarlett()
{
    auto* h = holder();
    if (h == nullptr) return;
    auto& dm = h->deviceManager;

    bool hayAsio = false;
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() == "ASIO") hayAsio = true;
    if (! hayAsio)
    {
        estado.setText ("No hay ASIO en este ordenador (en Windows, instala Focusrite Control 2).", juce::dontSendNotification);
        return;
    }

    dm.setCurrentAudioDeviceType ("ASIO", true);
    auto* tipo = dm.getCurrentDeviceTypeObject();
    tipo->scanForDevices();
    juce::String elegido;
    for (auto& n : tipo->getDeviceNames (false))
        if (n.containsIgnoreCase ("Focusrite") || n.containsIgnoreCase ("Scarlett")) elegido = n;
    if (elegido.isEmpty())
    {
        estado.setText (u8 ("No encuentro la Scarlett en ASIO: mira que esté conectada."), juce::dontSendNotification);
        return;
    }

    auto ajustes = dm.getAudioDeviceSetup();
    ajustes.outputDeviceName = elegido;
    ajustes.inputDeviceName  = elegido;
    ajustes.sampleRate = 48000.0;
    ajustes.bufferSize = 64;
    ajustes.useDefaultInputChannels = false;
    ajustes.useDefaultOutputChannels = false;
    ajustes.inputChannels.clear();  ajustes.inputChannels.setRange (0, 2, true);
    ajustes.outputChannels.clear(); ajustes.outputChannels.setRange (0, 2, true);
    const auto error = dm.setAudioDeviceSetup (ajustes, true);

    // Si 64 no está disponible, el más pequeño que admita a partir de 32.
    if (auto* d = dm.getCurrentAudioDevice())
    {
        if (d->getCurrentBufferSizeSamples() != 64)
        {
            int mejor = d->getDefaultBufferSize();
            for (auto b : d->getAvailableBufferSizes())
                if (b >= 32 && b < mejor) mejor = b;
            ajustes.bufferSize = mejor;
            dm.setAudioDeviceSetup (ajustes, true);
        }
    }

    h->getMuteInputValue().setValue (false);
    estado.setText (error.isEmpty() ? "Listo: " + elegido + u8 (". Si oyes chasquidos, sube el bloque en «Ajustes de audio».")
                                    : "Error: " + error,
                    juce::dontSendNotification);
}

void Editor::abrirAjustesAudio()
{
    if (auto* h = holder())
        h->showAudioSettingsDialog();
}
