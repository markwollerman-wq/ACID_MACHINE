#pragma once
//==============================================================================
//  WOLLER // ACID MID  -  the riff engine
//  A C++ port of acid_mid.py (four grooves, step-sequencer riser, one-shot
//  teasers, pedal) plus the VST's arranging: any length, sparse / half / full
//  sections, the 4-2-2 riser, pedal mode, accents and cloning a MIDI file.
//==============================================================================
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <random>
#include <map>
#include <vector>

namespace acid
{
    constexpr int TPB = 480;                 // MIDI ticks per quarter note
    constexpr int BAR = TPB * 4;
    constexpr int S16 = TPB / 4;
    constexpr int S8  = TPB / 2;
    constexpr int RIFF_BARS = 8;             // a riff is 8 bars, like the script
    constexpr int NUM_CARDS = 10;

    struct Note { int t = 0, len = 0, pitch = 60, vel = 100; };
    using Notes = std::vector<Note>;

    enum class Groove { rock8 = 0, pluck16, acid16, loop16 };
    juce::String grooveName (Groove);        // "1/8 rock'n'roll acid" ...
    juce::String grooveShort (Groove);       // "8th", "16th", "16acid", "16loop"

    struct Key
    {
        int pc = 9;                          // 0 = C ... 11 = B
        bool minor = true;
        juce::String name (bool flats = false) const;      // "A minor"
        juce::String shortName (bool flats = false) const; // "Am", "F#m", "C"
    };

    //--------------------------------------------------------------------------
    struct Rng
    {
        explicit Rng (juce::uint32 seed = 1) : g (seed) {}
        double uni() { return std::uniform_real_distribution<double> (0.0, 1.0) (g); }
        int range (int lo, int hi) { return std::uniform_int_distribution<int> (lo, hi) (g); }   // inclusive
        template <typename T> const T& pick (const std::vector<T>& v) { return v[(size_t) range (0, (int) v.size() - 1)]; }
        template <typename T> void shuffle (std::vector<T>& v) { std::shuffle (v.begin(), v.end(), g); }
        std::mt19937 g;
    };

    // deals indices in shuffled order so 10 riffs don't keep repeating the same idea
    struct Decks
    {
        int draw (const std::string& name, int n, Rng& rng);
        std::map<std::string, std::vector<int>> piles;
    };

    struct Riff
    {
        Notes notes;                         // 8 bars
        juce::String desc;
        Groove groove = Groove::loop16;
        int step = S16;                      // grid for the teasers (8ths for the rock groove)
        bool chords = false;
        bool cloned = false;
    };

    Riff generate (Groove, Key, Rng&, Decks&);

    //--------------------------------------------------------------------------
    //  Arranging
    // bar density: sparse = the first beat of the bar, half = first 2 beats, threeQ = first 3, full = all of it
    enum class Kind { sparse = 0, half, full, riser, stabs, threeQ };   // stabs: INTRO hits every 4 / 2 / 1 bars
    juce::String kindName (Kind);

    struct Lift { const char* name; int up1, up2; };
    const Lift& lift (int index);            // 0 KI/KI (+2 +5), 1 rock (+5 +7), 2 half (+1 +2), 3 octave (+12 +24)
    constexpr int NUM_LIFTS = 4;

    struct Shape
    {
        int bars = 8;
        bool build = false;                  // false = FLAT (all full)
        bool intro = false;                  // INTRO: stabs every 4 bars, then every 2, then every bar
        float pattern = 0.5f;                // INTRO knob: 0 = long on every-4, 0.5 = equal stab counts, 1 = quick to every-bar
        int stab4End = 0, stab2End = 0;      // INTRO borders (bar indices inside the body)
        int stab1End = 0;                    // INTRO: end of the every-bar 3/4 hits (full bars after it)
        int stabDensity = 0;                 // STAB knob (INTRO): 0 = GROW with the stages, 1-4 = every hit plays 1-4 beats
        std::map<int, int> hitDensity;       // per-hit overrides: bar -> beats (1-4), INTRO and BUILD only
        bool rise = false;                   // last 8 bars = the 4-2-2 riser
        int lift = 0;
        float density = 1.0f;                // 0 = all sparse ... 1 = all full
        int sparseEnd = 0, halfEnd = 0;      // BUILD borders (bar indices inside the body)
        int threeEnd = 0;                    // BUILD: end of the 3/4 block (full after it)
        float accents = 0.5f;                // 0 = flat velocities, 0.5 = like the script, 1 = extra squelch
        bool pedal = false;                  // rock'n'roll pedal point

        int riserBars() const { return rise && bars >= RIFF_BARS ? RIFF_BARS : 0; }
        int bodyBars() const  { return bars - riserBars(); }
    };

    void bordersFromDensity (Shape&);        // DENSITY knob -> the BUILD borders
    void bordersFromPattern (Shape&);        // PATTERN knob -> the INTRO borders (fills the length)
    juce::String introText (const Shape&);   // "4x9 · 2x9 · 1x10"
    void clampBorders (Shape&);

    struct Section { int start = 0, end = 0; Kind kind = Kind::full; Kind riserDensity = Kind::full; int period = 1; int quarters = 4; };
    Notes barPortion (const Notes& notes, int bars, int quarters);   // the first 1-4 beats of every bar
    struct Hit { int bar; int quarters; int defaultQuarters; bool overridden; Kind kind; };
    std::vector<Hit> hits (const Shape&);    // every hit of an INTRO or BUILD (not the riser), with its beats
    std::vector<Section> sections (const Shape&);

    Riff pedalize (const Riff&, Key);        // pedal mode: the riff keeps snapping back to the root
    Notes arrange (const Riff&, const Shape&, Key);
    Notes teaser (const Notes& arranged, int step, int bars);     // one 4-step burst per bar
    Notes pedalFile (Key, int bars);         // SS-PEDAL: home note on the offbeat 8ths
    int lengthTicks (int bars);

    // building blocks (ported from the script)
    // lastBarRoll: the final bar's burst is its last beat (the riser's pickup roll)
    Notes oneShots (const Notes& notes, int step, int bars, bool lastBarRoll = false);
    Notes stepSequence (const Notes& riff, int liftIndex);        // 8 bars: 4 home, 2 up, 2 up again, bar 8 rolls
    Notes halfBars (const Notes& notes, int bars);                // the stronger half of each bar
    void applyAccents (Notes&, float amount);

    //--------------------------------------------------------------------------
    //  Clone: read a MIDI file, keep its rhythm, put it in your key, vary it
    struct CloneSource
    {
        bool valid = false;
        juce::String name, error;
        Notes notes;                         // normalised to 8 bars, TPB 480
        int sourceBars = 0;
        Key key;                             // detected (or from the file's key signature)
        bool keyFromFile = false;
        int step = S16;
        bool chords = false;
    };
    CloneSource readClone (const juce::File&);
    Notes readMidiNotes (const juce::File&, double* bpmOut = nullptr);
    Riff cloneRiff (const CloneSource&, Key target, float variation, Rng&, bool exact);
    Riff transposeRiff (const Riff&, Key from, Key to);       // a key change moves the riffs you have

    //--------------------------------------------------------------------------
    //  Files
    bool writeMidi (const juce::File&, const Notes&, double bpm, const juce::StringArray& texts,
                    const juce::String& trackName, Key key, int totalTicks);
    juce::String makeId (Rng&);              // "DK975K"
    juce::String notesToString (const Notes&);
    Notes notesFromString (const juce::String&);
}
