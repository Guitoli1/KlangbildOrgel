#pragma once

#include "PluginBase.h"
#include "OrgelDsp.h"

// Klangbild Orgel: Zugriegel-Orgel mit Percussion, Vibrato/Chorus, Röhrenvorstufe, Leslie und Raum. Gespielt über MIDI.
class OrgelAudioProcessor : public kb::PluginBase, private juce::Timer
{
public:
    OrgelAudioProcessor();
    ~OrgelAudioProcessor() override { stopTimer(); }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    static const std::vector<kb::Preset>& presetList();

    enum LeslieMode { bypass = 0, stop, slow, fast };
    std::atomic<float> hornHz { 0 }, hornPhase { 0 };
    std::atomic<int> keysDown { 0 };

private:
    void timerCallback() override;          // vom Pedal geschaltetes Leslie an Regler und Host melden
    void handle (const juce::MidiMessage&);
    int leslieMode() const { const int p = pendingLeslie.load(); return p >= 0 ? p : (int) value ("leslie"); }

    orgel::Tones tones; orgel::Preamp preamp; orgel::Leslie leslie; orgel::Room room;
    juce::SmoothedValue<float> gDrive, gBal, gWidth, gRoom, gOut, gSwell, gRotor;
    std::atomic<int> pendingLeslie { -1 };
    std::array<bool, 128> sustained {};
    bool pedalDown = false, wheelHigh = false;
    float swellCc = 1.0f;
    double sr = 48000;
};
