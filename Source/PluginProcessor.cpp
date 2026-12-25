#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ScaledEditor.h"

namespace
{
const char* const barID[9] = { "bar1", "bar2", "bar3", "bar4", "bar5", "bar6", "bar7", "bar8", "bar9" };

kb::Layout createLayout()
{
    kb::Layout l;
    const char* const names[9] = { "Riegel 16'", "Riegel 5 1/3'", "Riegel 8'", "Riegel 4'", "Riegel 2 2/3'", "Riegel 2'", "Riegel 1 3/5'", "Riegel 1 1/3'", "Riegel 1'" };
    const float def[9] = { 8, 8, 8, 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 9; ++i)
        kb::addFloat (l, barID[i], names[i], { 0.0f, 8.0f, 1.0f }, def[i], [] (float v) { return juce::String (juce::roundToInt (v)); });
    kb::addPercent (l, "drive", "R\xc3\xb6hre", 25.0f);
    kb::addChoice (l, "leslie", "Leslie", { "Aus", "Stopp", "Langsam", "Schnell" }, 2);
    kb::addChoice (l, "perc", "Percussion", { "Aus", "Oktave kurz", "Oktave lang", "Quinte kurz", "Quinte lang" }, 3);
    kb::addBool (l, "percsoft", "Percussion leise", false);
    kb::addChoice (l, "vib", "Vibrato / Chorus", { "Aus", "Vibrato 1", "Chorus 1", "Vibrato 2", "Chorus 2", "Vibrato 3", "Chorus 3" }, 6);
    kb::addPercent (l, "click", "Tastenklick", 45.0f);
    kb::addFloat (l, "balance", "Horn / Trommel", { -100.0f, 100.0f, 1.0f }, 0.0f, [] (float v)
        { return std::abs (v) < 0.5f ? juce::String ("Mitte") : (v > 0 ? "Horn +" : "Trommel +") + juce::String (juce::roundToInt (std::abs (v))); });
    kb::addPercent (l, "width", "Mikrofon-Breite", 70.0f);
    kb::addPercent (l, "inertia", "Hochlauf", 50.0f);
    kb::addPercent (l, "room", "Raum", 15.0f);
    kb::addPercent (l, "swell", "Schweller", 85.0f);
    kb::addChoice (l, "pedal", "Haltepedal", { "schaltet Leslie", "h\xc3\xa4lt T\xc3\xb6ne" }, 0);
    kb::addDb (l, "out", "Ausgang", 12.0f, 0.0f);
    return l;
}
float swellGain (float v) { return 0.04f + 0.96f * v * v; }
}

const std::vector<kb::Preset>& OrgelAudioProcessor::presetList()
{
    auto P = [] (const char* n, const char* reg, int perc, bool soft, int vib, float drive, int leslie, float click, float room, float out)
    {
        kb::Preset p { n, { { "perc", (float) perc }, { "percsoft", soft ? 1.0f : 0.0f }, { "vib", (float) vib }, { "drive", drive },
                            { "leslie", (float) leslie }, { "click", click }, { "room", room }, { "out", out } } };
        for (int i = 0; i < 9; ++i) p.values.push_back ({ barID[i], (float) (reg[i] - '0') });
        return p;
    };
    static const std::vector<kb::Preset> p = {
        //                                                      Register    Perc leise Vib Röhre Leslie Klick Raum Aus
        P ("Jazz \xe2\x80\x93 der Klassiker",                   "888000000", 3, false, 6, 20, slow, 50, 15, 0),
        P ("Soul \xe2\x80\x93 rund und warm",                   "888400000", 3, true,  6, 30, slow, 40, 18, 0),
        P ("Blues-Shuffle \xe2\x80\x93 knackig",                "888600000", 3, false, 4, 40, fast, 60, 12, 0),
        P ("Gospel \xe2\x80\x93 alles gezogen",                 "888888888", 0, false, 6, 45, fast, 45, 25, -3),
        P ("Ballade \xe2\x80\x93 weiche Fl\xc3\xa4" "che",      "808000004", 0, false, 6, 10, slow, 15, 30, 0),
        P ("Kirche \xe2\x80\x93 ohne Leslie",                   "806858564", 0, false, 0,  5, bypass, 5, 55, 0),
        P ("Rock \xe2\x80\x93 mit Knurren",                     "888800000", 0, false, 2, 75, slow, 65, 10, 0),
        P ("Funk \xe2\x80\x93 kurze Akkorde",                   "880000008", 1, false, 2, 35, slow, 80,  8, 0),
        P ("Pfeifend \xe2\x80\x93 hoch und hell",               "800000888", 0, false, 6, 30, fast, 45, 18, -2),
        P ("Mellow \xe2\x80\x93 unter dem Gesang",              "846300000", 0, false, 4, 15, slow, 20, 20, 0),
        P ("Reggae \xe2\x80\x93 blubbernd",                     "888000000", 1, true,  0, 25, slow, 70, 10, 0),
        P ("Solo \xe2\x80\x93 voll aufgedreht",                 "888800008", 3, false, 6, 60, fast, 60, 20, 0),
    };
    return p;
}

OrgelAudioProcessor::OrgelAudioProcessor() : PluginBase ("Klangbild Orgel", "KlangbildOrgel", createLayout(), presetList(), true)
{
    tail = 1.5;
    startTimerHz (30);
}

void OrgelAudioProcessor::timerCallback()
{
    const int p = pendingLeslie.load();
    if (p < 0) return;
    if (auto* rp = apvts.getParameter ("leslie")) { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->convertTo0to1 ((float) p)); rp->endChangeGesture(); }
    int expected = p; pendingLeslie.compare_exchange_strong (expected, -1);
}

void OrgelAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    tones.prepare (sr); preamp.prepare (sr); leslie.prepare (sr); room.prepare (sr);
    const int mode = leslieMode();
    leslie.setSpeed (mode == fast ? 2 : mode == slow ? 1 : 0, value ("inertia") * 0.01f); leslie.settle();
    for (auto* s : { &gDrive, &gBal, &gWidth, &gRoom, &gOut, &gSwell, &gRotor }) s->reset (sr, 0.05);
    gDrive.setCurrentAndTargetValue (value ("drive") * 0.01f);
    gBal.setCurrentAndTargetValue (value ("balance") * 0.01f);
    gWidth.setCurrentAndTargetValue (value ("width") * 0.01f);
    gRoom.setCurrentAndTargetValue (value ("room") * 0.01f);
    gOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (value ("out")));
    gSwell.setCurrentAndTargetValue (swellGain (value ("swell") * 0.01f * swellCc));
    gRotor.setCurrentAndTargetValue (mode == bypass ? 0.0f : 1.0f);
    sustained.fill (false); pedalDown = wheelHigh = false;
}

void OrgelAudioProcessor::handle (const juce::MidiMessage& m)
{
    const bool holds = value ("pedal") > 0.5f;
    if (m.isNoteOn())        { sustained[(size_t) m.getNoteNumber()] = false; tones.noteOn (m.getNoteNumber()); }
    else if (m.isNoteOff())
    {
        if (pedalDown && holds) sustained[(size_t) m.getNoteNumber()] = true;
        else tones.noteOff (m.getNoteNumber());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { tones.allOff(); sustained.fill (false); }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 64)
        {
            const bool down = v >= 64;
            if (down && ! pedalDown && ! holds) pendingLeslie.store (leslieMode() == fast ? slow : fast);
            if (! down) for (int i = 0; i < 128; ++i) if (sustained[(size_t) i]) { sustained[(size_t) i] = false; tones.noteOff (i); }
            pedalDown = down;
        }
        else if (cc == 1)
        {
            const bool high = v >= 64;                         // Modulationsrad: oben schnell, unten langsam
            if (high != wheelHigh) { wheelHigh = high; pendingLeslie.store (high ? fast : slow); }
        }
        else if (cc == 11) swellCc = (float) v / 127.0f;       // Expression-Pedal
    }
}

void OrgelAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), outCh = juce::jmin (2, getTotalNumOutputChannels());
    buffer.clear();
    if (n == 0 || outCh == 0) return;

    orgel::Settings s;
    for (int i = 0; i < 9; ++i) s.bars[(size_t) i] = value (barID[i]);
    const int perc = (int) value ("perc");
    s.perc = perc > 0; s.percThird = perc >= 3; s.percFast = perc == 1 || perc == 3; s.percSoft = value ("percsoft") > 0.5f;
    s.vibrato = (int) value ("vib"); s.click = value ("click") * 0.01f;
    gDrive.setTargetValue (value ("drive") * 0.01f);
    gBal.setTargetValue (value ("balance") * 0.01f);
    gWidth.setTargetValue (value ("width") * 0.01f);
    gRoom.setTargetValue (value ("room") * 0.01f);
    gOut.setTargetValue (juce::Decibels::decibelsToGain (value ("out")));

    float* ch[2] = { buffer.getWritePointer (0), outCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float mono[orgel::Tones::chunk];
    auto it = midi.begin();
    int pos = 0;
    while (pos < n)
    {
        while (it != midi.end() && (*it).samplePosition <= pos) { handle ((*it).getMessage()); ++it; }
        int len = juce::jmin (orgel::Tones::chunk, n - pos);
        if (it != midi.end()) len = juce::jmin (len, juce::jmax (1, (*it).samplePosition - pos));

        const int mode = leslieMode();
        leslie.setSpeed (mode == fast ? 2 : mode == slow ? 1 : 0, value ("inertia") * 0.01f);
        gRotor.setTargetValue (mode == bypass ? 0.0f : 1.0f);
        gSwell.setTargetValue (swellGain (value ("swell") * 0.01f * swellCc));
        tones.render (mono, len, s);
        for (int i = 0; i < len; ++i)
        {
            // Der Schweller sitzt vor der Röhre: leiser gespielt klingt es auch sauberer
            const float x = preamp.process (mono[i] * 0.085f * gSwell.getNextValue(), gDrive.getNextValue());
            float l, r;
            leslie.process (x, l, r, gBal.getNextValue(), gWidth.getNextValue());
            const float ro = gRotor.getNextValue();
            l = x * 0.9f + ro * (l - x * 0.9f); r = x * 0.9f + ro * (r - x * 0.9f);
            float el, er; room.process (0.5f * (l + r), el, er);
            const float rm = gRoom.getNextValue(), rg = 1.5f * rm * rm + 0.25f * rm, og = gOut.getNextValue() * 0.62f;
            l = (l + rg * el) * og; r = (r + rg * er) * og;
            if (ch[1] != nullptr) { ch[0][pos + i] = l; ch[1][pos + i] = r; } else ch[0][pos + i] = 0.5f * (l + r);
        }
        pos += len;
    }
    for (; it != midi.end(); ++it) handle ((*it).getMessage());
    midi.clear();
    hornHz.store ((float) leslie.hornHz); hornPhase.store ((float) leslie.horn); keysDown.store (tones.heldKeys());
}

juce::AudioProcessorEditor* OrgelAudioProcessor::createEditor()
{
#ifdef KB_EMBEDDED
    return new OrgelAudioProcessorEditor (*this);
#else
    return new kb::ScaledEditor (*this, new OrgelAudioProcessorEditor (*this));
#endif
}

#ifndef KB_EMBEDDED
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OrgelAudioProcessor(); }
#endif
