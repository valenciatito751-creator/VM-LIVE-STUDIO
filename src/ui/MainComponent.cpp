#include "MainComponent.h"

namespace vm
{
static juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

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

    panels = { { "AUTO-TUNE", 7 }, { "DECK A / DECK B", 8 }, { u8 ("BPM Y TONALIDAD"), 9 },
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
    panels[0].area = row1.removeFromLeft (w * 17 / 100);   row1.removeFromLeft (8);
    panels[2].area = row1.removeFromRight (w * 15 / 100);  row1.removeFromRight (8);
    panels[1].area = row1;
    panels[3].area = row2.removeFromLeft (w * 32 / 100);   row2.removeFromLeft (8);
    panels[4].area = row2.removeFromLeft (w * 32 / 100);   row2.removeFromLeft (8);
    panels[5].area = row2;
    panels[6].area = r;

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
