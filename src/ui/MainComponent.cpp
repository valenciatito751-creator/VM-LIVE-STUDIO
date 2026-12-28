#include "MainComponent.h"

namespace vm
{
static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

static juce::String noteName (int midi)
{
    static const char* names[] { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return names[((midi % 12) + 12) % 12];
}

MainComponent::MainComponent()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "VMLiveStudio";
    o.folderName = "VMLiveStudio";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    properties.setStorageParameters (o);

    settingsButton.setButtonText (u8 ("CONFIGURACIÓN DE AUDIO"));
    settingsButton.onClick = [this] { showAudioSettings(); };

    monitorButton.setButtonText ("MONITOR");
    monitorButton.setClickingTogglesState (true);
    monitorButton.onClick = [this] { engine.setMonitoring (monitorButton.getToggleState()); };

    monitorFader.setSliderStyle (juce::Slider::LinearVertical);
    monitorFader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 22);
    monitorFader.setRange (-60.0, 6.0, 0.1);
    monitorFader.setTextValueSuffix (" dB");
    monitorFader.onValueChange = [this] { engine.setMonitorGainDb ((float) monitorFader.getValue()); };
    monitorFader.setValue (properties.getUserSettings()->getDoubleValue ("monitorGainDb", -6.0),
                           juce::sendNotificationSync);

    monitorLabel.setText (u8 ("ENTRADA  |  SALIDA"), juce::dontSendNotification);
    monitorLabel.setJustificationType (juce::Justification::centred);
    status.setJustificationType (juce::Justification::centredRight);

    for (auto* c : std::initializer_list<juce::Component*> { &settingsButton, &monitorButton, &monitorFader,
                                                             &status, &monitorLabel, &inputMeter, &outputMeter })
        addAndMakeVisible (c);

    setupAutoTune();

    crossfader.setSliderStyle (juce::Slider::LinearHorizontal);
    crossfader.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    crossfader.setRange (0.0, 1.0, 0.01);
    crossfader.setValue (0.5, juce::dontSendNotification);
    crossfader.setDoubleClickReturnValue (true, 0.5);
    crossfader.onValueChange = [this] { engine.setCrossfade ((float) crossfader.getValue()); };
    crossLabel.setText ("A  |  CROSSFADER  |  B", juce::dontSendNotification);
    crossLabel.setJustificationType (juce::Justification::centred);
    for (auto* c : std::initializer_list<juce::Component*> { &deckA, &deckB, &crossfader, &crossLabel })
        addAndMakeVisible (c);

    panels = { { u8 ("BPM Y TONALIDAD"), 9 },
               { "BIBLIOTECA Y PRESETS", 13 }, { u8 ("SEPARACIÓN DE STEMS"), 10 }, { "DJ EFFECTS", 11 },
               { "DIGITAL MIXER", 12 } };

    setSize (1600, 900);
    openAudio();
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    devices.removeAudioCallback (&engine);
    saveSettings();
}

void MainComponent::setupAutoTune()
{
    auto* s = properties.getUserSettings();

    tuneButton.setButtonText ("ACTIVAR AUTO-TUNE");
    tuneButton.setClickingTogglesState (true);
    tuneButton.setColour (juce::TextButton::buttonOnColourId, colours::violet);
    tuneButton.onClick = [this] { engine.autoTune.setEnabled (tuneButton.getToggleState()); };

    for (int i = 0; i < 12; ++i)
        keyBox.addItem (noteName (i), i + 1);
    keyBox.onChange = [this] { engine.autoTune.setKey (keyBox.getSelectedId() - 1); };
    keyBox.setSelectedId (s->getIntValue ("tuneKey", 0) + 1, juce::sendNotificationSync);

    scaleBox.addItem (u8 ("Cromática"), 1);
    scaleBox.addItem ("Mayor", 2);
    scaleBox.addItem ("Menor", 3);
    scaleBox.onChange = [this] { engine.autoTune.setScale (scaleBox.getSelectedId() - 1); };
    scaleBox.setSelectedId (s->getIntValue ("tuneScale", 0) + 1, juce::sendNotificationSync);

    for (auto* slider : { &amountSlider, &speedSlider })
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    }
    amountSlider.setRange (0.0, 100.0, 1.0);
    amountSlider.setTextValueSuffix (" %");
    amountSlider.onValueChange = [this] { engine.autoTune.setAmount ((float) amountSlider.getValue() / 100.0f); };
    amountSlider.setValue (s->getDoubleValue ("tuneAmount", 100.0), juce::sendNotificationSync);
    speedSlider.setRange (0.0, 200.0, 1.0);
    speedSlider.setTextValueSuffix (" ms");
    speedSlider.onValueChange = [this] { engine.autoTune.setSpeedMs ((float) speedSlider.getValue()); };
    speedSlider.setValue (s->getDoubleValue ("tuneSpeedMs", 20.0), juce::sendNotificationSync);

    amountLabel.setText (u8 ("Corrección"), juce::dontSendNotification);
    speedLabel.setText (u8 ("Velocidad (0 = efecto robot)"), juce::dontSendNotification);
    noteLabel.setJustificationType (juce::Justification::centred);

    for (auto* c : std::initializer_list<juce::Component*> { &tuneButton, &keyBox, &scaleBox, &amountSlider,
                                                             &speedSlider, &amountLabel, &speedLabel, &noteLabel })
        addAndMakeVisible (c);
}

void MainComponent::openAudio()
{
    auto saved = properties.getUserSettings()->getXmlValue ("audioDevice");
    audioError = devices.initialise (2, 2, saved.get(), true);

    if (saved == nullptr)
        preferLowLatencyDriver();

    devices.addAudioCallback (&engine);
}

// Primer arranque en Windows: ASIO si hay controlador; si no, WASAPI.
// En otros sistemas estos nombres no existen y no se cambia nada.
void MainComponent::preferLowLatencyDriver()
{
    for (juce::String name : { "ASIO", "Windows Audio (Low Latency Mode)", "Windows Audio" })
    {
        for (auto* type : devices.getAvailableDeviceTypes())
        {
            if (type->getTypeName() != name)
                continue;

            type->scanForDevices();
            if (type->getDeviceNames().isEmpty())
                continue;

            devices.setCurrentAudioDeviceType (name, true);
            if (devices.getCurrentAudioDevice() != nullptr)
            {
                audioError.clear();
                return;
            }
        }
    }
}

void MainComponent::saveSettings()
{
    auto* s = properties.getUserSettings();
    if (auto xml = devices.createStateXml())      // nulo si el usuario no ha cambiado nada
        s->setValue ("audioDevice", xml.get());
    s->setValue ("monitorGainDb", monitorFader.getValue());
    s->setValue ("tuneKey", keyBox.getSelectedId() - 1);
    s->setValue ("tuneScale", scaleBox.getSelectedId() - 1);
    s->setValue ("tuneAmount", amountSlider.getValue());
    s->setValue ("tuneSpeedMs", speedSlider.getValue());
    s->saveIfNeeded();
}

void MainComponent::showAudioSettings()
{
    // Selector real de JUCE: controlador, entrada/salida, muestreo, buffer y prueba.
    auto selector = std::make_unique<juce::AudioDeviceSelectorComponent> (devices, 1, 2, 2, 2,
                                                                          false, false, false, false);
    selector->setSize (560, 480);

    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned (selector.release());
    o.dialogTitle = u8 ("Configuración de audio");
    o.dialogBackgroundColour = colours::panel;
    o.componentToCentreAround = this;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

void MainComponent::timerCallback()
{
    inputMeter.push (engine.readInputPeak());
    outputMeter.push (engine.readOutputPeak());

    deckA.refresh();
    deckB.refresh();

    const int note = engine.autoTune.detectedNote();
    noteLabel.setText (note < 0 ? u8 ("Canta una nota...")
                                : noteName (note) + u8 ("  →  ") + noteName (engine.autoTune.targetNote()),
                       juce::dontSendNotification);

    juce::String text = u8 ("Sin dispositivo de audio. ") + audioError;

    if (auto* d = devices.getCurrentAudioDevice())
    {
        const double sr = d->getCurrentSampleRate();
        const double ms = sr > 0 ? 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / sr : 0.0;

        text = d->getTypeName() + "  |  " + d->getName()
             + "  |  " + juce::String (sr / 1000.0, 1) + " kHz"
             + "  |  buffer " + juce::String (d->getCurrentBufferSizeSamples())
             + "  |  latencia " + juce::String (ms, 1) + " ms (según driver)"
             + "  |  CPU " + juce::String (juce::roundToInt (devices.getCpuUsage() * 100.0)) + "%";

        if (d->getActiveInputChannels().isZero())
            text = u8 ("SIN ENTRADA DE MICRÓFONO  |  ") + text;
    }

    status.setText (text, juce::dontSendNotification);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    auto box = [&g] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (colours::border);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (colours::violet);
        g.fillRect (r.getX() + 10, r.getY() + 11, 4, 14);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (title, r.getX() + 20, r.getY() + 8, r.getWidth() - 28, 20, juce::Justification::centredLeft);
    };

    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.setColour (colours::violet);  g.drawText ("VM",     20, 8, 46, 48, juce::Justification::centredLeft);
    g.setColour (colours::text);    g.drawText ("LIVE",   70, 8, 68, 48, juce::Justification::centredLeft);
    g.setColour (colours::blue);    g.drawText ("STUDIO", 140, 8, 120, 48, juce::Justification::centredLeft);

    box (monitorArea, "LIVE VOCAL");
    box (tuneArea, "AUTO-TUNE");
    box (deckArea, "DECK A / DECK B");

    for (auto& p : panels)
    {
        box (p.area, p.title);
        g.setColour (colours::dim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (u8 ("Pendiente: etapa ") + juce::String (p.stage),
                          p.area.reduced (10), juce::Justification::centred, 2);
    }
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto top = r.removeFromTop (48);
    top.removeFromLeft (270);
    settingsButton.setBounds (top.removeFromRight (230).reduced (6, 8));
    status.setBounds (top);
    r.removeFromTop (8);

    // Misma distribucion que la imagen de referencia
    const int h = r.getHeight(), w = r.getWidth();
    auto row1 = r.removeFromTop (h * 40 / 100);
    r.removeFromTop (8);
    auto row2 = r.removeFromTop (h * 24 / 100);
    r.removeFromTop (8);

    monitorArea = row1.removeFromLeft (w * 21 / 100);
    row1.removeFromLeft (8);
    tuneArea = row1.removeFromLeft (w * 17 / 100);         row1.removeFromLeft (8);
    panels[0].area = row1.removeFromRight (w * 15 / 100);  row1.removeFromRight (8);
    deckArea = row1;
    auto d = deckArea.reduced (14);
    d.removeFromTop (22);
    auto cross = d.removeFromBottom (44);
    crossLabel.setBounds (cross.removeFromTop (18));
    crossfader.setBounds (cross.reduced (d.getWidth() / 6, 0));
    deckA.setBounds (d.removeFromLeft (d.getWidth() / 2).withTrimmedRight (10));
    deckB.setBounds (d.withTrimmedLeft (10));
    panels[1].area = row2.removeFromLeft (w * 32 / 100);   row2.removeFromLeft (8);
    panels[2].area = row2.removeFromLeft (w * 32 / 100);   row2.removeFromLeft (8);
    panels[3].area = row2;
    panels[4].area = r;

    auto t = tuneArea.reduced (14);
    t.removeFromTop (28);
    const int line = juce::jmin (32, t.getHeight() / 8);
    tuneButton.setBounds (t.removeFromTop (line));
    t.removeFromTop (6);
    auto boxes = t.removeFromTop (line);
    keyBox.setBounds (boxes.removeFromLeft (boxes.getWidth() / 2).withTrimmedRight (3));
    scaleBox.setBounds (boxes.withTrimmedLeft (3));
    amountLabel.setBounds (t.removeFromTop (line));
    amountSlider.setBounds (t.removeFromTop (line));
    speedLabel.setBounds (t.removeFromTop (line));
    speedSlider.setBounds (t.removeFromTop (line));
    noteLabel.setBounds (t);

    auto v = monitorArea.reduced (14);
    v.removeFromTop (28);
    monitorButton.setBounds (v.removeFromTop (38));
    monitorLabel.setBounds (v.removeFromBottom (20));
    v.removeFromTop (8);
    const int cx = v.getCentreX();
    inputMeter.setBounds (cx - 80, v.getY(), 14, v.getHeight());
    monitorFader.setBounds (cx - 45, v.getY(), 90, v.getHeight());
    outputMeter.setBounds (cx + 66, v.getY(), 14, v.getHeight());
}
}
