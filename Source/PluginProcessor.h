#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AcidEngine.h"
#include "Synth303.h"

//==============================================================================
//  WOLLER // ACID MID
//  Makes acid riffs in your key at your length, shows 10 versions, plays them
//  on a built-in 303 in time with the host, and writes MIDI files to drag or save.
//==============================================================================
class AcidMidProcessor : public juce::AudioProcessor
{
public:
    AcidMidProcessor();
    ~AcidMidProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Acid Mid"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    //  Settings (message thread)
    struct Settings
    {
        acid::Key key { 7, true };
        bool flats = true;
        acid::Groove groove = acid::Groove::loop16;
        bool clone = false;
        float variation = 0.3f;
        acid::Shape shape;
    };
    const Settings& getSettings() const { return settings; }
    void setKey (acid::Key k);                 // moves the riffs you have into the new key
    void setFlats (bool f) { settings.flats = f; changed(); }
    void setGroove (acid::Groove g);
    void setCloneMode (bool on);
    void setVariation (float v) { settings.variation = v; changed(); }
    void setShape (const acid::Shape& s, bool fromDensityKnob);   // re-arranges the 10 cards straight away
    bool loadCloneSource (const juce::File&);
    const acid::CloneSource& getCloneSource() const { return cloneSource; }

    struct Card
    {
        acid::Riff riff;
        juce::String id;
        bool locked = false;
        acid::Notes arranged, teaser;
        bool valid = false;
    };
    void generate();                           // new riffs on every card that isn't locked
    const Card& getCard (int i) const { return cards[(size_t) juce::jlimit (0, acid::NUM_CARDS - 1, i)]; }
    void setLocked (int i, bool l) { cards[(size_t) i].locked = l; changed(); }
    bool hasCards() const { return cards[0].valid; }

    //==========================================================================
    //  Preview: slot 0..9 = cards, 10 = pedal, 11 = a file from the history
    static constexpr int kPedalSlot = 10, kHistorySlot = 11;
    void play (int slot, bool teaser);
    void stop();
    int getPlayingSlot() const { return playSlot.load(); }
    bool isPlayingTeaser() const { return playTeaserFlag.load(); }
    double getPlayBar() const { return playTick.load() / (double) acid::BAR; }   // where the preview is, in bars
    int getPlayLengthBars() const { return playBars.load(); }
    bool loadHistoryFile (const juce::File&);
    juce::String getHistoryName() const { return historyName; }

    //==========================================================================
    //  Files
    double getBpm() const { const double b = hostBpm.load(); return b > 1.0 ? b : 140.0; }
    bool isHostPlaying() const { return hostPlaying.load(); }
    juce::File getSaveFolder() const;
    juce::File fileFor (int slot, bool teaser, bool forDrag);  // writes the MIDI and returns the file
    juce::File saveCard (int slot);            // writes the riff and its teaser (same ID) to the save folder
    acid::Notes notesFor (int slot, bool teaser) const;
    juce::String getMessage() const { return message; }
    void setMessage (const juce::String& m) { message = m; changed(); }

    std::function<void()> onChanged;           // the editor repaints
    juce::AudioProcessorValueTreeState params;

private:
    void changed() { if (onChanged) onChanged(); }
    void rearrange();
    void pushPlayData();
    juce::String fileName (int slot, bool teaser) const;
    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout();

    Settings settings;
    std::array<Card, acid::NUM_CARDS> cards;
    acid::CloneSource cloneSource;
    juce::File cloneFile;
    juce::uint32 lastSeed = 0;
    juce::String message, stamp;
    acid::Notes historyNotes;
    int historyBars = 8;
    juce::String historyName;

    // audio thread
    struct Ev { int tick; bool on; int pitch; int vel; bool glide; };
    struct PlayData { std::vector<Ev> events; int length = acid::BAR * 8; };
    std::shared_ptr<PlayData> playData;        // swapped under playLock
    juce::SpinLock playLock;
    std::atomic<int> playSlot { -1 }, playBars { 8 };
    std::atomic<bool> playTeaserFlag { false }, stopRequested { false }, restartRequested { false };
    std::atomic<double> hostBpm { 0.0 }, playTick { 0.0 };
    std::atomic<bool> hostPlaying { false };
    double internalTick = 0.0, lastBlockEndTick = -1.0;
    bool wasHostPlaying = false;
    acid::Synth303 synth;
    std::vector<float> monoScratch;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcidMidProcessor)
};
