#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace vm
{
namespace colours
{
    const juce::Colour background { 0xff0a0a0f }, panel { 0xff14141c }, border { 0xff272735 },
                       control { 0xff20202c }, text { 0xffe8e8f2 }, dim { 0xff77778c },
                       violet { 0xff9b5cff }, violetDark { 0xff6d35d9 }, blue { 0xff22b8ff };
}

class Theme : public juce::LookAndFeel_V4
{
public:
    Theme() : juce::LookAndFeel_V4 (getDarkColourScheme())
    {
        using namespace colours;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::Label::textColourId, text);
        setColour (juce::TextButton::buttonColourId, control);
        setColour (juce::TextButton::buttonOnColourId, violetDark);
        setColour (juce::ComboBox::backgroundColourId, control);
        setColour (juce::ComboBox::outlineColourId, border);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::ListBox::backgroundColourId, panel);
        setColour (juce::Slider::thumbColourId, juce::Colours::white);
        setColour (juce::Slider::trackColourId, violet);
        setColour (juce::Slider::backgroundColourId, control);
    }
};
}
