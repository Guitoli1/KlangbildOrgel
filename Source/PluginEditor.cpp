#include "PluginEditor.h"

using namespace vintage;
using kb::u8;

OrgelAudioProcessorEditor::OrgelAudioProcessorEditor (OrgelAudioProcessor& p)
    : PanelEditor (p, "ORGEL", u8 ("ZUGRIEGEL-ORGEL MIT LESLIE \xc2\xb7 91 TONR\xc3\x84" "DER \xc2\xb7 SPIELBAR \xc3\x9c" "BER MIDI"), "KB-91"), proc (p)
{
    leftKnob  = &addKnob ("drive", u8 ("R\xc3\x96HRE"), true, "0|1|2|3|4|5|6|7|8|9|10");
    rightKnob = &addKnob ("leslie", "LESLIE", true, "AUS|STOPP|LANGSAM|SCHNELL");
    click   = &addKnob ("click", "KLICK", false, "0||||MAX");
    balance = &addKnob ("balance", "TROMMEL / HORN", false, "T||||H");
    width   = &addKnob ("width", "BREITE", false, "MONO||||WEIT");
    inertia = &addKnob ("inertia", "HOCHLAUF", false, u8 ("FLINK||||TR\xc3\x84GE"));
    room    = &addKnob ("room", "RAUM", false, "0||||MAX");
    swell   = &addKnob ("swell", "SCHWELLER", false, "0||||MAX");
    out     = &addKnob ("out", "AUSGANG", false, "-12|-6|0|+6|+12");
    addChoice (perc, "perc", "PERCUSSION");
    addSwitch (percSoft, "percsoft", "PERCUSSION", "LEISE", "NORMAL", lampAmber);
    addChoice (vib, "vib", "VIBRATO / CHORUS");
    addChoice (pedal, "pedal", "HALTEPEDAL");

    const juce::Colour brown (0xff6b3a22), white (0xfff0e8d6), black (0xff1d1a18);
    const juce::Colour caps[9] = { brown, brown, white, white, black, white, black, black, white };
    const char* const feet[9] = { "16'", "5\xe2\x85\x93'", "8'", "4'", "2\xe2\x85\x94'", "2'", "1\xe2\x85\x97'", "1\xe2\x85\x93'", "1'" };
    for (int i = 0; i < 9; ++i)
    {
        auto& b = box.bars[(size_t) i];
        b.look = &lnf; b.cap = caps[i]; b.darkText = caps[i] == white; b.foot = u8 (feet[i]);
        b.setMouseDragSensitivity (120);
        box.addAndMakeVisible (b);
        barAttachment[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "bar" + juce::String (i + 1), b);
    }
    start (box);
    box.setInterceptsMouseClicks (false, true);
}

OrgelAudioProcessorEditor::~OrgelAudioProcessorEditor() { for (auto& a : barAttachment) a.reset(); }

void OrgelAudioProcessorEditor::layout (juce::Rectangle<int> in, int y)
{
    placeSmallKnobs ({ click, balance, width, inertia, room, swell, out }, in.getX() - 12, y, 98);
    const int x = in.getX() + 704, w = 172, right = in.getRight();
    placeTitled (perc, { x, y + 18, w, 32 });
    placeTitled (percSoft, { x + w + 18, y + 16, 150, 38 });
    placeTitled (vib, { x, y + 78, w, 32 });
    placeTitled (pedal, { x + w + 14, y + 78, w, 32 });
    placePilot ({ x, y + 122, right - x, 28 });
}

void OrgelAudioProcessorEditor::tick()
{
    juce::String reg;
    for (int i = 0; i < 9; ++i) { if (i == 2 || i == 6) reg << " "; reg << juce::roundToInt (box.bars[(size_t) i].getValue()); }
    const int mode = (int) proc.value ("leslie");
    juce::String t = "REGISTER " + reg + u8 (" \xc2\xb7 LESLIE ") + (mode == 0 ? "AUS" : juce::String (proc.hornHz.load(), 1).replaceCharacter ('.', ',') + " HZ");
    const int keys = proc.keysDown.load();
    if (keys > 0) t << u8 (" \xc2\xb7 ") << keys << (keys == 1 ? " TASTE" : " TASTEN");
    if (caption.getText() != t) caption.setText (t, juce::dontSendNotification);
}

void OrgelAudioProcessorEditor::BarBox::resized()
{
    const auto a = getLocalBounds().reduced (10, 4);
    const float w = (float) a.getWidth() / 9.0f;
    for (int i = 0; i < 9; ++i)
        bars[(size_t) i].setBounds (juce::Rectangle<float> ((float) a.getX() + w * (float) i, (float) a.getY(), w, (float) a.getHeight()).toNearestInt().reduced (3, 0));
}

void OrgelAudioProcessorEditor::BarBox::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2417), 0, b.getY(), juce::Colour (0xff20120b), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 4.0f);
    // Holzmaserung
    juce::Random r (5);
    for (int i = 0; i < 34; ++i)
    {
        const float y = b.getY() + b.getHeight() * r.nextFloat();
        g.setColour (juce::Colours::black.withAlpha (0.05f + 0.10f * r.nextFloat()));
        juce::Path p; p.startNewSubPath (b.getX() + 2, y);
        p.cubicTo (b.getX() + b.getWidth() * 0.3f, y + 5 * (r.nextFloat() - 0.5f), b.getX() + b.getWidth() * 0.6f, y + 7 * (r.nextFloat() - 0.5f), b.getRight() - 2, y + 3 * (r.nextFloat() - 0.5f));
        g.strokePath (p, juce::PathStrokeType (0.8f + r.nextFloat()));
    }
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 2.0f);
}

void OrgelAudioProcessorEditor::Drawbar::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float capH = 34.0f, capW = juce::jmin (38.0f, b.getWidth() - 4.0f), cx = b.getCentreX();
    const float travel = b.getHeight() - capH - 16.0f, v = (float) getValue();
    // Stange mit Ziffern, die beim Herausziehen sichtbar werden
    const float capY = b.getY() + 12.0f + travel * v / 8.0f;
    const juce::Rectangle<float> rod (cx - 11.0f, b.getY() + 2.0f, 22.0f, capY - b.getY());
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (rod.expanded (2.0f, 0).withHeight (b.getHeight() - 8.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d2c2), rod.getX(), 0, juce::Colour (0xff9c9382), rod.getRight(), 0, false));
    g.fillRect (rod);
    g.setFont (look->labelFont (12.0f, 0.0f));
    const float stepH = travel / 8.0f;
    for (int k = 1; k <= juce::roundToInt (v); ++k)
    {
        const float y = capY - ((float) (juce::roundToInt (v) - k) + 0.5f) * stepH;
        g.setColour (k == juce::roundToInt (v) ? juce::Colour (0xffa32512) : ink.withAlpha (0.75f));
        g.drawText (juce::String (k), juce::Rectangle<float> (20.0f, 13.0f).withCentre ({ cx, y }), juce::Justification::centred);
    }
    // Griff
    const juce::Rectangle<float> c (cx - capW * 0.5f, capY, capW, capH);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (c.translated (1.5f, 3.0f), 5.0f);
    g.setGradientFill (juce::ColourGradient (cap.brighter (0.25f), 0, c.getY(), cap.darker (0.35f), 0, c.getBottom(), false));
    g.fillRoundedRectangle (c, 5.0f);
    g.setColour (juce::Colours::white.withAlpha (darkText ? 0.6f : 0.18f)); g.fillRoundedRectangle (c.reduced (4.0f).withHeight (3.0f), 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (c, 5.0f, 1.0f);
    g.setColour (darkText ? ink : cream);
    g.setFont (look->labelFont (14.0f, 0.0f));
    g.drawText (foot, c.translated (0, 1.5f), juce::Justification::centred);
}
