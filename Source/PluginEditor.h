#pragma once

#include "PanelEditor.h"
#include "PluginProcessor.h"

class OrgelAudioProcessorEditor : public kb::PanelEditor
{
public:
    explicit OrgelAudioProcessorEditor (OrgelAudioProcessor&);
    ~OrgelAudioProcessorEditor() override;

private:
    // Zugriegel: wird wie beim Original nach unten herausgezogen (unten = 8 = laut)
    struct Drawbar : public juce::Slider
    {
        Drawbar() : juce::Slider (juce::Slider::LinearVertical, juce::Slider::NoTextBox) {}
        VintageLookAndFeel* look = nullptr;
        juce::Colour cap; bool darkText = false; juce::String foot;
        void paint (juce::Graphics&) override;
        double proportionOfLengthToValue (double p) override { return Slider::proportionOfLengthToValue (1.0 - p); }
        double valueToProportionOfLength (double v) override { return 1.0 - Slider::valueToProportionOfLength (v); }
    };
    struct BarBox : public juce::Component
    {
        std::array<Drawbar, 9> bars;
        void paint (juce::Graphics&) override;
        void resized() override;
    };
    void layout (juce::Rectangle<int>, int) override;
    void tick() override;

    OrgelAudioProcessor& proc;
    BarBox box;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 9> barAttachment;
    juce::ComboBox perc, vib, pedal;
    juce::ToggleButton percSoft;
    Knob *click, *balance, *width, *inertia, *room, *swell, *out;
};
