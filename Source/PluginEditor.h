#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace amui
{
    // shiny black + red LED palette (same as Ground Shake)
    const juce::Colour bg        { 0xff07070a };
    const juce::Colour panelTop  { 0xff17171c };
    const juce::Colour panelBot  { 0xff0c0c10 };
    const juce::Colour red       { 0xffff2b2b };
    const juce::Colour redDim    { 0xff6e1212 };
    const juce::Colour text      { 0xfff1f1f3 };
    const juce::Colour muted     { 0xff8b8f99 };
    const juce::Colour green     { 0xff35e07a };
    const juce::Colour yellow    { 0xffffd23f };
    const juce::Colour blue      { 0xff3fa9ff };
    const juce::Colour grey      { 0xff6d717b };

    juce::Colour kindColour (acid::Kind);
    void ledPanel (juce::Graphics&, juce::Rectangle<float>, float radius = 10.0f, float glow = 1.0f);

    class LedLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LedLookAndFeel();
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int h) override;
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle,
                               float endAngle, juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                            int thumbStart, int thumbSize, bool over, bool down) override;
    };

    // a knob with its name above and value below
    struct Knob : public juce::Component
    {
        Knob (const juce::String& name);
        void resized() override;
        void paint (juce::Graphics&) override;
        juce::Slider slider;
        juce::String label;
        std::function<juce::String (double)> format;
    };
}

//==============================================================================
// Something you can drag out of the plugin straight onto a track in Ableton
class DragChip : public juce::Component
{
public:
    explicit DragChip (const juce::String& text) : label (text) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
    std::function<juce::File()> makeFile;
    juce::String label;
private:
    bool dragging = false;
};

//==============================================================================
// The arrangement: sparse / half / full / riser blocks across the bars, borders you can drag
class SectionStrip : public juce::Component
{
public:
    explicit SectionStrip (AcidMidProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
private:
    float xForBar (double bar) const;
    int barForX (float x) const;
    int borderAt (float x) const;          // 0 = first border, 1 = second border, -1 none (BUILD or INTRO)
    int borderBar (int which) const;
    juce::Rectangle<float> lane() const;
    int hitAt (float x) const;              // bar index of the hit under x, -1 none
    int quartersForY (float y) const;
    void setHit (int bar, int quarters);    // 0 = back to the default
    AcidMidProcessor& proc;
    int dragBorder = -1;
    int editBar = -1;                       // the hit you pressed
    bool painted = false;
};

//==============================================================================
class CardView : public juce::Component
{
public:
    CardView (AcidMidProcessor& p, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
private:
    AcidMidProcessor& proc;
    const int index;
    juce::TextButton playButton { "PLAY" }, osButton { "PLAY OS" }, lockButton { "LOCK" }, saveButton { "SAVE" };
    DragChip dragMidi { "DRAG MIDI" }, dragOs { "DRAG OS" };
};

//==============================================================================
class HistoryPanel : public juce::Component, private juce::ListBoxModel
{
public:
    explicit HistoryPanel (AcidMidProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void rescan();
    juce::File getSelected() const;
private:
    int getNumRows() override { return files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int) override { refreshButtons(); }
    void refreshButtons();
    AcidMidProcessor& proc;
    juce::ListBox list;
    juce::Array<juce::File> files;
    juce::TextButton playButton { "PLAY" }, cloneButton { "CLONE" }, folderButton { "FOLDER" }, refreshButton { "REFRESH" };
    DragChip dragChip { "DRAG" };
};

//==============================================================================
class AcidMidContent : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit AcidMidContent (AcidMidProcessor& p);
    ~AcidMidContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                         // the processor changed
    void tick();                            // ~30 Hz: playhead

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    static constexpr int baseW = 1400, baseH = 900;

private:
    void pushShape (bool fromDensity);
    AcidMidProcessor& proc;
    amui::LedLookAndFeel lnf;

    juce::ComboBox keyBox, barsBox, grooveBox, liftBox, shapeBox;
    juce::TextButton minorButton { "MINOR" }, majorButton { "MAJOR" }, scratchButton { "FROM SCRATCH" }, cloneButton { "CLONE" },
                     loadButton { "LOAD MIDI" }, generateButton { "GENERATE" },
                     riseButton { "RISE" }, pedalButton { "PEDAL" },
                     pedalPlay { "PLAY PEDAL" }, squareButton { "SQUARE" };
    DragChip pedalDrag { "DRAG PEDAL" };
    amui::Knob variation { "VARIATION" }, density { "DENSITY" }, accents { "ACCENTS" }, stab { "STAB" };
    juce::TextButton resetHits { "RESET HITS" };
    amui::Knob cutoff { "CUTOFF" }, reso { "RESO" }, envMod { "ENV MOD" }, decay { "DECAY" }, drive { "DRIVE" }, volume { "VOLUME" };
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> squareAttach;
    SectionStrip strip;
    std::vector<std::unique_ptr<CardView>> cards;
    HistoryPanel history;
    std::unique_ptr<juce::FileChooser> chooser;
    bool updating = false;

    juce::Rectangle<int> topR, shapeR, cardsR, historyR, synthR;
};

//==============================================================================
class AcidMidEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AcidMidEditor (AcidMidProcessor&);
    ~AcidMidEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    AcidMidContent content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidMidEditor)
};
