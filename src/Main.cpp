#include "ui/MainComponent.h"

class VMLiveStudioApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&theme);
        window = std::make_unique<Window> (getApplicationName());
    }

    void shutdown() override
    {
        window.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    struct Window : juce::DocumentWindow
    {
        explicit Window (const juce::String& name)
            : juce::DocumentWindow (name, vm::colours::background, allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new vm::MainComponent(), true);
            setResizable (true, false);
            setResizeLimits (1280, 720, 7680, 4320);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);

            auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
            if (display != nullptr && display->userBounds.getWidth() <= 1920)
                setFullScreen (true);   // maximizada
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    vm::Theme theme;
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (VMLiveStudioApp)
