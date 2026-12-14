#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

// ============================================================================
// Colours: black HUD, slate outlines, blue / crimson / green line accents
// ============================================================================
namespace Palette
{
    const juce::Colour bg      { 0xff030405 };
    const juce::Colour tile    { 0xff0b0f13 };
    const juce::Colour tileHi  { 0xff12202c };
    const juce::Colour outline { 0xff3d4b57 };
    const juce::Colour grid    { 0xff16202a };
    const juce::Colour text    { 0xffd7e3ec };
    const juce::Colour muted   { 0xff8597a5 };
    const juce::Colour blue    { 0xff2f9bff };
    const juce::Colour crimson { 0xffe8245c };
    const juce::Colour green   { 0xff27e07a };
}

// ============================================================================
class HudLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HudLookAndFeel();

    juce::Font thin  (float height) const;   // Barlow ExtraLight: big numbers
    juce::Font light (float height) const;   // Barlow Light: names
    juce::Font label (float height, float tracking = 0.18f) const; // Barlow Regular, spaced caps

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

private:
    juce::Typeface::Ptr tfThin, tfLight, tfRegular;
};

// ============================================================================
class NoteButton : public juce::ToggleButton
{
public:
    NoteButton (const juce::String& noteName, HudLookAndFeel& l) : juce::ToggleButton (noteName), lnf (l) {}
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    HudLookAndFeel& lnf;
};

// ============================================================================
class Turntable : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void advance (float seconds, float rpm, bool spinning);
private:
    float angle = 0.0f;
};

// ============================================================================
class PitchGraph : public juce::Component
{
public:
    void push (float totalCents, float bumpCents);
    void paint (juce::Graphics&) override;
private:
    static constexpr int historySize = 240;
    std::array<float, historySize> total {}, bump {};
    int head = 0;
};

// ============================================================================
// Everything is laid out on a fixed 1100 x 800 board, then scaled to fit.
// ============================================================================
class MainBoard : public juce::Component
{
public:
    static constexpr int boardW = 1100, boardH = 800;

    MainBoard (GrawmatonicProcessor&, HudLookAndFeel&);
    ~MainBoard() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void tick (float seconds);

private:
    struct KnobInfo { const char* id; const char* label; const char* hint; int icon; };

    void drawTile (juce::Graphics&, juce::Rectangle<float>, float radius = 16.0f) const;
    void drawIcon (juce::Graphics&, int icon, juce::Rectangle<float> area) const;
    void applyKeyPreset();
    juce::String detectKeyLabel (int& rootOut, int& scaleOut) const;
    uint16_t currentNoteMask() const;

    GrawmatonicProcessor& proc;
    HudLookAndFeel& lnf;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::array<KnobInfo, 6> knobInfo {{
        { ParamIDs::wow,      "WOW",      "DRIFT",   0 },
        { ParamIDs::drift,    "DRIFT",    "RANDOM",  1 },
        { ParamIDs::bump,     "BUMP",     "ROTATE",  2 },
        { ParamIDs::saturate, "SATURATE", "WARM",    3 },
        { ParamIDs::color,    "COLOR",    "AGE",     4 },
        { ParamIDs::mix,      "MIX",      "DRY/WET", 5 },
    }};
    std::array<juce::Slider, 6> knobs;
    std::vector<std::unique_ptr<SliderAttachment>> knobAttachments;

    juce::TextButton rpm33 { "33" }, rpm45 { "45" }, activeButton { "ACTIVE" };
    std::unique_ptr<ButtonAttachment> activeAttachment;

    juce::TextButton filterButton { "" };
    std::unique_ptr<ButtonAttachment> filterAttachment;

    std::vector<std::unique_ptr<NoteButton>> noteButtons;
    std::vector<std::unique_ptr<ButtonAttachment>> noteAttachments;

    juce::ComboBox keyBox, scaleBox;
    juce::Slider toleranceSlider, strengthSlider;
    std::unique_ptr<SliderAttachment> toleranceAttachment, strengthAttachment;

    Turntable turntable;
    PitchGraph graph;

    // layout rectangles (board coordinates)
    juce::Rectangle<int> headerRow, statusRow, turntableBox, graphBox, readoutBox,
                         knobRow, keyTile, notesPanel, tileColumn;
    std::array<juce::Rectangle<float>, 6> knobCards;

    float shownCents = 0.0f;
    juce::String keyLabel { "A MIN" };
    int keyUpdateCounter = 0;
};

// ============================================================================
class GrawmatonicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GrawmatonicEditor (GrawmatonicProcessor&);
    ~GrawmatonicEditor() override;

    void resized() override;

private:
    void timerCallback() override;

    HudLookAndFeel lnf;
    MainBoard board;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrawmatonicEditor)
};
