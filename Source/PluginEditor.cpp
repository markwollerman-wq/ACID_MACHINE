#include "PluginEditor.h"

using namespace amui;
using namespace acid;

//==============================================================================
//  Palette + look and feel (the Ground Shake design)
//==============================================================================
juce::Colour amui::kindColour (Kind k)
{
    switch (k)
    {
        case Kind::sparse: return blue;
        case Kind::half:   return yellow;
        case Kind::stabs:  return juce::Colour (0xffb48cff);
        case Kind::threeQ: return juce::Colour (0xffff8a3d);
        case Kind::full:   return red;
        case Kind::riser:
        default:           return green;
    }
}

void amui::ledPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius, float glow)
{
    g.setGradientFill (juce::ColourGradient (panelTop, r.getX(), r.getY(), panelBot, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    auto gloss = r.withHeight (r.getHeight() * 0.35f).reduced (2.0f, 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), gloss.getX(), gloss.getY(),
                                             juce::Colours::white.withAlpha (0.0f), gloss.getX(), gloss.getBottom(), false));
    g.fillRoundedRectangle (gloss, radius - 2.0f);
    for (auto [w, a] : { std::pair { 7.0f, 0.06f }, { 4.0f, 0.14f }, { 2.0f, 0.35f } })
    {
        g.setColour (red.withAlpha (a * glow));
        g.drawRoundedRectangle (r, radius, w);
    }
    g.setColour (red.withAlpha (0.95f * glow));
    g.drawRoundedRectangle (r, radius, 1.0f);
}

LedLookAndFeel::LedLookAndFeel()
{
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, panelBot);
    setColour (juce::ComboBox::outlineColourId, red.withAlpha (0.5f));
    setColour (juce::ComboBox::arrowColourId, red);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff101014));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, redDim);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
}

void LedLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xff3a0a0a) : panelTop, r.getX(), r.getY(),
                                             on ? juce::Colour (0xff1a0303) : panelBot, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    const float glow = ! b.isEnabled() ? 0.15f : (on ? 1.0f : (over ? 0.6f : 0.35f));
    if (on)
        for (auto [w, a] : { std::pair { 6.0f, 0.10f }, { 3.0f, 0.25f } })
        {
            g.setColour (red.withAlpha (a));
            g.drawRoundedRectangle (r, 6.0f, w);
        }
    g.setColour (red.withAlpha (glow * (down ? 1.0f : 0.9f)));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
}

void LedLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? juce::Colours::white : (b.isEnabled() ? text : muted.withAlpha (0.5f)));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

juce::Font LedLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::Font (juce::FontOptions (juce::jmin (14.0f, h * 0.46f), juce::Font::bold));
}

void LedLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
    g.setGradientFill (juce::ColourGradient (panelTop, 0, 0, panelBot, 0, (float) h, false));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (red.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 4.0f);
    g.setColour (red);
    g.fillPath (arrow);
}

juce::Font LedLookAndFeel::getComboBoxFont (juce::ComboBox&) { return juce::Font (juce::FontOptions (14.0f, juce::Font::bold)); }

void LedLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (size, size);
    const float ang = a0 + pos * (a1 - a0);
    const float arcR = size * 0.5f - 3.0f;
    juce::Path track;
    track.addCentredArc (c.getCentreX(), c.getCentreY(), arcR, arcR, 0.0f, a0, a1, true);
    g.setColour (juce::Colour (0xff222228));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path arc;
    arc.addCentredArc (c.getCentreX(), c.getCentreY(), arcR, arcR, 0.0f, a0, ang, true);
    const bool on = s.isEnabled();
    for (auto [wd, al] : { std::pair { 8.0f, 0.10f }, { 5.0f, 0.22f } })
    {
        g.setColour (red.withAlpha (on ? al : al * 0.4f));
        g.strokePath (arc, juce::PathStrokeType (wd, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (on ? red : redDim);
    g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    auto knob = c.reduced (size * 0.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a31), knob.getCentreX(), knob.getY(),
                                             juce::Colour (0xff060608), knob.getCentreX(), knob.getBottom(), false));
    g.fillEllipse (knob);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (knob, 1.0f);
    const float pr = knob.getWidth() * 0.5f;
    const juce::Point<float> p0 (c.getCentreX() + std::sin (ang) * pr * 0.35f, c.getCentreY() - std::cos (ang) * pr * 0.35f);
    const juce::Point<float> p1 (c.getCentreX() + std::sin (ang) * pr * 0.85f, c.getCentreY() - std::cos (ang) * pr * 0.85f);
    g.setColour (red.withAlpha (0.35f));
    g.drawLine ({ p0, p1 }, 5.0f);
    g.setColour (on ? red.brighter (0.3f) : muted);
    g.drawLine ({ p0, p1 }, 2.0f);
}

void LedLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                    int thumbStart, int thumbSize, bool over, bool)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    g.setColour (juce::Colour (0xff121216));
    g.fillRoundedRectangle (r, 3.0f);
    auto t = vertical ? juce::Rectangle<float> (r.getX(), (float) thumbStart, r.getWidth(), (float) thumbSize)
                      : juce::Rectangle<float> ((float) thumbStart, r.getY(), (float) thumbSize, r.getHeight());
    g.setColour (red.withAlpha (over ? 0.8f : 0.5f));
    g.fillRoundedRectangle (t.reduced (1.0f), 3.0f);
}

amui::Knob::Knob (const juce::String& name) : label (name)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (0.0, 1.0);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void amui::Knob::resized()
{
    slider.setBounds (getLocalBounds().reduced (0, 16));
}

void amui::Knob::paint (juce::Graphics& g)
{
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (label, getLocalBounds().removeFromTop (14), juce::Justification::centred);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f));
    const auto v = slider.getValue();
    g.drawText (format ? format (v) : juce::String (juce::roundToInt (v * 100)) + "%", getLocalBounds().removeFromBottom (14),
                juce::Justification::centred);
}

//==============================================================================
//  Drag chips
//==============================================================================
void DragChip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = isEnabled();
    g.setColour ((dragging ? red.withAlpha (0.25f) : juce::Colour (0xff1c0d0d)).withMultipliedAlpha (on ? 1.0f : 0.4f));
    g.fillRoundedRectangle (r, 6.0f);
    const float dash[] = { 4.0f, 3.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, p, dash, 2);
    g.setColour (red.withAlpha (on ? 0.9f : 0.3f));
    g.fillPath (dashed);
    // grip dots
    g.setColour (red.withAlpha (on ? 0.8f : 0.3f));
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (r.getX() + 7.0f + j * 4.0f, r.getCentreY() - 5.0f + i * 4.0f, 2.0f, 2.0f);
    g.setColour (on ? text : muted);
    g.setFont (juce::FontOptions (juce::jmin (12.5f, r.getHeight() * 0.45f), juce::Font::bold));
    g.drawFittedText (label, r.withTrimmedLeft (14.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void DragChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5 || ! makeFile || ! isEnabled()) return;
    dragging = true;
    repaint();
    const auto f = makeFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                   [safe = juce::Component::SafePointer<DragChip> (this)]
                                                                   { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

//==============================================================================
//  Section strip
//==============================================================================
float SectionStrip::xForBar (double bar) const
{
    const int bars = juce::jmax (1, proc.getSettings().shape.bars);
    return 8.0f + (float) (bar / bars) * ((float) getWidth() - 16.0f);
}

int SectionStrip::barForX (float x) const
{
    const int bars = juce::jmax (1, proc.getSettings().shape.bars);
    return juce::jlimit (0, bars, (int) std::round ((x - 8.0f) / ((float) getWidth() - 16.0f) * bars));
}

int SectionStrip::borderBar (int which) const
{
    const auto& s = proc.getSettings().shape;
    if (s.intro) return which == 0 ? s.stab4End : (which == 1 ? s.stab2End : s.stab1End);
    return which == 0 ? s.sparseEnd : (which == 1 ? s.halfEnd : s.threeEnd);
}

int SectionStrip::borderAt (float x) const
{
    const auto& s = proc.getSettings().shape;
    if (! s.build && ! s.intro) return -1;
    // the last border first, so when borders sit together you can still pull the sections open
    for (int i = 2; i >= 0; --i)
        if (std::abs (x - xForBar (borderBar (i))) < 7.0f) return i;
    return -1;
}

juce::Rectangle<float> SectionStrip::lane() const
{
    return { 8.0f, 16.0f, (float) getWidth() - 16.0f, (float) getHeight() - 30.0f };
}

int SectionStrip::hitAt (float x) const
{
    const int bar = (int) std::floor ((x - 8.0f) / ((float) getWidth() - 16.0f) * juce::jmax (1, proc.getSettings().shape.bars));
    for (auto& h : acid::hits (proc.getSettings().shape)) if (h.bar == bar) return bar;
    return -1;
}

int SectionStrip::quartersForY (float y) const
{
    const auto l = lane();
    const float f = (l.getBottom() - 2.0f - y) / (l.getHeight() - 4.0f);
    return juce::jlimit (1, 4, (int) std::ceil (f * 4.0f - 0.001f));
}

void SectionStrip::setHit (int bar, int quarters)
{
    auto s = proc.getSettings().shape;
    int def = 4;
    for (auto& h : acid::hits (s)) if (h.bar == bar) def = h.defaultQuarters;
    if (quarters <= 0 || quarters == def) s.hitDensity.erase (bar);
    else s.hitDensity[bar] = quarters;
    if (s.hitDensity != proc.getSettings().shape.hitDensity) proc.setShape (s, false);
}

void SectionStrip::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (borderAt (e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                    : (hitAt (e.position.x) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
}

void SectionStrip::mouseUp (const juce::MouseEvent& e)
{
    // a plain click on a hit steps it 1/4 -> 1/2 -> 3/4 -> full -> 1/4
    if (editBar >= 0 && ! painted && ! e.mods.isPopupMenu() && ! e.mods.isAltDown())
        for (auto& h : acid::hits (proc.getSettings().shape))
            if (h.bar == editBar) { setHit (editBar, h.quarters % 4 + 1); break; }
    dragBorder = -1;
    editBar = -1;
    painted = false;
}

void SectionStrip::mouseDown (const juce::MouseEvent& e)
{
    editBar = -1;
    painted = false;
    dragBorder = borderAt (e.position.x);
    if (dragBorder < 0)
    {
        editBar = hitAt (e.position.x);
        if (editBar >= 0 && (e.mods.isPopupMenu() || e.mods.isAltDown()))   // right / Alt-click: back to the default
        {
            setHit (editBar, 0);
            editBar = -1;
        }
        return;
    }
    // borders on top of each other: moving left takes the lowest one that sits there
    while (dragBorder > 0 && borderBar (dragBorder - 1) == borderBar (dragBorder) && e.position.x < xForBar (borderBar (dragBorder)))
        --dragBorder;
}

void SectionStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBorder < 0)
    {
        // drag on the hits: set their height (density) to where the mouse is - sweep to paint a ramp
        if (editBar < 0 || e.getDistanceFromDragStart() < 3) return;
        painted = true;
        const int bar = hitAt (e.position.x);
        if (bar >= 0) setHit (bar, quartersForY (e.position.y));
        return;
    }
    auto s = proc.getSettings().shape;
    const int bar = juce::jlimit (0, s.bodyBars(), barForX (e.position.x));
    const auto before = proc.getSettings().shape;
    if (s.intro)
    {
        // every-4 hits in whole 4-bar steps, every-2 hits in whole 2-bar steps, the later blocks keep their size
        const int len2 = s.stab2End - s.stab4End, len1 = s.stab1End - s.stab2End;
        if (dragBorder == 0)
        {
            s.stab4End = juce::jlimit (0, (s.bodyBars() / 4) * 4, (int) std::round (bar / 4.0) * 4);
            s.stab2End = juce::jmin (s.bodyBars(), s.stab4End + len2);
            s.stab1End = juce::jmin (s.bodyBars(), s.stab2End + len1);
        }
        else if (dragBorder == 1)
        {
            s.stab2End = juce::jmax (s.stab4End, s.stab4End + (int) std::round ((bar - s.stab4End) / 2.0) * 2);
            s.stab1End = juce::jmin (s.bodyBars(), s.stab2End + len1);
        }
        else
            s.stab1End = juce::jmax (s.stab2End, bar);
        clampBorders (s);
        if (s.stab4End != before.stab4End || s.stab2End != before.stab2End || s.stab1End != before.stab1End)
            proc.setShape (s, false);
        return;
    }
    int* b[] = { &s.sparseEnd, &s.halfEnd, &s.threeEnd };
    *b[dragBorder] = bar;
    for (int i = dragBorder + 1; i < 3; ++i) *b[i] = juce::jmax (*b[i], bar);        // keep them in order
    for (int i = dragBorder - 1; i >= 0; --i) *b[i] = juce::jmin (*b[i], bar);
    if (s.sparseEnd != before.sparseEnd || s.halfEnd != before.halfEnd || s.threeEnd != before.threeEnd)
        proc.setShape (s, false);
}

void SectionStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto& s = proc.getSettings().shape;
    const int bars = juce::jmax (1, s.bars);
    auto lane = juce::Rectangle<float> (8.0f, 16.0f, r.getWidth() - 16.0f, r.getHeight() - 30.0f);
    g.setColour (juce::Colour (0xff0d0d11));
    g.fillRoundedRectangle (lane, 5.0f);
    for (auto& sec : sections (s))
    {
        auto block = juce::Rectangle<float>::leftTopRightBottom (xForBar (sec.start) + 1.0f, lane.getY() + 2.0f, xForBar (sec.end) - 1.0f, lane.getBottom() - 2.0f);
        const auto c = kindColour (sec.kind);
        g.setColour (c.withAlpha (0.22f));
        g.fillRoundedRectangle (block, 4.0f);
        g.setColour (c.withAlpha (0.9f));
        g.drawRoundedRectangle (block, 4.0f, 1.3f);
        juce::String label = kindName (sec.kind);
        if (sec.kind == Kind::stabs)
        {
            const int n = (sec.end - sec.start + sec.period - 1) / sec.period;
            label = (sec.period == 1 ? juce::String ("EVERY BAR") : "EVERY " + juce::String (sec.period)) + " x" + juce::String (n);
        }
        if (sec.kind == Kind::riser)
        {
            // 4 home, 2 up, 2 up again
            const auto& L = lift (s.lift);
            for (int k : { 4, 6 })
            {
                const float x = xForBar (sec.start + k);
                g.setColour (c.withAlpha (0.6f));
                g.drawVerticalLine ((int) x, block.getY() + 3.0f, block.getBottom() - 3.0f);
            }
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (c.withAlpha (0.9f));
            g.drawText ("+" + juce::String (L.up1), juce::Rectangle<float> (xForBar (sec.start + 4), block.getBottom() - 13.0f, xForBar (sec.start + 6) - xForBar (sec.start + 4), 11.0f), juce::Justification::centred);
            g.drawText ("+" + juce::String (L.up2), juce::Rectangle<float> (xForBar (sec.start + 6), block.getBottom() - 13.0f, xForBar (sec.start + 8) - xForBar (sec.start + 6), 11.0f), juce::Justification::centred);
            label = "RISER 4-2-2 (" + kindName (sec.riserDensity).toLowerCase() + ")";
        }
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawFittedText (label + "  " + juce::String (sec.start + 1) + "-" + juce::String (sec.end),
                          block.reduced (6.0f, 3.0f).withTrimmedBottom (sec.kind == Kind::riser ? 10.0f : 0.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }
    // the hits: height = how much of the bar each one plays (1/4 ... full); white outline = set by hand
    for (auto& h : acid::hits (s))
    {
        const float x0 = xForBar (h.bar) + 1.0f, x1 = xForBar (h.bar + 1) - 1.0f;
        const float full = lane.getHeight() - 4.0f;
        auto col = juce::Rectangle<float>::leftTopRightBottom (x0, lane.getBottom() - 2.0f - full * h.quarters / 4.0f,
                                                               juce::jmax (x0 + 1.5f, x1), lane.getBottom() - 2.0f);
        const auto c = kindColour (h.kind);
        g.setColour (c.withAlpha (h.overridden ? 0.75f : 0.45f));
        g.fillRect (col);
        if (h.overridden && col.getWidth() >= 3.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawRect (col, 1.0f);
        }
    }
    // draggable borders
    if (s.build || s.intro)
        for (int b : { borderBar (0), borderBar (1), borderBar (2) })
        {
            const float x = xForBar (b);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRoundedRectangle (x - 2.0f, lane.getY() - 2.0f, 4.0f, lane.getHeight() + 4.0f, 2.0f);
        }
    // bar numbers
    int stepBars = 1;
    while ((float) stepBars * (lane.getWidth() / bars) < 22.0f) stepBars *= 2;
    g.setFont (juce::FontOptions (9.5f));
    for (int b = 0; b <= bars; b += stepBars)
    {
        const float x = xForBar (b);
        g.setColour (muted.withAlpha (0.6f));
        g.drawVerticalLine ((int) x, lane.getBottom(), lane.getBottom() + 4.0f);
        if (b < bars) g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 2.0f, lane.getBottom() + 1.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    }
    // preview playhead
    const int slot = proc.getPlayingSlot();
    if (slot >= 0 && slot != AcidMidProcessor::kHistorySlot)
    {
        const float x = xForBar (std::fmod (proc.getPlayBar(), (double) bars));
        g.setColour (juce::Colours::white);
        g.drawVerticalLine ((int) x, lane.getY(), lane.getBottom());
    }
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (s.intro || s.build ? "ARRANGEMENT  -  drag the white borders  |  click a hit: 1/4 > 1/2 > 3/4 > full  |  drag across hits to paint  |  right-click: default"
                                   : juce::String ("ARRANGEMENT"),
                juce::Rectangle<float> (8.0f, 0.0f, r.getWidth() - 16.0f, 14.0f), juce::Justification::centredLeft);
}

//==============================================================================
//  Cards
//==============================================================================
CardView::CardView (AcidMidProcessor& p, int i) : proc (p), index (i)
{
    for (auto* b : { &playButton, &osButton, &lockButton, &saveButton }) addAndMakeVisible (*b);
    addAndMakeVisible (dragMidi);
    addAndMakeVisible (dragOs);
    playButton.onClick = [this]
    {
        if (proc.getPlayingSlot() == index && ! proc.isPlayingTeaser()) proc.stop();
        else proc.play (index, false);
    };
    osButton.onClick = [this]
    {
        if (proc.getPlayingSlot() == index && proc.isPlayingTeaser()) proc.stop();
        else proc.play (index, true);
    };
    lockButton.onClick = [this] { proc.setLocked (index, ! proc.getCard (index).locked); };
    lockButton.setTooltip ("Keep this riff when you press GENERATE");
    saveButton.onClick = [this] { proc.saveCard (index); };
    saveButton.setTooltip ("Save the riff and its _OS teaser (same ID) to Music/WOLLER Acid Mid");
    dragMidi.makeFile = [this] { return proc.fileFor (index, false, true); };
    dragOs.makeFile = [this] { return proc.fileFor (index, true, true); };
    refresh();
}

void CardView::refresh()
{
    const auto& c = proc.getCard (index);
    const bool playing = proc.getPlayingSlot() == index;
    playButton.setToggleState (playing && ! proc.isPlayingTeaser(), juce::dontSendNotification);
    playButton.setButtonText (playing && ! proc.isPlayingTeaser() ? "STOP" : "PLAY");
    osButton.setToggleState (playing && proc.isPlayingTeaser(), juce::dontSendNotification);
    osButton.setButtonText (playing && proc.isPlayingTeaser() ? "STOP" : "PLAY OS");
    lockButton.setToggleState (c.locked, juce::dontSendNotification);
    for (juce::Component* b : { (juce::Component*) &playButton, (juce::Component*) &osButton, (juce::Component*) &lockButton,
                                (juce::Component*) &saveButton, (juce::Component*) &dragMidi, (juce::Component*) &dragOs })
        b->setEnabled (c.valid);
    repaint();
}

void CardView::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto row2 = r.removeFromBottom (28);
    r.removeFromBottom (4);
    auto row1 = r.removeFromBottom (28);
    const int w3 = row1.getWidth() / 3;
    playButton.setBounds (row1.removeFromLeft (w3));
    osButton.setBounds (row1.removeFromLeft (w3));
    lockButton.setBounds (row1);
    dragMidi.setBounds (row2.removeFromLeft (w3 + 6));
    dragOs.setBounds (row2.removeFromLeft (w3 - 2));
    saveButton.setBounds (row2);
}

void CardView::paint (juce::Graphics& g)
{
    const auto& c = proc.getCard (index);
    const bool playing = proc.getPlayingSlot() == index;
    auto r = getLocalBounds().toFloat();
    ledPanel (g, r, 10.0f, c.valid ? (playing ? 1.0f : 0.45f) : 0.2f);
    auto inner = r.reduced (10.0f, 8.0f);
    auto head = inner.removeFromTop (18.0f);
    g.setColour (red);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (juce::String (index + 1).paddedLeft ('0', 2), head.removeFromLeft (26.0f), juce::Justification::centredLeft);
    if (! c.valid)
    {
        g.setColour (muted.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("press GENERATE", inner.withTrimmedBottom (70.0f), juce::Justification::centred);
        return;
    }
    g.setColour (text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (c.id, head.removeFromLeft (64.0f), juce::Justification::centredLeft);
    g.setColour (c.locked ? yellow : muted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (c.locked ? "LOCKED" : (c.riff.cloned ? juce::String ("CLONE") : grooveShort (c.riff.groove).toUpperCase()), head, juce::Justification::centredRight);
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f));
    g.drawFittedText (c.riff.desc, inner.removeFromTop (26.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.8f);

    // piano roll of the whole arrangement, coloured by section
    auto roll = inner.withTrimmedBottom (72.0f);
    g.setColour (juce::Colour (0xff0b0b0e));
    g.fillRoundedRectangle (roll, 5.0f);
    const auto& s = proc.getSettings().shape;
    const int bars = juce::jmax (1, s.bars);
    const auto& notes = c.arranged;
    int lo = 127, hi = 0;
    for (auto& n : notes) { lo = std::min (lo, n.pitch); hi = std::max (hi, n.pitch); }
    if (notes.empty()) { lo = 48; hi = 60; }
    lo -= 1; hi += 1;
    const float rowH = juce::jmin (6.0f, (roll.getHeight() - 8.0f) / (float) (hi - lo + 1));
    const float yTop = roll.getCentreY() - rowH * (hi - lo + 1) * 0.5f;
    const float total = (float) lengthTicks (bars);
    auto secs = sections (s);
    auto kindAt = [&] (int tick)
    {
        const int b = tick / BAR;
        for (auto& sc : secs) if (b >= sc.start && b < sc.end) return sc.kind;
        return Kind::full;
    };
    for (int b = 0; b <= bars; ++b)
    {
        const float x = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) b / bars;
        g.setColour (juce::Colours::white.withAlpha (b % 4 == 0 ? 0.08f : 0.03f));
        g.drawVerticalLine ((int) x, roll.getY() + 2.0f, roll.getBottom() - 2.0f);
    }
    for (auto& n : notes)
    {
        const float x0 = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) n.t / total;
        const float x1 = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) (n.t + n.len) / total;
        const float y = yTop + (float) (hi - n.pitch) * rowH;
        g.setColour (kindColour (kindAt (n.t)).withAlpha (0.45f + 0.55f * n.vel / 127.0f));
        g.fillRect (x0, y, juce::jmax (1.0f, x1 - x0), juce::jmax (1.5f, rowH - 0.5f));
    }
    // section stripe under the roll
    for (auto& sc : secs)
    {
        const float x0 = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) sc.start / bars;
        const float x1 = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) sc.end / bars;
        g.setColour (kindColour (sc.kind).withAlpha (0.8f));
        g.fillRect (x0 + 0.5f, roll.getBottom() - 3.0f, x1 - x0 - 1.0f, 2.0f);
    }
    if (playing)
    {
        const float x = roll.getX() + 3.0f + (roll.getWidth() - 6.0f) * (float) (std::fmod (proc.getPlayBar(), (double) bars) / bars);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawVerticalLine ((int) x, roll.getY() + 2.0f, roll.getBottom() - 2.0f);
    }
}

//==============================================================================
//  History
//==============================================================================
HistoryPanel::HistoryPanel (AcidMidProcessor& p) : proc (p)
{
    list.setModel (this);
    list.setRowHeight (34);
    addAndMakeVisible (list);
    for (auto* b : { &playButton, &cloneButton, &folderButton, &refreshButton }) addAndMakeVisible (*b);
    addAndMakeVisible (dragChip);
    playButton.onClick = [this]
    {
        if (proc.getPlayingSlot() == AcidMidProcessor::kHistorySlot) { proc.stop(); return; }
        if (proc.loadHistoryFile (getSelected())) proc.play (AcidMidProcessor::kHistorySlot, false);
    };
    cloneButton.onClick = [this] { if (getSelected().existsAsFile()) proc.loadCloneSource (getSelected()); };
    cloneButton.setTooltip ("Use this file as the clone source (keeps its rhythm, puts it in your key)");
    folderButton.onClick = [this]
    {
        auto f = proc.getSaveFolder();
        f.createDirectory();
        f.revealToUser();
    };
    refreshButton.onClick = [this] { rescan(); };
    dragChip.makeFile = [this] { return getSelected(); };
    rescan();
}

void HistoryPanel::rescan()
{
    files.clear();
    auto folder = proc.getSaveFolder();
    if (folder.isDirectory())
    {
        auto found = folder.findChildFiles (juce::File::findFiles, true, "*.mid");
        std::sort (found.begin(), found.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = 0; i < juce::jmin (500, found.size()); ++i) files.add (found[i]);
    }
    list.updateContent();
    list.repaint();
    refreshButtons();
}

juce::File HistoryPanel::getSelected() const
{
    const int row = list.getSelectedRow();
    return row >= 0 && row < files.size() ? files[row] : juce::File();
}

void HistoryPanel::refreshButtons()
{
    const bool sel = getSelected().existsAsFile();
    playButton.setEnabled (sel || proc.getPlayingSlot() == AcidMidProcessor::kHistorySlot);
    playButton.setToggleState (proc.getPlayingSlot() == AcidMidProcessor::kHistorySlot, juce::dontSendNotification);
    playButton.setButtonText (proc.getPlayingSlot() == AcidMidProcessor::kHistorySlot ? "STOP" : "PLAY");
    cloneButton.setEnabled (sel);
    dragChip.setEnabled (sel);
}

void HistoryPanel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= files.size()) return;
    const auto& f = files[row];
    if (selected)
    {
        g.setColour (redDim.withAlpha (0.6f));
        g.fillRoundedRectangle (1.0f, 1.0f, (float) w - 2.0f, (float) h - 2.0f, 5.0f);
    }
    g.setColour (f.getFileName().contains ("_OS") ? muted : text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawFittedText (f.getFileNameWithoutExtension(), 6, 2, w - 12, 16, juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText (f.getLastModificationTime().formatted ("%d %b %Y  %H:%M") + "   " + f.getParentDirectory().getFileName(),
                6, 18, w - 12, 13, juce::Justification::centredLeft);
}

void HistoryPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < files.size() && proc.loadHistoryFile (files[row])) proc.play (AcidMidProcessor::kHistorySlot, false);
}

void HistoryPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    r.removeFromTop (22);
    auto bottom = r.removeFromBottom (28);
    r.removeFromBottom (4);
    auto mid = r.removeFromBottom (28);
    r.removeFromBottom (6);
    list.setBounds (r);
    const int w = mid.getWidth() / 3;
    playButton.setBounds (mid.removeFromLeft (w));
    cloneButton.setBounds (mid.removeFromLeft (w));
    dragChip.setBounds (mid);
    folderButton.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2));
    refreshButton.setBounds (bottom);
}

void HistoryPanel::paint (juce::Graphics& g)
{
    ledPanel (g, getLocalBounds().toFloat(), 12.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("PAST FILES", getLocalBounds().reduced (12, 8).removeFromTop (16), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (juce::String (files.size()) + " in Music/WOLLER Acid Mid", getLocalBounds().reduced (12, 8).removeFromTop (16),
                juce::Justification::centredRight);
    if (files.isEmpty())
    {
        g.setColour (muted.withAlpha (0.7f));
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText ("Saved riffs show up here.\nDrop old .mid files on this panel to add them.",
                          getLocalBounds().reduced (20, 60), juce::Justification::centred, 3);
    }
}

//==============================================================================
//  Content
//==============================================================================
namespace
{
    bool prefersFlats (int pc, bool minor)
    {
        static const int mf[] = { 0, 2, 5, 7, 10, 3 }, Mf[] = { 5, 10, 3, 8, 1 };
        if (minor) { for (int x : mf) if (x == pc) return true; }
        else       { for (int x : Mf) if (x == pc) return true; }
        return false;
    }
    const int barChoices[] = { 4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256 };
}

AcidMidContent::AcidMidContent (AcidMidProcessor& p) : proc (p), strip (p), history (p)
{
    setLookAndFeel (&lnf);
    static const char* keyNames[] = { "C", "C# / Db", "D", "D# / Eb", "E", "F", "F# / Gb", "G", "G# / Ab", "A", "A# / Bb", "B" };
    for (int i = 0; i < 12; ++i) keyBox.addItem (keyNames[i], i + 1);
    for (int b : barChoices) barsBox.addItem (juce::String (b) + " bars", b);
    for (int g = 0; g < 4; ++g) grooveBox.addItem (grooveName ((Groove) g), g + 1);
    for (int l = 0; l < NUM_LIFTS; ++l) liftBox.addItem (lift (l).name, l + 1);
    shapeBox.addItem ("FLAT", 1);
    shapeBox.addItem ("BUILD", 2);
    shapeBox.addItem ("INTRO", 3);
    for (auto* c : { &keyBox, &barsBox, &grooveBox, &liftBox, &shapeBox }) addAndMakeVisible (*c);
    for (auto* b : { &minorButton, &majorButton, &scratchButton, &cloneButton, &loadButton, &generateButton,
                     &riseButton, &pedalButton, &pedalPlay, &squareButton })
        addAndMakeVisible (*b);
    addAndMakeVisible (pedalDrag);
    for (auto* k : { &variation, &density, &accents, &stab, &cutoff, &reso, &envMod, &decay, &drive, &volume }) addAndMakeVisible (*k);
    addAndMakeVisible (resetHits);
    stab.slider.setRange (0.0, 4.0, 1.0);
    stab.format = [] (double v)
    {
        static const char* names[] = { "GROW", "1/4 bar", "1/2 bar", "3/4 bar", "FULL" };
        return juce::String (names[juce::jlimit (0, 4, (int) std::round (v))]);
    };
    stab.slider.onValueChange = [this]
    {
        stab.repaint();
        if (updating) return;
        auto s = proc.getSettings().shape;
        s.stabDensity = (int) std::round (stab.slider.getValue());
        proc.setShape (s, false);
    };
    stab.slider.setTooltip ("How much of the bar each intro hit plays: GROW (longer with each stage), or 1/4, 1/2, 3/4, FULL for every hit. Click hits on the strip to set them one by one.");
    resetHits.onClick = [this] { auto s = proc.getSettings().shape; s.hitDensity.clear(); proc.setShape (s, false); };
    resetHits.setTooltip ("Forget the hits you set by hand");
    addAndMakeVisible (strip);
    addAndMakeVisible (history);
    for (int i = 0; i < NUM_CARDS; ++i)
    {
        cards.push_back (std::make_unique<CardView> (proc, i));
        addAndMakeVisible (*cards.back());
    }

    auto keyChanged = [this] (bool minor)
    {
        if (updating) return;
        const int pc = keyBox.getSelectedId() - 1;
        if (pc < 0) return;
        proc.setFlats (prefersFlats (pc, minor));
        proc.setKey ({ pc, minor });
    };
    keyBox.onChange = [this, keyChanged] { keyChanged (proc.getSettings().key.minor); };
    minorButton.onClick = [keyChanged] { keyChanged (true); };
    majorButton.onClick = [keyChanged] { keyChanged (false); };
    barsBox.onChange = [this]
    {
        if (updating) return;
        auto s = proc.getSettings().shape;
        s.bars = barsBox.getSelectedId();
        proc.setShape (s, true);
    };
    grooveBox.onChange = [this] { if (! updating) proc.setGroove ((Groove) (grooveBox.getSelectedId() - 1)); };
    scratchButton.onClick = [this] { proc.setCloneMode (false); };
    cloneButton.onClick = [this] { proc.setCloneMode (true); };
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Pick a MIDI riff to clone", proc.getSaveFolder(), "*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile()) proc.loadCloneSource (fc.getResult());
                              });
    };
    generateButton.onClick = [this] { proc.generate(); history.rescan(); };
    shapeBox.onChange = [this]
    {
        if (updating) return;
        auto s = proc.getSettings().shape;
        const int id = shapeBox.getSelectedId();
        s.build = id == 2;
        s.intro = id == 3;
        proc.setShape (s, true);
    };
    shapeBox.setTooltip ("FLAT: full acid all the way. BUILD: sparse, half, full. INTRO: stabs every 4 bars, then every 2, then every bar.");
    riseButton.onClick = [this] { auto s = proc.getSettings().shape; s.rise = ! s.rise; proc.setShape (s, true); };
    pedalButton.onClick = [this] { auto s = proc.getSettings().shape; s.pedal = ! s.pedal; proc.setShape (s, false); };
    liftBox.onChange = [this] { if (updating) return; auto s = proc.getSettings().shape; s.lift = liftBox.getSelectedId() - 1; proc.setShape (s, false); };
    pedalPlay.onClick = [this]
    {
        if (proc.getPlayingSlot() == AcidMidProcessor::kPedalSlot) proc.stop();
        else proc.play (AcidMidProcessor::kPedalSlot, false);
    };
    pedalDrag.makeFile = [this] { return proc.fileFor (AcidMidProcessor::kPedalSlot, false, true); };

    variation.slider.onValueChange = [this] { variation.repaint(); if (! updating) proc.setVariation ((float) variation.slider.getValue()); };
    variation.format = [] (double v) { return v < 0.01 ? juce::String ("exact") : (v <= 0.5 ? "notes " : "notes+rhythm ") + juce::String (juce::roundToInt (v * 100)) + "%"; };
    density.slider.onValueChange = [this]
    {
        density.repaint();
        if (updating) return;
        auto s = proc.getSettings().shape;
        if (s.intro) s.pattern = (float) density.slider.getValue();
        else s.density = (float) density.slider.getValue();
        proc.setShape (s, true);
    };
    density.format = [this] (double v)
    {
        if (proc.getSettings().shape.intro)        // compact: "4x7 2x6 1x9 +7"
            return introText (proc.getSettings().shape).replace (" - ", " ").replace ("full ", "+");
        return v < 0.01 ? juce::String ("all sparse") : (v > 0.99 ? juce::String ("all full") : juce::String (juce::roundToInt (v * 100)) + "%");
    };
    accents.slider.onValueChange = [this] { accents.repaint(); if (! updating) { auto s = proc.getSettings().shape; s.accents = (float) accents.slider.getValue(); proc.setShape (s, false); } };
    accents.format = [] (double v) { return v < 0.01 ? juce::String ("flat") : juce::String (juce::roundToInt (v * 100)) + "%"; };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    attachments.push_back (std::make_unique<SA> (proc.params, "cutoff", cutoff.slider));
    attachments.push_back (std::make_unique<SA> (proc.params, "reso", reso.slider));
    attachments.push_back (std::make_unique<SA> (proc.params, "env", envMod.slider));
    attachments.push_back (std::make_unique<SA> (proc.params, "decay", decay.slider));
    attachments.push_back (std::make_unique<SA> (proc.params, "drive", drive.slider));
    attachments.push_back (std::make_unique<SA> (proc.params, "volume", volume.slider));
    squareButton.setClickingTogglesState (true);
    squareAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.params, "square", squareButton);

    generateButton.setTooltip ("Make 10 new riffs (locked cards stay)");
    density.slider.setTooltip ("BUILD: how much of the build is sparse vs full. All the way up = full from bar 1.");
    riseButton.setTooltip ("The last 8 bars become the 4-2-2 riser: 4 home, 2 up, 2 up again, the last bar rolls");
    pedalButton.setTooltip ("Rock'n'roll pedal point: the riff keeps snapping back to the root. Also makes the SS-PEDAL bass file.");
    accents.slider.setTooltip ("0 = every note the same velocity (no accents), higher = more squelch on the accented notes");

    proc.onChanged = [this] { refresh(); };
    refresh();
}

AcidMidContent::~AcidMidContent()
{
    proc.onChanged = nullptr;
    setLookAndFeel (nullptr);
}

void AcidMidContent::refresh()
{
    const juce::ScopedValueSetter<bool> svs (updating, true);
    const auto& st = proc.getSettings();
    keyBox.setSelectedId (st.key.pc + 1, juce::dontSendNotification);
    minorButton.setToggleState (st.key.minor, juce::dontSendNotification);
    majorButton.setToggleState (! st.key.minor, juce::dontSendNotification);
    barsBox.setSelectedId (st.shape.bars, juce::dontSendNotification);
    grooveBox.setSelectedId ((int) st.groove + 1, juce::dontSendNotification);
    grooveBox.setEnabled (! st.clone);
    scratchButton.setToggleState (! st.clone, juce::dontSendNotification);
    cloneButton.setToggleState (st.clone, juce::dontSendNotification);
    variation.slider.setValue (st.variation, juce::dontSendNotification);
    variation.setEnabled (st.clone);
    shapeBox.setSelectedId (st.shape.intro ? 3 : (st.shape.build ? 2 : 1), juce::dontSendNotification);
    density.label = st.shape.intro ? "PATTERN" : "DENSITY";
    riseButton.setToggleState (st.shape.rise, juce::dontSendNotification);
    riseButton.setEnabled (st.shape.bars >= RIFF_BARS);
    liftBox.setSelectedId (st.shape.lift + 1, juce::dontSendNotification);
    liftBox.setEnabled (st.shape.rise);
    pedalButton.setToggleState (st.shape.pedal, juce::dontSendNotification);
    pedalPlay.setVisible (st.shape.pedal);
    pedalDrag.setVisible (st.shape.pedal);
    pedalPlay.setToggleState (proc.getPlayingSlot() == AcidMidProcessor::kPedalSlot, juce::dontSendNotification);
    pedalPlay.setButtonText (proc.getPlayingSlot() == AcidMidProcessor::kPedalSlot ? "STOP PEDAL" : "PLAY PEDAL");
    density.slider.setValue (st.shape.intro ? st.shape.pattern : st.shape.density, juce::dontSendNotification);
    density.setEnabled (st.shape.intro || st.shape.build || (st.shape.rise && st.shape.bars == RIFF_BARS));
    density.slider.setTooltip (st.shape.intro ? "INTRO: low = longer on stabs every 4 bars, middle = about equal counts, high = every-bar stabs sooner"
                                              : "BUILD: how much of the build is sparse vs full. All the way up = full from bar 1.");
    density.repaint();
    accents.slider.setValue (st.shape.accents, juce::dontSendNotification);
    stab.slider.setValue (st.shape.stabDensity, juce::dontSendNotification);
    stab.setEnabled (st.shape.intro);
    resetHits.setEnabled ((st.shape.intro || st.shape.build) && ! st.shape.hitDensity.empty());
    for (auto& c : cards) c->refresh();
    strip.repaint();
    history.repaint();
    repaint (0, 0, getWidth(), 50);
    repaint (topR);
}

void AcidMidContent::tick()
{
    if (proc.getPlayingSlot() >= 0)
    {
        strip.repaint();
        const int slot = proc.getPlayingSlot();
        if (slot >= 0 && slot < NUM_CARDS) cards[(size_t) slot]->repaint();
    }
    static double lastBpm = 0;
    if (std::abs (proc.getBpm() - lastBpm) > 0.01) { lastBpm = proc.getBpm(); repaint (0, 0, getWidth(), 50); }
}

void AcidMidContent::resized()
{
    topR = { 16, 52, 1068, 92 };
    shapeR = { 16, 152, 1068, 120 };
    cardsR = { 16, 280, 1068, 604 };
    historyR = { 1096, 52, 288, 560 };
    synthR = { 1096, 620, 288, 264 };

    // top bar
    const int y = 82;
    keyBox.setBounds (28, y, 110, 32);
    minorButton.setBounds (142, y, 66, 32);
    majorButton.setBounds (210, y, 66, 32);
    barsBox.setBounds (292, y, 100, 32);
    grooveBox.setBounds (406, y, 196, 32);
    scratchButton.setBounds (618, y, 116, 32);
    cloneButton.setBounds (736, y, 72, 32);
    loadButton.setBounds (810, y, 90, 32);
    variation.setBounds (902, 56, 76, 84);
    generateButton.setBounds (984, 62, 92, 74);

    // shape row
    const int y2 = 162;
    shapeBox.setBounds (28, y2, 132, 30);
    riseButton.setBounds (174, y2, 62, 30);
    liftBox.setBounds (240, y2, 128, 30);
    pedalButton.setBounds (382, y2, 72, 30);
    pedalPlay.setBounds (458, y2, 100, 30);
    pedalDrag.setBounds (562, y2, 108, 30);
    resetHits.setBounds (690, y2, 100, 30);
    strip.setBounds (24, 198, 790, 68);
    stab.setBounds (818, 156, 84, 108);
    density.setBounds (903, 156, 84, 108);
    accents.setBounds (988, 156, 84, 108);

    // cards: 5 x 2
    const int cw = (cardsR.getWidth() - 4 * 8) / 5, ch = (cardsR.getHeight() - 8) / 2;
    for (int i = 0; i < NUM_CARDS; ++i)
        cards[(size_t) i]->setBounds (cardsR.getX() + (i % 5) * (cw + 8), cardsR.getY() + (i / 5) * (ch + 8), cw, ch);

    history.setBounds (historyR);

    // synth
    const int kw = 86, kh = 92, sx = synthR.getX() + 14, sy = synthR.getY() + 30;
    cutoff.setBounds (sx, sy, kw, kh);
    reso.setBounds (sx + kw + 2, sy, kw, kh);
    envMod.setBounds (sx + 2 * (kw + 2), sy, kw, kh);
    decay.setBounds (sx, sy + kh + 4, kw, kh);
    drive.setBounds (sx + kw + 2, sy + kh + 4, kw, kh);
    volume.setBounds (sx + 2 * (kw + 2), sy + kh + 4, kw, kh);
    squareButton.setBounds (synthR.getRight() - 96, synthR.getY() + 6, 84, 24);
}

void AcidMidContent::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff14070a), 0, 0, bg, 0, (float) getHeight() * 0.5f, false));
    g.fillAll();
    // header
    g.setColour (red);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("WOLLER", 20, 8, 110, 34, juce::Justification::centredLeft);
    g.setColour (text);
    g.drawText ("//  ACID MID", 118, 8, 200, 34, juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (juce::FontOptions (12.0f));
    const auto& st = proc.getSettings();
    g.drawText (st.key.name (st.flats) + "   " + juce::String (proc.getBpm(), 1) + " BPM" + (proc.isHostPlaying() ? "  (host playing)" : ""),
                320, 8, 260, 34, juce::Justification::centredLeft);
    g.setColour (text);
    g.setFont (juce::FontOptions (12.5f));
    g.drawFittedText (proc.getMessage(), 590, 8, getWidth() - 610, 34, juce::Justification::centredRight, 2, 0.8f);

    ledPanel (g, topR.toFloat(), 12.0f);
    ledPanel (g, shapeR.toFloat(), 12.0f);
    ledPanel (g, synthR.toFloat(), 12.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("KEY", 30, 62, 100, 16, juce::Justification::centredLeft);
    g.drawText ("LENGTH", 294, 62, 100, 16, juce::Justification::centredLeft);
    g.drawText ("GROOVE", 408, 62, 100, 16, juce::Justification::centredLeft);
    g.drawText ("SOURCE", 620, 62, 100, 16, juce::Justification::centredLeft);
    g.drawText ("LIFT", 242, 150, 60, 12, juce::Justification::centredLeft);
    g.drawText ("SHAPE", 30, 150, 60, 12, juce::Justification::centredLeft);
    g.drawText ("303 PREVIEW", synthR.getX() + 14, synthR.getY() + 8, 140, 18, juce::Justification::centredLeft);
    // clone source line
    g.setFont (juce::FontOptions (10.5f));
    const auto& cs = proc.getCloneSource();
    g.setColour (st.clone ? text : muted.withAlpha (0.7f));
    g.drawFittedText (cs.valid ? "clone: " + cs.name + "  (" + cs.key.shortName (true) + ", " + juce::String (cs.sourceBars) + " bars)"
                               : juce::String ("drop a .mid on the plugin to clone it"),
                      620, 118, 280, 18, juce::Justification::centredLeft, 1, 0.7f);
}

bool AcidMidContent::isInterestedInFileDrag (const juce::StringArray& fs)
{
    for (auto& f : fs) if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) return true;
    return false;
}

void AcidMidContent::filesDropped (const juce::StringArray& fs, int x, int y)
{
    juce::File first;
    for (auto& f : fs) if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) { first = juce::File (f); break; }
    if (! first.existsAsFile()) return;
    if (historyR.contains (x, y))
    {
        // add old files to the history
        auto dest = proc.getSaveFolder().getChildFile ("Imported");
        dest.createDirectory();
        int n = 0;
        for (auto& f : fs)
            if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi"))
                if (juce::File (f).copyFileTo (dest.getChildFile (juce::File (f).getFileName()))) ++n;
        proc.setMessage ("Added " + juce::String (n) + (n == 1 ? " file" : " files") + " to PAST FILES.");
        history.rescan();
        return;
    }
    proc.loadCloneSource (first);
}

//==============================================================================
//  Editor: scales the fixed-size content
//==============================================================================
AcidMidEditor::AcidMidEditor (AcidMidProcessor& p) : AudioProcessorEditor (&p), content (p)
{
    addAndMakeVisible (content);
    content.setBounds (0, 0, AcidMidContent::baseW, AcidMidContent::baseH);
    setResizable (true, true);
    setResizeLimits (840, 540, 2100, 1350);
    getConstrainer()->setFixedAspectRatio ((double) AcidMidContent::baseW / AcidMidContent::baseH);
    setSize (1260, 810);
    startTimerHz (30);
}

AcidMidEditor::~AcidMidEditor() { stopTimer(); }

void AcidMidEditor::paint (juce::Graphics& g) { g.fillAll (bg); }

void AcidMidEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / AcidMidContent::baseW));
}

void AcidMidEditor::timerCallback() { content.tick(); }
