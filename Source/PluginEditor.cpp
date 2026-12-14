#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

using namespace juce;

namespace
{
    const char* noteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    struct ScaleDef { const char* name; const char* shortName; std::vector<int> steps; };

    const std::vector<ScaleDef>& scales()
    {
        static const std::vector<ScaleDef> s {
            { "MAJOR",     "MAJ", { 0, 2, 4, 5, 7, 9, 11 } },
            { "MINOR",     "MIN", { 0, 2, 3, 5, 7, 8, 10 } },
            { "HARM MIN",  "HMN", { 0, 2, 3, 5, 7, 8, 11 } },
            { "DORIAN",    "DOR", { 0, 2, 3, 5, 7, 9, 10 } },
            { "PENTA MAJ", "PMJ", { 0, 2, 4, 7, 9 } },
            { "PENTA MIN", "PMN", { 0, 3, 5, 7, 10 } },
            { "BLUES",     "BLU", { 0, 3, 5, 6, 7, 10 } },
        };
        return s;
    }

    uint16_t maskFor (int root, const ScaleDef& sc)
    {
        uint16_t m = 0;
        for (int st : sc.steps)
            m |= (uint16_t) (1u << ((root + st) % 12));
        return m;
    }

    void strokeDotted (Graphics& g, const Path& p, float thickness, float dash, float gap)
    {
        Path dashed;
        const float d[] = { dash, gap };
        PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded).createDashedStroke (dashed, p, d, 2);
        g.fillPath (dashed);
    }

    const PathStrokeType roundStroke (float t) { return PathStrokeType (t, PathStrokeType::curved, PathStrokeType::rounded); }
}

// ============================================================================
// HudLookAndFeel
// ============================================================================
HudLookAndFeel::HudLookAndFeel()
{
    tfThin    = Typeface::createSystemTypefaceFor (BinaryData::BarlowExtraLight_ttf, (size_t) BinaryData::BarlowExtraLight_ttfSize);
    tfLight   = Typeface::createSystemTypefaceFor (BinaryData::BarlowLight_ttf,      (size_t) BinaryData::BarlowLight_ttfSize);
    tfRegular = Typeface::createSystemTypefaceFor (BinaryData::BarlowRegular_ttf,    (size_t) BinaryData::BarlowRegular_ttfSize);

    setColour (TextButton::buttonColourId,      Palette::tile);
    setColour (TextButton::textColourOffId,     Palette::muted);
    setColour (TextButton::textColourOnId,      Palette::blue);
    setColour (ComboBox::backgroundColourId,    Palette::tileHi);
    setColour (ComboBox::textColourId,          Palette::text);
    setColour (ComboBox::outlineColourId,       Palette::outline);
    setColour (ComboBox::arrowColourId,         Palette::blue);
    setColour (PopupMenu::backgroundColourId,   Palette::tile);
    setColour (PopupMenu::textColourId,         Palette::text);
    setColour (PopupMenu::highlightedBackgroundColourId, Palette::tileHi);
    setColour (PopupMenu::highlightedTextColourId,       Palette::blue);
    setColour (Label::textColourId,             Palette::text);
}

Font HudLookAndFeel::thin (float h) const  { return Font (FontOptions().withTypeface (tfThin).withHeight (h)); }
Font HudLookAndFeel::light (float h) const { return Font (FontOptions().withTypeface (tfLight).withHeight (h)); }
Font HudLookAndFeel::label (float h, float tracking) const
{
    return Font (FontOptions().withTypeface (tfRegular).withHeight (h).withKerningFactor (tracking));
}

Typeface::Ptr HudLookAndFeel::getTypefaceForFont (const Font& f)
{
    if (tfLight != nullptr)
        return tfLight;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void HudLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, Slider& slider)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
    const float r  = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float cx = bounds.getCentreX(), cy = bounds.getCentreY();
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (cx, cy, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::outline);
    g.strokePath (track, roundStroke (7.0f));

    Path arc;
    arc.addCentredArc (cx, cy, r, r, 0.0f, startAngle, jmax (angle, startAngle + 0.01f), true);
    g.setColour (Palette::green);
    g.strokePath (arc, roundStroke (7.0f));

    g.setColour (Palette::text);
    g.setFont (light (31.0f));
    g.drawText (String ((int) std::round (slider.getValue())), bounds, Justification::centred);
}

void HudLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float minPos, float maxPos, Slider::SliderStyle style, Slider& slider)
{
    if (style != Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, slider);
        return;
    }

    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    g.setColour (Palette::tile);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (Palette::outline);
    g.drawRoundedRectangle (r, 14.0f, 2.0f);

    const float proportion = jlimit (0.0f, 1.0f, (pos - (float) x) / (float) jmax (1, w));

    // fader icon: crimson input line + knob, blue ladder that grows with the value
    auto icon = Rectangle<float> (r.getX() + 12.0f, r.getCentreY() - 22.0f, 44.0f, 44.0f);
    g.setColour (Palette::crimson);
    g.drawLine (icon.getX() + 4.0f,  icon.getCentreY(), icon.getX() + 18.0f, icon.getCentreY(), 2.0f);
    g.drawLine (icon.getX() + 26.0f, icon.getCentreY(), icon.getX() + 31.0f, icon.getCentreY(), 2.0f);
    g.drawEllipse (Rectangle<float> (8.0f, 8.0f).withCentre ({ icon.getX() + 22.0f, icon.getCentreY() }), 2.0f);

    const int lit = (int) std::round (proportion * 6.0f);
    for (int i = 0; i < 6; ++i)
    {
        const float yy = icon.getY() + 7.0f + (5 - i) * 6.0f;
        g.setColour (i < lit ? Palette::blue : Palette::outline);
        g.drawLine (icon.getX() + 33.0f, yy, icon.getX() + 43.0f, yy, 2.0f);
    }

    auto text = r.withTrimmedLeft (66.0f).reduced (0.0f, 10.0f);
    g.setColour (Palette::muted);
    g.setFont (label (11.0f, 0.25f));
    g.drawText (slider.getName(), text.removeFromTop (14.0f), Justification::centredLeft);

    const bool isTolerance = slider.getName() == "TOLERANCE";
    g.setColour (Palette::text);
    g.setFont (light (28.0f));
    g.drawText (String ((int) std::round (slider.getValue())) + (isTolerance ? " c" : "%"),
                text, Justification::centredLeft);
}

void HudLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool isSwitch = b.getProperties().contains ("switch");
    const bool isPower  = b.getProperties().contains ("power");
    const bool on = b.getToggleState();

    g.setColour (isSwitch ? Palette::tileHi : (highlighted || down ? Palette::tileHi : Palette::tile));
    g.fillRoundedRectangle (r, 12.0f);

    const bool lit = on && ! isSwitch && ! isPower;
    g.setColour (lit ? Palette::blue : Palette::outline);
    g.drawRoundedRectangle (r, 12.0f, 2.0f);

    if (isSwitch)
    {
        const float d = 18.0f;
        const float cx = on ? r.getRight() - 12.0f - d * 0.5f : r.getX() + 12.0f + d * 0.5f;
        g.setColour (on ? Palette::blue : Palette::crimson);
        g.fillEllipse (Rectangle<float> (d, d).withCentre ({ cx, r.getCentreY() }));
    }
    else if (isPower)
    {
        g.setColour (on ? Palette::green : Palette::crimson);
        g.fillEllipse (Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getX() + 26.0f, r.getCentreY() }));
    }
}

void HudLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    if (b.getProperties().contains ("switch"))
        return;

    auto r = b.getLocalBounds().toFloat();
    if (b.getProperties().contains ("power"))
    {
        g.setColour (Palette::text);
        g.setFont (label (15.0f, 0.15f));
        g.drawText (b.getButtonText(), r.withTrimmedLeft (40.0f), Justification::centredLeft);
        return;
    }

    g.setColour (b.getToggleState() ? Palette::blue : Palette::muted);
    g.setFont (thin (36.0f));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

Font HudLookAndFeel::getComboBoxFont (ComboBox&) { return label (14.0f, 0.08f); }
Font HudLookAndFeel::getPopupMenuFont()          { return label (15.0f, 0.08f); }

void HudLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.0f);
    g.setColour (Palette::tileHi);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (Palette::outline);
    g.drawRoundedRectangle (r, 8.0f, 1.5f);

    const float ax = (float) w - 13.0f, ay = (float) h * 0.5f;
    Path chevron;
    chevron.startNewSubPath (ax - 4.0f, ay - 2.0f);
    chevron.lineTo (ax, ay + 2.5f);
    chevron.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (Palette::blue);
    g.strokePath (chevron, roundStroke (1.8f));
}

void HudLookAndFeel::positionComboBoxText (ComboBox& box, Label& lbl)
{
    lbl.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    lbl.setFont (getComboBoxFont (box));
}

// ============================================================================
// NoteButton
// ============================================================================
void NoteButton::paintButton (Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();

    g.setColour (highlighted ? Palette::tileHi : Palette::bg);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (on ? Palette::blue : Palette::outline);
    g.drawRoundedRectangle (r, 12.0f, 2.0f);

    auto top = r.withHeight (r.getHeight() * 0.5f);
    g.setColour (on ? Palette::text : Palette::muted);
    g.setFont (lnf.light (17.0f));
    g.drawText (getButtonText(), top.withTrimmedTop (r.getHeight() * 0.12f), Justification::centred);

    const Point<float> c (r.getCentreX(), r.getY() + r.getHeight() * 0.68f);
    if (on)
    {
        g.setColour (Palette::blue);
        g.drawEllipse (Rectangle<float> (15.0f, 15.0f).withCentre (c), 2.5f);
    }
    else
    {
        g.setColour (Palette::crimson);
        g.drawLine (c.x - 6.5f, c.y - 6.5f, c.x + 6.5f, c.y + 6.5f, 2.0f);
        g.drawLine (c.x + 6.5f, c.y - 6.5f, c.x - 6.5f, c.y + 6.5f, 2.0f);
    }
}

// ============================================================================
// Turntable: dotted crimson rings, blue label + arm, green rim marker
// ============================================================================
void Turntable::advance (float seconds, float rpm, bool spinning)
{
    if (spinning)
        angle = std::fmod (angle + MathConstants<float>::twoPi * (rpm / 60.0f) * seconds,
                           MathConstants<float>::twoPi);
}

void Turntable::paint (Graphics& g)
{
    const float s = jmin ((float) getWidth(), (float) getHeight()) / 200.0f;
    g.addTransform (AffineTransform::scale (s).translated (((float) getWidth()  - 200.0f * s) * 0.5f,
                                                           ((float) getHeight() - 200.0f * s) * 0.5f));
    const float cx = 100.0f, cy = 100.0f;

    const float radii[]  = { 92.0f, 80.0f, 68.0f };
    const float alphas[] = { 1.0f, 0.7f, 0.45f };
    const float gaps[]   = { 6.0f, 7.0f, 8.0f };
    for (int i = 0; i < 3; ++i)
    {
        Path ring;
        ring.addEllipse (cx - radii[i], cy - radii[i], radii[i] * 2.0f, radii[i] * 2.0f);
        g.setColour (Palette::crimson.withAlpha (alphas[i]));
        strokeDotted (g, ring, 2.0f, 0.1f, gaps[i]);
    }

    g.setColour (Palette::crimson);
    g.drawLine (cx, 4.0f, cx, 16.0f, 2.0f);
    g.drawLine (cx, 184.0f, cx, 196.0f, 2.0f);

    g.setColour (Palette::tileHi);
    g.fillEllipse (cx - 40.0f, cy - 40.0f, 80.0f, 80.0f);
    g.setColour (Palette::blue);
    g.drawEllipse (cx - 40.0f, cy - 40.0f, 80.0f, 80.0f, 3.0f);

    const float a = angle + MathConstants<float>::pi * 0.25f;
    const Point<float> tip (cx + 38.0f * std::sin (a), cy - 38.0f * std::cos (a));
    g.drawLine (cx, cy, tip.x, tip.y, 2.5f);
    g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (tip));

    const float b = angle + 0.9f;
    g.setColour (Palette::green);
    g.fillEllipse (Rectangle<float> (10.0f, 10.0f).withCentre ({ cx + 86.0f * std::sin (b), cy - 86.0f * std::cos (b) }));
}

// ============================================================================
// PitchGraph: blue total, crimson bump, green nodes on each bump peak
// ============================================================================
void PitchGraph::push (float totalCents, float bumpCents)
{
    total[(size_t) head] = totalCents;
    bump [(size_t) head] = bumpCents;
    head = (head + 1) % historySize;
}

void PitchGraph::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    constexpr float range = 40.0f;

    auto yFor = [&] (float cents)
    {
        return r.getCentreY() - jlimit (-range, range, cents) / range * (r.getHeight() * 0.5f - 6.0f);
    };
    auto xFor = [&] (int i) { return r.getX() + r.getWidth() * (float) i / (float) (historySize - 1); };
    auto at = [&] (const std::array<float, historySize>& d, int i) { return d[(size_t) ((head + i) % historySize)]; };

    g.setColour (Palette::grid);
    g.drawHorizontalLine ((int) yFor ( 20.0f), r.getX(), r.getRight());
    g.drawHorizontalLine ((int) yFor (-20.0f), r.getX(), r.getRight());
    {
        Path mid;
        mid.startNewSubPath (r.getX(), r.getCentreY());
        mid.lineTo (r.getRight(), r.getCentreY());
        g.setColour (Palette::outline);
        strokeDotted (g, mid, 1.2f, 2.0f, 5.0f);
    }

    Path pTotal, pBump;
    for (int i = 0; i < historySize; ++i)
    {
        const float x = xFor (i);
        const float yt = yFor (at (total, i));
        const float yb = yFor (at (bump, i));
        if (i == 0) { pTotal.startNewSubPath (x, yt); pBump.startNewSubPath (x, yb); }
        else        { pTotal.lineTo (x, yt);          pBump.lineTo (x, yb); }
    }

    g.setColour (Palette::crimson);
    g.strokePath (pBump, roundStroke (1.6f));
    g.setColour (Palette::blue);
    g.strokePath (pTotal, roundStroke (2.0f));

    // green nodes on bump peaks, joined by a dotted line
    Path nodesLine;
    std::vector<Point<float>> nodes;
    for (int i = 1; i < historySize - 1; ++i)
    {
        const float v = at (bump, i);
        if (v > 4.0f && v > at (bump, i - 1) && v >= at (bump, i + 1))
            nodes.push_back ({ xFor (i), yFor (at (total, i)) });
    }
    for (size_t i = 0; i < nodes.size(); ++i)
    {
        if (i == 0) nodesLine.startNewSubPath (nodes[i]);
        else        nodesLine.lineTo (nodes[i]);
    }
    g.setColour (Palette::green);
    if (nodes.size() > 1)
        strokeDotted (g, nodesLine, 1.3f, 2.0f, 4.0f);
    for (auto& n : nodes)
        g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (n));
}

// ============================================================================
// MainBoard
// ============================================================================
MainBoard::MainBoard (GrawmatonicProcessor& p, HudLookAndFeel& l)
    : proc (p), lnf (l)
{
    setLookAndFeel (&lnf);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        k.setDoubleClickReturnValue (true, 0.0);
        k.setTitle (knobInfo[i].label);
        addAndMakeVisible (k);
        knobAttachments.push_back (std::make_unique<SliderAttachment> (proc.apvts, knobInfo[i].id, k));
    }

    auto setRpm = [this] (int index)
    {
        if (auto* param = proc.apvts.getParameter (ParamIDs::rpm))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
            param->endChangeGesture();
        }
    };
    rpm33.onClick = [setRpm] { setRpm (0); };
    rpm45.onClick = [setRpm] { setRpm (1); };
    rpm33.setTitle ("33 1/3 RPM");
    rpm45.setTitle ("45 RPM");
    addAndMakeVisible (rpm33);
    addAndMakeVisible (rpm45);

    activeButton.getProperties().set ("power", true);
    activeButton.setClickingTogglesState (true);
    activeButton.setTitle ("Bypass");
    addAndMakeVisible (activeButton);
    activeAttachment = std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::active, activeButton);

    filterButton.getProperties().set ("switch", true);
    filterButton.setClickingTogglesState (true);
    filterButton.setTitle ("Key filter on/off");
    addAndMakeVisible (filterButton);
    filterAttachment = std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::filterOn, filterButton);

    for (int i = 0; i < 12; ++i)
    {
        auto b = std::make_unique<NoteButton> (noteNames[i], lnf);
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
        noteAttachments.push_back (std::make_unique<ButtonAttachment> (proc.apvts, ParamIDs::note (i), *b));
        noteButtons.push_back (std::move (b));
    }

    for (int i = 0; i < 12; ++i)
        keyBox.addItem (noteNames[i], i + 1);
    for (size_t i = 0; i < scales().size(); ++i)
        scaleBox.addItem (scales()[i].name, (int) i + 1);

    // start the boxes on A minor so a shared note set (e.g. C major) reads as A MIN
    keyBox.setSelectedId (10, dontSendNotification);
    scaleBox.setSelectedId (2, dontSendNotification);
    int root = 9, scale = 1;
    keyLabel = detectKeyLabel (root, scale);
    keyBox.setSelectedId (root + 1, dontSendNotification);
    scaleBox.setSelectedId (scale + 1, dontSendNotification);
    keyBox.onChange   = [this] { applyKeyPreset(); };
    scaleBox.onChange = [this] { applyKeyPreset(); };
    keyBox.setTitle ("Key");
    scaleBox.setTitle ("Scale");
    addAndMakeVisible (keyBox);
    addAndMakeVisible (scaleBox);

    for (auto* s : { &toleranceSlider, &strengthSlider })
    {
        s->setSliderStyle (Slider::LinearBar);
        s->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (*s);
    }
    toleranceSlider.setName ("TOLERANCE");
    strengthSlider.setName ("STRENGTH");
    toleranceAttachment = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::tolerance, toleranceSlider);
    strengthAttachment  = std::make_unique<SliderAttachment> (proc.apvts, ParamIDs::strength,  strengthSlider);

    addAndMakeVisible (turntable);
    addAndMakeVisible (graph);
    turntable.setInterceptsMouseClicks (false, false);
    graph.setInterceptsMouseClicks (false, false);

    setSize (boardW, boardH);
}

MainBoard::~MainBoard()
{
    setLookAndFeel (nullptr);
}

uint16_t MainBoard::currentNoteMask() const
{
    uint16_t m = 0;
    for (int i = 0; i < 12; ++i)
        if (auto* v = proc.apvts.getRawParameterValue (ParamIDs::note (i)))
            if (v->load() > 0.5f)
                m |= (uint16_t) (1u << i);
    return m;
}

String MainBoard::detectKeyLabel (int& rootOut, int& scaleOut) const
{
    const uint16_t m = currentNoteMask();
    if (m == 0x0FFF) return "CHROM";
    if (m == 0)      return "NONE";

    {
        const int r = keyBox.getSelectedId() - 1, sc = scaleBox.getSelectedId() - 1;
        if (r >= 0 && sc >= 0 && sc < (int) scales().size() && maskFor (r, scales()[(size_t) sc]) == m)
        {
            rootOut = r;
            scaleOut = sc;
            return String (noteNames[r]) + " " + scales()[(size_t) sc].shortName;
        }
    }

    for (size_t s = 0; s < scales().size(); ++s)
        for (int root = 0; root < 12; ++root)
            if (maskFor (root, scales()[s]) == m)
            {
                rootOut = root;
                scaleOut = (int) s;
                return String (noteNames[root]) + " " + scales()[s].shortName;
            }

    return "CUSTOM";
}

void MainBoard::applyKeyPreset()
{
    const int root  = keyBox.getSelectedId() - 1;
    const int scale = scaleBox.getSelectedId() - 1;
    if (root < 0 || scale < 0 || scale >= (int) scales().size())
        return;

    const uint16_t m = maskFor (root, scales()[(size_t) scale]);
    for (int i = 0; i < 12; ++i)
    {
        if (auto* param = proc.apvts.getParameter (ParamIDs::note (i)))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (((m >> i) & 1) ? 1.0f : 0.0f);
            param->endChangeGesture();
        }
    }
}

void MainBoard::resized()
{
    headerRow = { 30, 26, 1040, 64 };
    statusRow = { 30, 758, 1040, 24 };

    {
        auto row = headerRow;
        activeButton.setBounds (row.removeFromRight (124).withSizeKeepingCentre (124, 60));
        row.removeFromRight (10);
        rpm45.setBounds (row.removeFromRight (76).withSizeKeepingCentre (76, 60));
        row.removeFromRight (10);
        rpm33.setBounds (row.removeFromRight (76).withSizeKeepingCentre (76, 60));
    }

    turntableBox = { 30, 106, 250, 250 };
    graphBox     = { 294, 106, 562, 250 };
    readoutBox   = { 870, 106, 200, 250 };

    turntable.setBounds (turntableBox.reduced (16).withTrimmedBottom (20));
    graph.setBounds (graphBox.getX() + 18, graphBox.getY() + 40, graphBox.getWidth() - 36, graphBox.getHeight() - 72);

    knobRow = { 30, 372, 1040, 170 };
    {
        const float cardW = ((float) knobRow.getWidth() - 5.0f * 12.0f) / 6.0f;
        for (int i = 0; i < 6; ++i)
        {
            auto card = Rectangle<float> ((float) knobRow.getX() + (float) i * (cardW + 12.0f),
                                          (float) knobRow.getY(), cardW, (float) knobRow.getHeight());
            knobCards[(size_t) i] = card;
            knobs[(size_t) i].setBounds ((int) card.getCentreX() - 50, (int) card.getY() + 36, 100, 100);
        }
    }

    keyTile    = { 30, 558, 180, 160 };
    notesPanel = { 222, 558, 666, 160 };
    tileColumn = { 900, 558, 170, 160 };

    filterButton.setBounds (keyTile.getX() + 14, keyTile.getY() + 42, keyTile.getWidth() - 28, 44);

    {
        auto header = Rectangle<int> (notesPanel.getX() + 16, notesPanel.getY() + 10, notesPanel.getWidth() - 32, 26);
        scaleBox.setBounds (header.removeFromRight (124));
        header.removeFromRight (6);
        keyBox.setBounds (header.removeFromRight (64));

        auto grid = Rectangle<int> (notesPanel.getX() + 16, notesPanel.getY() + 46,
                                    notesPanel.getWidth() - 32, notesPanel.getHeight() - 58);
        const float w = ((float) grid.getWidth() - 11.0f * 6.0f) / 12.0f;
        for (int i = 0; i < 12; ++i)
        {
            const int x = grid.getX() + (int) std::round ((float) i * (w + 6.0f));
            noteButtons[(size_t) i]->setBounds (x, grid.getY(), (int) w, grid.getHeight());
        }
    }

    toleranceSlider.setBounds (tileColumn.getX(), tileColumn.getY(), tileColumn.getWidth(), 75);
    strengthSlider .setBounds (tileColumn.getX(), tileColumn.getY() + 85, tileColumn.getWidth(), 75);
}

void MainBoard::drawTile (Graphics& g, Rectangle<float> r, float radius) const
{
    r = r.reduced (1.0f);
    g.setColour (Palette::tile);
    g.fillRoundedRectangle (r, radius);
    g.setColour (Palette::outline);
    g.drawRoundedRectangle (r, radius, 2.0f);
}

void MainBoard::drawIcon (Graphics& g, int icon, Rectangle<float> a) const
{
    // icons are drawn in a 44 x 24 space
    const float sx = a.getWidth() / 44.0f, sy = a.getHeight() / 24.0f;
    auto P = [&] (float x, float y) { return Point<float> (a.getX() + x * sx, a.getY() + y * sy); };

    Path p;
    Colour c = Palette::blue;
    switch (icon)
    {
        case 0: // wow: a slow sine
            p.startNewSubPath (P (2, 12));
            p.cubicTo (P (8, 0), P (14, 0), P (20, 12));
            p.cubicTo (P (26, 24), P (32, 24), P (42, 12));
            break;
        case 1: // drift: wandering line with nodes
        {
            const Point<float> pts[] = { P (3, 18), P (12, 6), P (22, 15), P (31, 4), P (41, 12) };
            p.startNewSubPath (pts[0]);
            for (int i = 1; i < 5; ++i) p.lineTo (pts[i]);
            g.setColour (Palette::green);
            strokeDotted (g, p, 1.5f, 2.0f, 3.0f);
            for (auto& pt : pts)
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (pt));
            return;
        }
        case 2: // bump: flat line with one pulse
            c = Palette::crimson;
            p.startNewSubPath (P (2, 18));
            p.lineTo (P (12, 18));
            p.cubicTo (P (15, 18), P (15, 4), P (18, 4));
            p.cubicTo (P (21, 4), P (21, 18), P (24, 18));
            p.lineTo (P (42, 18));
            break;
        case 3: // saturate: soft clip curve
            c = Palette::crimson;
            p.startNewSubPath (P (2, 20));
            p.lineTo (P (10, 20));
            p.cubicTo (P (18, 20), P (18, 4), P (26, 4));
            p.lineTo (P (42, 4));
            break;
        case 4: // color: band-pass shape
            p.startNewSubPath (P (2, 18));
            p.cubicTo (P (8, 18), P (10, 6), P (16, 6));
            p.lineTo (P (28, 6));
            p.cubicTo (P (34, 6), P (36, 18), P (42, 18));
            break;
        default: // mix: crossfade
            p.startNewSubPath (P (2, 4));
            p.cubicTo (P (14, 4), P (18, 20), P (30, 20));
            p.lineTo (P (42, 20));
            p.startNewSubPath (P (2, 20));
            p.cubicTo (P (14, 20), P (18, 4), P (30, 4));
            p.lineTo (P (42, 4));
            break;
    }
    g.setColour (c);
    g.strokePath (p, roundStroke (2.0f));
}

void MainBoard::paint (Graphics& g)
{
    g.fillAll (Palette::bg);
    const bool is45 = proc.apvts.getRawParameterValue (ParamIDs::rpm)->load() > 0.5f;

    // ---- header: logo mark + wordmark ----------------------------------------
    {
        const Point<float> c (56.0f, 58.0f);
        Path ring;
        ring.addEllipse (Rectangle<float> (46.0f, 46.0f).withCentre (c));
        g.setColour (Palette::crimson);
        strokeDotted (g, ring, 1.6f, 0.1f, 4.5f);
        g.setColour (Palette::blue);
        g.drawEllipse (Rectangle<float> (30.0f, 30.0f).withCentre (c), 2.5f);
        Path wave;
        wave.startNewSubPath (c.x - 22.0f, c.y);
        wave.cubicTo (c.x - 12.0f, c.y - 10.0f, c.x - 8.0f, c.y + 10.0f, c.x, c.y);
        wave.cubicTo (c.x + 8.0f, c.y - 10.0f, c.x + 12.0f, c.y - 10.0f, c.x + 22.0f, c.y);
        g.setColour (Palette::green);
        g.strokePath (wave, roundStroke (2.0f));

        g.setColour (Palette::text);
        g.setFont (lnf.light (32.0f).withExtraKerningFactor (0.32f));
        g.drawText ("GRAWMATONIC", 98, 30, 420, 36, Justification::centredLeft);

        g.setColour (Palette::muted);
        g.setFont (lnf.label (13.0f, 0.3f));
        g.drawText ("VINYL DETUNE  -  SCALE FILTER", 100, 66, 300, 18, Justification::centredLeft);
        g.setColour (Palette::crimson);
        g.drawText ("1.0", 372, 66, 40, 18, Justification::centredLeft);
    }

    // ---- turntable -------------------------------------------------------------
    drawTile (g, turntableBox.toFloat());
    g.setColour (Palette::muted);
    g.setFont (lnf.label (13.0f, 0.3f));
    g.drawText (String (is45 ? "45" : "33 1/3") + " RPM", turntableBox.withTop (turntableBox.getBottom() - 30),
                Justification::centred);

    // ---- graph -------------------------------------------------------------------
    drawTile (g, graphBox.toFloat());
    {
        auto top = Rectangle<int> (graphBox.getX() + 18, graphBox.getY() + 12, graphBox.getWidth() - 36, 18);
        g.setFont (lnf.label (13.0f, 0.25f));
        g.setColour (Palette::muted);
        g.drawText ("PITCH  -  CENTS", top, Justification::centredLeft);

        auto legend = top.removeFromRight (250).toFloat();
        auto item = [&] (Colour c, const String& name, bool dot)
        {
            auto slot = legend.removeFromLeft (84.0f);
            g.setColour (c);
            if (dot) g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre ({ slot.getX() + 6.0f, slot.getCentreY() }));
            else     g.fillRect (slot.getX(), slot.getCentreY() - 1.0f, 14.0f, 2.0f);
            g.drawText (name, slot.withTrimmedLeft (20.0f), Justification::centredLeft);
        };
        item (Palette::blue, "WOW", false);
        item (Palette::crimson, "BUMP", false);
        item (Palette::green, "PEAK", true);

        auto bottom = Rectangle<int> (graphBox.getX() + 18, graphBox.getBottom() - 28, graphBox.getWidth() - 36, 16);
        g.setColour (Palette::muted);
        g.setFont (lnf.label (12.0f, 0.1f));
        g.drawText ("+/- 40 c", bottom, Justification::centredLeft);
        g.drawText ("NOW", bottom, Justification::centredRight);
    }

    // ---- readouts -------------------------------------------------------------------
    {
        const float tileH = (250.0f - 20.0f) / 3.0f;
        auto t = Rectangle<float> ((float) readoutBox.getX(), (float) readoutBox.getY(), 200.0f, tileH);
        const String names[]  = { "NOW", "HZ", "KEY" };
        const String values[] = { String (shownCents, 1), is45 ? "0.75" : "0.55", keyLabel };
        const Colour cols[]   = { Palette::blue, Palette::crimson, Palette::green };

        for (int i = 0; i < 3; ++i)
        {
            drawTile (g, t, 14.0f);
            auto inner = t.reduced (14.0f, 4.0f);
            g.setColour (Palette::muted);
            g.setFont (lnf.label (12.0f, 0.3f));
            g.drawText (names[i], inner, Justification::centredLeft);
            g.setColour (cols[i]);
            g.setFont (lnf.thin (i == 2 ? 38.0f : 44.0f));
            g.drawText (values[i], inner, Justification::centredRight);
            t = t.translated (0.0f, tileH + 10.0f);
        }
    }

    // ---- knob cards -------------------------------------------------------------------
    for (int i = 0; i < 6; ++i)
    {
        auto card = knobCards[(size_t) i];
        drawTile (g, card);
        drawIcon (g, knobInfo[(size_t) i].icon, Rectangle<float> (card.getX() + 14.0f, card.getY() + 12.0f, 44.0f, 24.0f));

        g.setColour (Palette::muted);
        g.setFont (lnf.label (11.0f, 0.2f));
        g.drawText (knobInfo[(size_t) i].hint, card.withTrimmedRight (14.0f).withY (card.getY() + 12.0f).withHeight (24.0f),
                    Justification::centredRight);

        g.setColour (Palette::text);
        g.setFont (lnf.label (15.0f, 0.3f));
        g.drawText (knobInfo[(size_t) i].label, card.withTop (card.getBottom() - 32.0f).withHeight (22.0f),
                    Justification::centred);
    }

    // ---- key tile -----------------------------------------------------------------------
    {
        auto r = keyTile.toFloat();
        drawTile (g, r);
        int onCount = 0;
        const uint16_t m = currentNoteMask();
        for (int i = 0; i < 12; ++i) onCount += (m >> i) & 1;

        auto top = r.reduced (14.0f, 0.0f).withY (r.getY() + 12.0f).withHeight (20.0f);
        g.setColour (Palette::muted);
        g.setFont (lnf.label (12.0f, 0.3f));
        g.drawText ("KEY FILTER", top, Justification::centredLeft);
        g.drawText (String (onCount) + "/12", top, Justification::centredRight);

        g.setColour (Palette::green);
        g.setFont (lnf.thin (36.0f));
        g.drawText (keyLabel, r.reduced (14.0f, 0.0f).withTop (r.getBottom() - 60.0f).withHeight (46.0f),
                    Justification::centredLeft);
    }

    // ---- notes panel -------------------------------------------------------------------
    drawTile (g, notesPanel.toFloat());
    g.setColour (Palette::muted);
    g.setFont (lnf.label (12.0f, 0.3f));
    g.drawText ("NOTES  -  CLICK TO REMOVE", notesPanel.getX() + 16, notesPanel.getY() + 10, 300, 26,
                Justification::centredLeft);
    g.drawText ("SET", notesPanel.getRight() - 16 - 124 - 6 - 64 - 46, notesPanel.getY() + 10, 40, 26,
                Justification::centredRight);

    // ---- status line -------------------------------------------------------------------
    {
        const double sr = proc.getSampleRate();
        g.setColour (Palette::muted);
        g.setFont (lnf.label (12.0f, 0.25f));
        String text = String ("PRESET VINYL_01     ")
                    + (sr > 0 ? String (sr / 1000.0, 1) + " KHZ" : String ("-- KHZ"))
                    + "     LATENCY " + String (proc.getLatencySamples()) + " SMP";
        g.drawText (text, statusRow, Justification::centredLeft);
        g.drawText ("VST3  -  WIN X64", statusRow, Justification::centredRight);
    }
}

void MainBoard::tick (float seconds)
{
    const bool active = proc.apvts.getRawParameterValue (ParamIDs::active)->load() > 0.5f;
    const bool is45   = proc.apvts.getRawParameterValue (ParamIDs::rpm)->load() > 0.5f;

    rpm33.setToggleState (! is45, dontSendNotification);
    rpm45.setToggleState (is45, dontSendNotification);
    activeButton.setButtonText (active ? "ACTIVE" : "BYPASS");

    const float cents = active ? proc.getCurrentCents() : 0.0f;
    const float bumpC = active ? proc.getCurrentBumpCents() : 0.0f;
    graph.push (cents, bumpC);
    graph.repaint();

    turntable.advance (seconds, is45 ? 45.0f : 33.333f, active);
    turntable.repaint();

    shownCents = cents;

    if (++keyUpdateCounter >= 6)
    {
        keyUpdateCounter = 0;
        int root = -1, scale = -1;
        const String lbl = detectKeyLabel (root, scale);
        if (lbl != keyLabel)
        {
            keyLabel = lbl;
            if (root >= 0)
            {
                keyBox.setSelectedId (root + 1, dontSendNotification);
                scaleBox.setSelectedId (scale + 1, dontSendNotification);
            }
        }
        repaint (keyTile);
        repaint (turntableBox.withTop (turntableBox.getBottom() - 30));
        repaint (statusRow);
    }

    repaint (readoutBox);
}

// ============================================================================
// Editor
// ============================================================================
GrawmatonicEditor::GrawmatonicEditor (GrawmatonicProcessor& p)
    : AudioProcessorEditor (&p), board (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (board);

    setResizable (true, true);
    setResizeLimits (660, 480, 1650, 1200);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) MainBoard::boardW / (double) MainBoard::boardH);

    setSize (880, 640);
    startTimerHz (30);
}

GrawmatonicEditor::~GrawmatonicEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GrawmatonicEditor::resized()
{
    const float scale = (float) getWidth() / (float) MainBoard::boardW;
    board.setBounds (0, 0, MainBoard::boardW, MainBoard::boardH);
    board.setTransform (AffineTransform::scale (scale));
}

void GrawmatonicEditor::timerCallback()
{
    board.tick (1.0f / 30.0f);
}
