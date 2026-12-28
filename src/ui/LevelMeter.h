#pragma once
#include "Theme.h"

namespace vm
{
// Medidor de pico, escala de -60 a 0 dBFS, con caida suave.
class LevelMeter : public juce::Component
{
public:
    void push (float peak)
    {
        const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
        level = juce::jlimit (0.0f, 1.0f, juce::jmax ((db + 60.0f) / 60.0f, level - 0.03f));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (colours::control);
        g.fillRoundedRectangle (r, 3.0f);

        juce::ColourGradient grad (colours::blue, 0.0f, r.getBottom(), juce::Colour (0xffff4f7b), 0.0f, r.getY(), false);
        grad.addColour (0.75, colours::violet);
        g.setGradientFill (grad);
        g.fillRect (r.withTop (r.getBottom() - r.getHeight() * level));
    }

private:
    float level = 0.0f;
};
}
