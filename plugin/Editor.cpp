#include "Editor.h"
#include "Art.h"
using namespace juce;

static constexpr int designWidth = 960, designHeight = 800, panelWidth = 640;
static const Colour ink { 0xff1b1d1e }, black { 0xff17191a }, lit { 0xfff6e7b4 }, red { 0xffb5342a },
                    pale { 0xffe4e6e0 }, dim { 0xff9aa5a8 };
// Read from the drawing in the manual: the scale takes up 220 degrees, with its middle at the top.
static constexpr float sweep = MathConstants<float>::pi * 220 / 180, knobSweep = MathConstants<float>::pi * 280 / 180;

static float dialAngle (double x) { return ((float) x - 0.5f) * sweep; }

PanelLook::PanelLook()
{
    setColour (Slider::textBoxTextColourId, pale); setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (ComboBox::backgroundColourId, black); setColour (ComboBox::textColourId, pale); setColour (ComboBox::outlineColourId, dim.withAlpha (0.4f));
    setColour (ComboBox::arrowColourId, dim);
    setColour (PopupMenu::backgroundColourId, black); setColour (PopupMenu::textColourId, pale);
    setColour (PopupMenu::highlightedBackgroundColourId, lit); setColour (PopupMenu::highlightedTextColourId, ink);
    setColour (TextEditor::backgroundColourId, black); setColour (TextEditor::textColourId, lit);
}

void PanelLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre(); const float radius = (float) jmin (w, h) / 2 / 1.2f;
    art::knob (g, c, radius, start + pos * (end - start));
    if (s.hasKeyboardFocus (true)) { g.setColour (red); g.drawEllipse (Rectangle<float> (2 * radius, 2 * radius).withCentre (c).expanded (1.5f), 1.2f); }
}

void PanelLook::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    // A slot cut in the plate, with an aluminium knob riding in it.
    const auto slot = Rectangle<float> ((float) x, (float) y + (float) h / 2 - 2.5f, (float) w, 5);
    g.setColour (Colours::white.withAlpha (0.14f)); g.fillRoundedRectangle (slot.translated (0, 1), 2.5f); g.setColour (Colour (0xff08090a)); g.fillRoundedRectangle (slot, 2.5f);
    g.setColour (lit.withAlpha (0.55f)); g.fillRoundedRectangle (slot.withRight (pos).reduced (0, 1.5f), 1);
    art::round (g, art::thumb(), { pos, slot.getCentreY() }, s.hasKeyboardFocus (true) ? 9.5f : 8.5f);
}

void PanelLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colour (0xff0d0f10)); g.fillRoundedRectangle (r, 3);
    g.setColour (box.hasKeyboardFocus (true) ? lit : Colours::white.withAlpha (0.16f)); g.drawRoundedRectangle (r, 3, 1);
    Path arrow; const float cx = (float) w - 15, cy = (float) h / 2; arrow.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.5f); g.setColour (dim); g.fillPath (arrow);
}

void PanelLook::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const auto style = b.getName();
    if (style == "tick")
    {
        const Point<float> c (12, r.getCentreY()); g.setColour (Colours::white.withAlpha (over ? 0.45f : 0.22f)); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
        g.setColour (Colour (0xff08090a)); g.fillEllipse (Rectangle<float> (13.6f, 13.6f).withCentre (c)); art::lamp (g, c, 5, lit, on ? 1.0f : 0.0f);
        g.setColour (pale); g.setFont (FontOptions (14.0f)); g.drawText (b.getButtonText(), r.withTrimmedLeft (28), Justification::centredLeft);
        return;
    }
    const auto c = r.getCentre(); const float radius = jmin (r.getWidth(), r.getHeight()) / 2 / 1.2f;
    art::round (g, style == "lever" ? on ? art::lever_up() : art::lever_down() : on ? art::button_down() : art::button_up(), c, radius);
    if (over || b.hasKeyboardFocus (true)) { g.setColour (red.withAlpha (0.6f)); g.drawEllipse (Rectangle<float> (2 * radius, 2 * radius).withCentre (c).expanded (1), 1.2f); }
}

DialView::DialView (OscillatorProcessor& p) : processor (p), dial (*p.state.getParameter ("dial"))
{
    setTooltip ("Drag round the dial. Wheel: turn it; with Shift, five times finer. Double-click: type a frequency.");
    setTitle ("Frequency"); setMouseCursor (MouseCursor::DraggingHandCursor);
}

float DialView::angleAt (Point<float> p) const { return getLocalBounds().toFloat().getCentre().getAngleToPoint (p); }

void DialView::turn (double by) { position = jlimit (0.0, 1.0, position + by); dial.setValueNotifyingHost ((float) position); }

void DialView::mouseDown (const MouseEvent& e)
{
    turning = getLocalBounds().toFloat().getCentre().getDistanceFrom (e.position) < (float) getWidth() * 0.5f;
    if (! turning) return;
    entry.reset(); last = angleAt (e.position); position = dial.getValue(); dial.beginChangeGesture();
}
void DialView::mouseDrag (const MouseEvent& e)
{
    if (! turning) return;
    const float now = angleAt (e.position), by = std::remainder (now - last, MathConstants<float>::twoPi);
    last = now; turn (by / sweep * (e.mods.isShiftDown() ? 0.2 : 1.0));
}
void DialView::mouseUp (const MouseEvent&) { if (turning) dial.endChangeGesture(); turning = false; }

void DialView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    // With Shift, some systems report the wheel as sideways.
    const float by = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : w.deltaX;
    if (by == 0 || turning) return;
    position = dial.getValue(); dial.beginChangeGesture(); turn (by * (e.mods.isShiftDown() ? 0.01 : 0.05)); dial.endChangeGesture();
}

void DialView::mouseDoubleClick (const MouseEvent&)
{
    entry = std::make_unique<TextEditor>();
    addAndMakeVisible (*entry);
    entry->setBounds (getLocalBounds().withSizeKeepingCentre (120, 30)); entry->setFont (FontOptions (19.0f)); entry->setJustification (Justification::centred);
    entry->setInputRestrictions (9, "0123456789.");
    entry->setText (String (dial.convertFrom0to1 (dial.getValue()), 1)); entry->selectAll(); entry->grabKeyboardFocus();
    const Component::SafePointer<DialView> safe (this);
    auto close = [safe] { MessageManager::callAsync ([safe] { if (auto* d = safe.getComponent()) d->entry.reset(); }); };
    entry->onReturnKey = [this, close]
    {
        const float hz = entry->getText().getFloatValue();
        if (hz > 0) { dial.beginChangeGesture(); dial.setValueNotifyingHost (dial.convertTo0to1 (jlimit (20.0f, 20000.0f, hz))); dial.endChangeGesture(); }
        close();
    };
    entry->onEscapeKey = close; entry->onFocusLost = close;
}

void DialView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3);
    const auto c = r.getCentre(); const float R = r.getWidth() / 2;
    // The main scale.
    g.setColour (ink);
    const float edge = R * 0.86f;
    for (int decade = 1; decade <= 4; ++decade)
        for (int k = 10; k < 100; k += (k < 20 ? 1 : k < 50 ? 2 : 5))
        {
            const double hz = k / 10.0 * std::pow (10.0, decade), x = bfo::toDial (hz);
            if (x < -1e-6 || x > 1 + 1e-6) continue;
            const bool whole = k % 10 == 0, half = k % 5 == 0;
            const float a = dialAngle (x);
            g.drawLine ({ c.getPointOnCircumference (edge, a), c.getPointOnCircumference (edge - R * (whole ? 0.075f : half ? 0.055f : 0.035f), a) }, whole ? 1.5f : 0.8f);
        }
    g.setFont (FontOptions (R * 0.066f));
    for (int hz : { 20, 30, 50, 70, 100, 150, 200, 300, 500, 700, 1000, 1500, 2000, 3000, 5000, 7000, 10000, 15000, 20000 })
        g.drawText (String (hz), Rectangle<float> (60, 16).withCentre (c.getPointOnCircumference (R * 0.70f, dialAngle (bfo::toDial (hz)))), Justification::centred);
    g.setFont (FontOptions (R * 0.06f));

    // The increment scale.
    const auto strip = Rectangle<float> (R * 0.9f, 4).withCentre (c.translated (0, R * 0.62f));
    g.drawLine (strip.getX(), strip.getY(), strip.getRight(), strip.getY(), 2);
    for (int i = -50; i <= 50; i += 5)
    {
        const float x = jmap ((float) i, -50.0f, 50.0f, strip.getX(), strip.getRight());
        g.drawLine (x, strip.getY(), x, strip.getY() + (i % 10 == 0 ? 8.0f : 5.0f), 1);
        if (i % 25 == 0) g.drawText ((i > 0 ? "+" : "") + String (i), Rectangle<float> (40, 14).withCentre ({ x, strip.getY() + 16 }), Justification::centred);
    }
    g.drawText ("Cycles per second", Rectangle<float> (R, 14).withCentre (c.translated (0, R * 0.78f)), Justification::centred);
    const float inc = processor.state.getRawParameterValue ("increment")->load(), ix = jmap (inc, -50.0f, 50.0f, strip.getX(), strip.getRight());
    g.setColour (red); g.drawLine (ix, strip.getY() - 9, ix, strip.getY() + 8, 2);

    // The pointer. While the tone is somewhere else, as when it wobbles, a red hand shows where.
    const auto hand = [&] (double x, Colour colour, float width)
    {
        if (x < -0.06 || x > 1.06) return;
        g.setColour (colour); g.drawLine ({ c.getPointOnCircumference (R * 0.45f, dialAngle (x)), c.getPointOnCircumference (R * 0.84f, dialAngle (x)) }, width);
    };
    const double now = std::abs ((double) processor.shownHz.load());
    const bool keys = processor.state.getRawParameterValue ("keys")->load() > 0.5f;
    const double set = keys ? jlimit (-0.05, 1.05, (double) processor.shownDial.load()) : (double) dial.getValue(), tone = now > 0 ? jlimit (-0.05, 1.05, bfo::toDial (jmax (1.0, now))) : 0.0;
    if (std::abs (tone - set) > 0.004) hand (tone, red.withAlpha (0.75f), 3);
    hand (set, ink, 2);

    art::turned (g, art::hubs(), 48, dialAngle (set), c, R * 0.31f);
    g.setColour (lit); g.setFont (FontOptions (R * 0.115f, Font::bold));
    g.drawText (now >= 10000 ? String (roundToInt (now)) : String (now, 1), Rectangle<float> (R * 0.6f, R * 0.3f).withCentre (c), Justification::centred);
}

void MeterView::paint (Graphics& g)
{
    const auto glass = getLocalBounds().toFloat().reduced (14, 14).withTrimmedBottom (26);
    Graphics::ScopedSaveState clip (g); g.reduceClipRegion (glass.toNearestInt());
    const Point<float> pivot (glass.getCentreX(), glass.getBottom() + 34); const float R = glass.getHeight() + 14, span = 0.88f;
    auto angle = [&] (float x) { return (x - 0.5f) * span * 1.6f; };
    g.setFont (FontOptions (10.0f));
    // Full deflection is the voltage, and the level, that the attenuator is set to.
    for (int db : { 0, -1, -2, -3, -5, -7, -10, -15, -20, -40 })
    {
        const float a = angle (std::pow (10.0f, (float) db / 20));
        g.drawLine ({ pivot.getPointOnCircumference (R, a), pivot.getPointOnCircumference (R - 7, a) }, 1.2f);
        if (db == 0 || db == -3 || db == -5 || db == -10 || db == -20) g.drawText (String (db), Rectangle<float> (26, 12).withCentre (pivot.getPointOnCircumference (R + 8, a)), Justification::centred);
    }
    g.drawText ("dB", glass.withTrimmedTop (glass.getHeight() * 0.58f).withHeight (12), Justification::centred);
    const float x = jlimit (0.0f, 1.08f, processor.shownMeter.load());
    const Line<float> needle (pivot, pivot.getPointOnCircumference (R - 3, angle (x)));
    g.setColour (Colours::black.withAlpha (0.18f)); g.drawLine (Line<float> (needle.getStart().translated (2, 3), needle.getEnd().translated (2, 3)), 1.6f); g.setColour (red); g.drawLine (needle, 1.6f);
}

void OscillatorEditor::words (const String& t, Rectangle<int> r, float size, bool light) { captions.push_back ({ t, r, size, light }); }

void OscillatorEditor::panelKnob (const char* id, const String& caption, Point<int> c, int size, StringArray marks, const String& foot)
{
    auto* k = knobs.add (new Knob);
    auto& s = k->slider;
    s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (MathConstants<float>::twoPi - knobSweep / 2, MathConstants<float>::twoPi + knobSweep / 2, true);
    s.setTitle (caption); s.setPopupDisplayEnabled (true, true, this);
    k->link = std::make_unique<State::SliderAttachment> (processor.state, id, s);
    k->marks = marks;
    content.addAndMakeVisible (s); s.setBounds (Rectangle<int> (size, size).expanded (size / 10).withCentre (c)); k->size = size;
    const int lines = caption.containsChar ('\n') ? 2 : 1;
    words (caption, Rectangle<int> (130, 14 * lines).withCentre ({ c.x, c.y - size / 2 - (marks.isEmpty() ? 8 : 24) - 7 * lines }), 12);
    if (foot.isNotEmpty()) words (foot, Rectangle<int> (110, 14).withCentre ({ c.x, c.y + size / 2 + 22 }), 12);
}

void OscillatorEditor::panelSwitch (const char* id, const String& caption, Point<int> c, const char* style)
{
    auto* t = toggles.add (new Toggle);
    const bool lever = String (style) == "lever"; const int size = lever ? 44 : 34;
    t->button.setName (style); t->button.setTitle (caption.replaceCharacter ('\n', ' ')); t->button.setTooltip (t->button.getTitle());
    t->link = std::make_unique<State::ButtonAttachment> (processor.state, id, t->button);
    content.addAndMakeVisible (t->button); t->button.setBounds (Rectangle<int> (size, size).expanded (size / 10).withCentre (c));
    const int lines = caption.containsChar ('\n') ? 2 : 1;
    words (caption, Rectangle<int> (110, 14 * lines).withCentre ({ c.x, c.y - size / 2 - 7 * lines - (lever ? 16 : 2) }), 12);
    if (lever) { words ("On", Rectangle<int> (40, 12).withCentre ({ c.x, c.y - 31 }), 10.5f); words ("Off", Rectangle<int> (40, 12).withCentre ({ c.x, c.y + 32 }), 10.5f); }
}

void OscillatorEditor::addition (const char* id, const String& caption, Rectangle<int> r)
{
    auto* p = processor.state.getParameter (id);
    if (dynamic_cast<AudioParameterBool*> (p) != nullptr)
    {
        auto* t = toggles.add (new Toggle);
        t->button.setName ("tick"); t->button.setButtonText (caption);
        t->link = std::make_unique<State::ButtonAttachment> (processor.state, id, t->button);
        content.addAndMakeVisible (t->button); t->button.setBounds (r); return;
    }
    words (caption, r.withWidth (96), 14, true);
    r.removeFromLeft (100);
    if (auto* c = dynamic_cast<AudioParameterChoice*> (p))
    {
        auto* m = menus.add (new Menu);
        m->box.addItemList (c->choices, 1); m->box.setTitle (caption);
        m->link = std::make_unique<State::ComboBoxAttachment> (processor.state, id, m->box);
        content.addAndMakeVisible (m->box); m->box.setBounds (r); return;
    }
    auto* k = knobs.add (new Knob);
    k->slider.setSliderStyle (Slider::LinearHorizontal); k->slider.setTextBoxStyle (Slider::TextBoxRight, false, 58, 20);
    k->slider.setColour (Slider::trackColourId, lit.withAlpha (0.6f)); k->slider.setColour (Slider::backgroundColourId, black); k->slider.setColour (Slider::thumbColourId, pale);
    k->slider.setTitle (caption);
    k->link = std::make_unique<State::SliderAttachment> (processor.state, id, k->slider);
    content.addAndMakeVisible (k->slider); k->slider.setBounds (r);
}

OscillatorEditor::OscillatorEditor (OscillatorProcessor& p) : AudioProcessorEditor (p), processor (p), dial (p), meter (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content); content.setInterceptsMouseClicks (false, true);
    content.addAndMakeVisible (dial); dial.setBounds (165, 210, 310, 310);
    content.addAndMakeVisible (meter); meter.setBounds (215, 26, 210, 160);

    words ("Beat Frequency Oscillator", { 28, 34, 180, 18 }, 14);
    words ("after the Type 1022", { 28, 52, 180, 16 }, 12);

    panelSwitch ("scan", "Automatic\nScanning", { 84, 180 }, "lever");
    panelKnob ("increment", "Frequency\nIncrement", { 84, 350 }, 62, {});             // its scale is at the foot of the dial, as on the original
    panelSwitch ("reference", "1000 c/s\nRef. Signal", { 84, 500 }, "button");

    panelKnob ("attenuator", "Attenuator", { 552, 134 }, 74, { "-100", "-90", "-80", "-70", "-60", "-50", "-40", "-30", "-20", "-10", "0" }, "dB");
    panelKnob ("compvolts", "Compressor\nVoltage", { 552, 350 }, 58, { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" });

    panelKnob ("modfreq", "Modulation\nFrequency", { 88, 672 }, 80, { "Off", "Ext.", "1", "1.6", "2.5", "4", "6.3", "10", "16", "25" }, "c/s");
    panelSwitch ("stop", "Oscillator\nStop", { 186, 592 }, "button");
    panelKnob ("deviation", "Frequency\nDeviation", { 256, 672 }, 64, { "0", "10", "16", "25", "40", "63", "100", "160", "250" }, String::fromUTF8 ("\xc2\xb1 c/s"));
    panelKnob ("compspeed", "Compressor\nSpeed", { 406, 672 }, 64, { "Off", "30", "100", "300", "1000" }, "dB/s");
    panelKnob ("level", "Output\nLevel", { 552, 672 }, 80, { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" });

    // Everything the original did not have is kept off its panel.
    const int x = panelWidth + 24, w = designWidth - panelWidth - 44; int y = 24;
    auto heading = [&] (const char* t) { headings.push_back ({ t, y }); y += 28; };
    auto row = [&] (const char* id, const char* t) { addition (id, t, { x, y, w, 25 }); y += 31; };
    heading ("Presets");
    presets.addItemList (OscillatorProcessor::presetNames(), 1); presets.setTextWhenNothingSelected ("Choose a starting point"); presets.setTitle ("Presets");
    presets.onChange = [this] { processor.usePreset (presets.getSelectedItemIndex()); };
    content.addAndMakeVisible (presets); presets.setBounds (x, y, w, 26); y += 44;
    keyboardY = y; heading ("Keyboard");
    row ("keys", "Keys"); row ("glide", "Glide, s"); row ("gate", "Start / stop, s"); y += 10;
    heading ("Wobble");
    row ("shape", "Shape"); row ("clock", "Timing"); row ("rate", "Free, c/s"); row ("beats", "Tempo, beats");
    row ("follow", "Deviation follows the note"); row ("restart", "Starts afresh with each key"); y += 10;
    heading ("Scanning motor");
    row ("scanmode", "Travel"); row ("scanto", "From dial to"); row ("scantime", "Seconds"); y += 10;
    heading ("Other");
    row ("onplay", "Start afresh when the song plays"); row ("hum", "Hum and noise");

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designWidth / designHeight);
    setResizeLimits (designWidth * 2 / 3, designHeight * 2 / 3, designWidth * 2, designHeight * 2);
    setSize (designWidth, designHeight);
    startTimerHz (30);
}

void OscillatorEditor::timerCallback()
{
    const int heard = processor.notesHeard; glow = heard != notesSeen ? 12 : jmax (0, glow - 1); notesSeen = heard;
    const auto refresh = [this] (Rectangle<float> r) { repaint (r.transformedBy (content.getTransform()).getSmallestIntegerContainer()); };
    refresh ({ designWidth - 160.0f, (float) keyboardY - 6, 156, 36 }); refresh ({ 490, 420, 124, 60 });
    dial.repaint(); meter.repaint();
}

void OscillatorEditor::resized()
{
    content.setBounds (0, 0, designWidth, designHeight);
    content.setTransform (AffineTransform::scale ((float) getWidth() / designWidth));
}

/** The metal and all the lettering that never changes. */
void OscillatorEditor::paintFront (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (art::front(), Rectangle<float> (0, 0, designWidth, designHeight));
    for (auto& c : captions)
    {
        g.setColour (c.light ? pale.withAlpha (0.8f) : ink); g.setFont (FontOptions (c.size));
        if (c.light) g.drawText (c.text, c.area, Justification::centredLeft);
        else g.drawFittedText (c.text, c.area, Justification::centred, 2);
    }
    g.setFont (FontOptions (11.0f)); g.setColour (ink);
    for (auto* k : knobs) for (int i = 0; i < k->marks.size(); ++i)
    {
        const auto c = k->slider.getBounds().toFloat().getCentre();
        const float a = ((float) i / (float) (k->marks.size() - 1) - 0.5f) * knobSweep, R = (float) k->size / 2;
        g.fillEllipse (Rectangle<float> (3, 3).withCentre (c.getPointOnCircumference (R + 3, a)));
        g.drawText (k->marks[i], Rectangle<float> (34, 12).withCentre (c.getPointOnCircumference (R + 15, a)), Justification::centred);
    }
    for (auto& [text, y] : headings) { g.setColour (lit); g.setFont (FontOptions (15.0f, Font::bold)); g.drawText (text, panelWidth + 24, y, 200, 20, Justification::centredLeft); }
}

void OscillatorEditor::paint (Graphics& g)
{
    // Kept at the size it is shown, as the meter and dial redraw parts of it thirty times a second.
    const float dense = jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = roundToInt ((float) getWidth() * dense), h = roundToInt ((float) getHeight() * dense);
    if (background.getWidth() != w || background.getHeight() != h)
    {
        background = Image (Image::RGB, w, h, false); Graphics b (background);
        b.addTransform (AffineTransform::scale ((float) w / designWidth, (float) h / designHeight)); paintFront (b);
    }
    g.drawImage (background, getLocalBounds().toFloat());
    g.addTransform (content.getTransform());

    // Brightens with the compressor's hold on the tone.
    const float held = processor.shownReduction.load() / 50;
    art::lamp (g, { 552, 446 }, 8, red, held > 0.002f ? jmin (1.0f, 0.3f + held) : 0.0f);
    g.setColour (ink); g.setFont (FontOptions (11.0f)); g.drawText (held > 0.002f ? "-" + String (roundToInt (held * 50)) + " dB" : "Compressor", Rectangle<float> (90, 14).withCentre ({ 552, 468 }), Justification::centred);

    // Lights for each note that arrives, whatever Keys is set to.
    const int last = processor.lastNote; art::lamp (g, { designWidth - 30.0f, (float) keyboardY + 10 }, 5.5f, lit, (float) glow / 12);
    g.setColour (pale.withAlpha (0.8f)); g.setFont (FontOptions (13.0f));
    g.drawText (last < 0 ? "no MIDI yet" : "MIDI  " + MidiMessage::getMidiNoteName (last, true, true, 3), designWidth - 150, keyboardY, 104, 20, Justification::centredRight);
}
