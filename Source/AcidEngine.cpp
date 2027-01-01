#include "AcidEngine.h"
#include <set>
#include <array>
#include <algorithm>

namespace acid
{
namespace
{
    constexpr int REST = -999;
    const char* sharpNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* flatNames[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

    bool inScale (int semis, bool minor)
    {
        static const int mi[] = { 0, 2, 3, 5, 7, 8, 10 }, ma[] = { 0, 2, 4, 5, 7, 9, 10, 11 };
        const int s = ((semis % 12) + 12) % 12;
        if (minor) { for (int x : mi) if (x == s) return true; }
        else       { for (int x : ma) if (x == s) return true; }
        return false;
    }

    juce::String roman (int semis, char quality)
    {
        static const char* r[] = { "I", "bII", "II", "bIII", "III", "IV", "bV", "V", "bVI", "VI", "bVII", "VII" };
        juce::String s (r[((semis % 12) + 12) % 12]);
        return quality == 'm' ? s.toLowerCase() : s;
    }

    std::vector<std::string> split (const char* s)
    {
        std::vector<std::string> out;
        std::string cur;
        for (const char* p = s; *p; ++p)
        {
            if (*p == ' ') { if (! cur.empty()) out.push_back (cur); cur.clear(); }
            else cur += *p;
        }
        if (! cur.empty()) out.push_back (cur);
        return out;
    }

    int rootLow (int keyPc)                  // C2..B2, low keys kept in the 303 sweet spot
    {
        int r = 36 + keyPc;
        if (r > 43) r -= 12;
        return r;
    }

    //==========================================================================
    //  1/8 rock'n'roll acid
    using Tones = std::map<std::string, int>;
    const Tones minorTones { { "R", 0 }, { "b3", 3 }, { "4", 5 }, { "b5", 6 }, { "5", 7 }, { "6", 9 }, { "b7", 10 }, { "O", 12 }, { "b2", 1 }, { "b6", 8 } };
    const Tones majorTones { { "R", 0 }, { "2", 2 }, { "b3", 3 }, { "3", 4 }, { "4", 5 }, { "5", 7 }, { "6", 9 }, { "b7", 10 }, { "O", 12 } };

    struct Tpl { const char* name; const char* steps; const char* acc; };
    const Tpl rockTemplates[] = {
        { "boogie",     "R 5 R 6 R b7 R 6",   "0 1 0 1 0 1 0 1" },
        { "chug",       "R R O R R b7 R 5",   "1 0 1 0 0 1 0 1" },
        { "pedal",      "R O R O R b7 R 5",   "0 1 0 1 0 1 0 1" },
        { "blues lick", "R R b3 4 b5 4 b3 R", "1 0 1 0 1 0 1 0" },
        { "stop-start", "R - O b7 5 - 4 b3",  "1 0 1 1 0 0 1 0" },
        { "offbeat",    "- O - O - b7 - 5",   "0 1 0 1 0 1 0 1" },
        { "riff climb", "R R b3 R 4 R 5 b7",  "0 1 0 1 0 1 0 1" },
        { "gallop",     "R R O R 5 R b7 O",   "1 0 1 0 1 0 1 1" },
        { "power",      "R 5 O 5 R 5 b7 5",   "1 0 1 0 1 0 1 0" },
        { "acid hook",  "R O b7 O R b2 R 5",  "0 1 0 1 0 1 0 1" },
    };
    const std::vector<std::vector<int>> minorProgs {
        { 0, 0, 5, 0, 7, 5, 0, 7 }, { 0, 0, 0, 0, 5, 5, 0, 7 }, { 0, 0, 10, 10, 8, 8, 7, 7 }, { 0, 0, 8, 10, 0, 0, 8, 10 },
        { 0, 5, 0, 5, 0, 5, 10, 7 }, { 0, 0, 3, 5, 0, 0, 10, 7 }, { 0, 0, 0, 10, 0, 0, 0, 7 } };
    const std::vector<std::vector<int>> majorProgs {
        { 0, 0, 5, 0, 7, 5, 0, 7 }, { 0, 0, 10, 10, 5, 5, 0, 7 }, { 0, 0, 5, 5, 10, 10, 0, 0 }, { 0, 5, 0, 5, 10, 5, 0, 7 } };
    const Tpl turnMinor[] = {
        { "", "O b7 5 b5 4 b3 R R", "1 0 1 0 1 0 1 0" }, { "", "R b3 4 b5 5 b7 O O", "0 1 0 1 0 1 1 1" },
        { "", "O b7 O 5 b6 5 b2 R", "1 0 1 0 1 0 1 0" }, { "", "R - R - b7 5 b7 O", "1 0 1 0 1 0 1 1" } };
    const Tpl turnMajor[] = {
        { "", "5 6 b7 6 5 3 2 R", "1 0 1 0 1 0 1 0" }, { "", "R 2 3 4 5 6 b7 O", "0 1 0 1 0 1 1 1" },
        { "", "R - R - b7 5 b7 O", "1 0 1 0 1 0 1 1" } };

    int tok (const std::string& t, const Tones& tones)
    {
        if (t == "-") return REST;
        auto it = tones.find (t);
        if (it == tones.end()) return (t == "6" || t == "2") ? tones.at ("5") : tones.at ("R");
        return it->second;
    }

    void mutateBar (std::vector<int>& steps, std::vector<int>& acc, const Tones& tones, Rng& rng, double amount)
    {
        static const std::map<std::string, int> weights { { "R", 4 }, { "5", 4 }, { "O", 4 }, { "b7", 3 }, { "b3", 3 }, { "3", 3 },
                                                          { "4", 2 }, { "6", 1 }, { "2", 1 }, { "b5", 1 }, { "b2", 1 }, { "b6", 1 } };
        std::vector<int> pool;
        for (auto& [k, v] : tones)
        {
            auto w = weights.find (k);
            for (int i = 0; i < (w != weights.end() ? w->second : 1); ++i) pool.push_back (v);
        }
        for (int i = 1; i < 8; ++i)
        {
            const double r = rng.uni();
            if (r < amount * 0.45)      steps[(size_t) i] = rng.pick (pool);
            else if (r < amount * 0.6)  steps[(size_t) i] = REST;
            else if (r < amount * 0.8 && steps[(size_t) i] != REST)
                steps[(size_t) i] = steps[(size_t) i] < 12 ? steps[(size_t) i] + 12 : steps[(size_t) i] - 12;
            if (rng.uni() < amount * 0.3) acc[(size_t) i] = 1 - acc[(size_t) i];
        }
    }

    Riff genRock (Key key, Rng& rng, Decks& decks)
    {
        const auto& tones = key.minor ? minorTones : majorTones;
        const auto& progs = key.minor ? minorProgs : majorProgs;
        const auto& prog = progs[(size_t) decks.draw (key.minor ? "rock_prog_m" : "rock_prog_M", (int) progs.size(), rng)];
        const auto& tp = rockTemplates[decks.draw ("rock_tpl", 10, rng)];
        std::vector<int> base, baseAcc;
        for (auto& t : split (tp.steps)) base.push_back (tok (t, tones));
        for (auto& a : split (tp.acc)) baseAcc.push_back (a == "1");
        mutateBar (base, baseAcc, tones, rng, 0.25);
        auto answer = base, answerAcc = baseAcc;   mutateBar (answer, answerAcc, tones, rng, 0.55);
        auto second = base, secondAcc = baseAcc;   mutateBar (second, secondAcc, tones, rng, 0.2);
        const auto& ta = key.minor ? turnMinor[rng.range (0, 3)] : turnMajor[rng.range (0, 2)];
        std::vector<int> turn, turnAcc;
        for (auto& t : split (ta.steps)) turn.push_back (tok (t, tones));
        for (auto& a : split (ta.acc)) turnAcc.push_back (a == "1");

        const int root = rootLow (key.pc);
        struct Raw { int t, n, a; };
        std::vector<Raw> raw;
        for (int bar = 0; bar < RIFF_BARS; ++bar)
        {
            const std::vector<int>* st = &base;
            const std::vector<int>* ac = &baseAcc;
            int broot = prog[(size_t) bar];
            if (bar == RIFF_BARS - 1) { st = &turn; ac = &turnAcc; broot = 0; }
            else if (bar == 3)        { st = &answer; ac = &answerAcc; }
            else if (bar == 5)        { st = &second; ac = &secondAcc; }
            for (int i = 0; i < 8; ++i)
            {
                if ((*st)[(size_t) i] == REST) continue;
                int n = root + broot + (*st)[(size_t) i];
                if (broot != 0) while (! inScale (n - root, key.minor)) --n;
                while (n > root + 22) n -= 12;
                raw.push_back ({ (bar * 8 + i) * S8, n, (*ac)[(size_t) i] });
            }
        }
        Riff r;
        r.groove = Groove::rock8;
        r.step = S8;
        for (size_t k = 0; k < raw.size(); ++k)
        {
            const bool hasNext = k + 1 < raw.size();
            const int gap = hasNext ? raw[k + 1].t - raw[k].t : S8;
            const bool slide = hasNext && gap == S8 && raw[k + 1].n != raw[k].n && std::abs (raw[k + 1].n - raw[k].n) >= 3 && rng.uni() < 0.32;
            const int len = slide ? gap + 30 : (int) (S8 * (raw[k].a ? 0.9 : 0.78));
            const int vel = raw[k].a ? rng.range (116, 124) : rng.range (82, 94);
            r.notes.push_back ({ raw[k].t, len, raw[k].n, vel });
        }
        juce::StringArray names;
        for (int x : prog)
        {
            const char q = key.minor ? ((x == 0 || x == 5 || x == 7) ? 'm' : 'M') : ((x == 2 || x == 4 || x == 9) ? 'm' : 'M');
            names.add (roman (x, q));
        }
        r.desc = juce::String (tp.name) + " riff  |  bars: " + names.joinIntoString (" ");
        return r;
    }

    //==========================================================================
    //  1/16 acid line (KI/KI style)
    const std::pair<const char*, const char*> acid16Templates[] = {
        { "rolling", ". P P P . P P P . P P P . P P P" }, { "kiki", "P P P a P a P P P a P a P P P P" },
        { "303 classic", "P . P a P . a P . P b P a . P b" }, { "gallop", "P . P P P . P P P . P P P . a b" },
        { "question", "P P a P P P b P P P a P b a P P" }, { "3-3-3-3-4", "P . . a . . P . . b . . P . a ." },
        { "squelch", "P P . P a . P P . P b . P a P ." }, { "off-kick", ". P a P . P b P . P a P . b P a" },
        { "stutter", "P P P . a a . P P P . b b . P ." }, { "climber", "P a P b P a P b P a P b P b a b" } };
    const std::vector<std::vector<int>> acid16ProgsMinor { { 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 8, 8, 10, 10 }, { 0, 0, 0, 0, 5, 5, 7, 7 },
                                                          { 0, 0, 10, 0, 0, 0, 10, 7 }, { 0, 0, 0, 0, 3, 3, 10, 10 } };
    const std::vector<std::vector<int>> acid16ProgsMajor { { 0, 0, 0, 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 5, 5, 7, 7 }, { 0, 0, 10, 10, 0, 0, 5, 7 } };

    Riff genAcid16 (Key key, Rng& rng, Decks& decks)
    {
        const auto& tp = acid16Templates[decks.draw ("acid16_tpl", 10, rng)];
        const auto& progs = key.minor ? acid16ProgsMinor : acid16ProgsMajor;
        const auto& prog = progs[(size_t) decks.draw (key.minor ? "acid16_prog_m" : "acid16_prog_M", (int) progs.size(), rng)];
        const int third = key.minor ? 3 : 4;
        const int pedal = rng.pick (std::vector<int> { 12, 12, 12 + third, 7 });
        std::vector<int> poolA, poolB;
        for (int x : { 0, 7, 10, 5, third, 12, key.minor ? 15 : 16 }) if (x != pedal) poolA.push_back (x);
        for (int x : { 19, 17, third + 12, 10, 7, key.minor ? 1 : 2 }) if (x != pedal) poolB.push_back (x);
        const int aIv = rng.pick (poolA), bIv = rng.pick (poolB);
        const auto tokens = split (tp.second);
        auto barSteps = [&] (double var)
        {
            std::vector<int> steps;
            for (auto& t : tokens)
            {
                if (t == ".") { steps.push_back (REST); continue; }
                int iv = t == "P" ? pedal : (t == "a" ? aIv : bIv);
                if (var > 0 && rng.uni() < var)
                    iv = rng.pick (std::vector<int> { pedal, aIv, bIv, pedal < 12 ? pedal + 12 : pedal - 12 });
                steps.push_back (iv);
            }
            return steps;
        };
        auto base = barSteps (0);
        bool hasAB = false;
        for (auto& t : tokens) hasAB = hasAB || t == "a" || t == "b";
        const double pAcc = hasAB ? 0.4 : 0.75;
        std::vector<int> baseAcc;
        for (size_t i = 0; i < tokens.size(); ++i)
        {
            const auto& t = tokens[i];
            baseAcc.push_back (((t == "a" || t == "b") && rng.uni() < 0.75) || (t == "P" && (i % 4 == 2 || i % 4 == 3) && rng.uni() < pAcc));
        }
        auto answer = barSteps (0.3);
        auto fill = base;
        fill[12] = 0; fill[13] = third; fill[14] = 5; fill[15] = 7;   // bar 8: last beat climbs back home

        const int root = rootLow (key.pc);
        struct Raw { int t, n, a; };
        std::vector<Raw> raw;
        for (int bar = 0; bar < RIFF_BARS; ++bar)
        {
            const auto& st = bar == RIFF_BARS - 1 ? fill : (bar == 3 ? answer : base);
            const int broot = bar == RIFF_BARS - 1 ? 0 : prog[(size_t) bar];
            for (int i = 0; i < 16; ++i)
            {
                if (st[(size_t) i] == REST) continue;
                int n = root + broot + st[(size_t) i];
                if (broot != 0) while (! inScale (n - root, key.minor)) --n;
                while (n > root + 26) n -= 12;
                const int a = baseAcc[(size_t) i] || (bar == RIFF_BARS - 1 && i >= 12);
                raw.push_back ({ (bar * 16 + i) * S16, n, a });
            }
        }
        Riff r;
        r.groove = Groove::acid16;
        for (size_t k = 0; k < raw.size(); ++k)
        {
            const bool hasNext = k + 1 < raw.size();
            const bool slide = hasNext && raw[k + 1].t - raw[k].t == S16 && raw[k + 1].n != raw[k].n
                               && std::abs (raw[k + 1].n - raw[k].n) >= 3 && rng.uni() < 0.3;
            const int len = slide ? S16 + 25 : (int) (S16 * (raw[k].a ? 0.75 : 0.6));
            r.notes.push_back ({ raw[k].t, len, raw[k].n, raw[k].a ? rng.range (116, 124) : rng.range (80, 92) });
        }
        juce::StringArray names;
        for (int x : prog)
        {
            const char q = key.minor ? ((x == 0 || x == 5 || x == 7) ? 'm' : 'M') : ((x == 2 || x == 4 || x == 9) ? 'm' : 'M');
            names.add (roman (x, q));
        }
        r.desc = juce::String (tp.first) + " 16ths  |  bars: " + names.joinIntoString (" ");
        return r;
    }

    //==========================================================================
    //  1/16 acid loops (sample-pack style): root hammered, odd notes, gallop or octave jumps
    const std::vector<std::vector<int>> loopGroupings { { 3, 3, 2, 4, 4 }, { 3, 3, 2, 3, 3, 2 }, { 3, 3, 3, 3, 4 }, { 4, 4, 3, 3, 2 },
                                                        { 2, 3, 3, 2, 3, 3 }, { 3, 3, 4, 3, 3 }, { 4, 3, 3, 3, 3 } };
    const char* loopFamilies[] = { "gallop", "gallop", "machine-gun", "machine-gun", "hybrid" };

    Riff genLoop16 (Key key, Rng& rng, Decks& decks)
    {
        const juce::String family = loopFamilies[decks.draw ("loop_family", 5, rng)];
        const int root = 48 + key.pc;                     // C3..B3, the register of the source loops
        std::vector<std::pair<int, const char*>> oddPool, pulls;
        if (key.minor)
        {
            // in key, plus the dark semitone above the root (b2) - it's what makes loops like
            // RY GLYPH 003 sound the way they do, so it comes up more often than in the script
            oddPool = { { 3, "b3" }, { 7, "5" }, { 5, "4" }, { 10, "b7" } };
            if (rng.uni() < 0.5) oddPool.push_back ({ 1, "b2" });
            pulls = { { -2, "b7 below" }, { -5, "5th below" }, { -4, "b6 below" }, { 1, "b2 above" } };
        }
        else
        {
            oddPool = { { 4, "3" }, { 7, "5" }, { 2, "2" }, { 9, "6" } };
            pulls = { { -1, "leading tone" }, { -5, "5th below" }, { -3, "6th below" } };
        }
        std::vector<bool> hits (16, true);
        std::vector<int> grouping;
        if (family == "gallop" || family == "hybrid")
        {
            grouping = loopGroupings[(size_t) decks.draw ("loop_grouping", (int) loopGroupings.size(), rng)];
            std::fill (hits.begin(), hits.end(), false);
            int pos = 0;
            for (int gsz : grouping)
            {
                for (int k = 0; k < gsz - 1; ++k) hits[(size_t) (pos + k)] = true;
                pos += gsz;
            }
            hits[0] = true;
        }
        std::vector<int> iv (16, REST), acc (16, 0);
        for (int i = 0; i < 16; ++i) if (hits[(size_t) i]) iv[(size_t) i] = 0;
        juce::StringArray notesDesc;
        if (family == "machine-gun" || family == "hybrid")
        {
            int pos = rng.pick (std::vector<int> { 1, 2, 2, 3 });
            juce::StringArray js;
            while (pos < 15)
            {
                if (hits[(size_t) pos]) { iv[(size_t) pos] = 12; acc[(size_t) pos] = 1; js.add (juce::String (pos + 1)); }
                pos += rng.pick (std::vector<int> { 3, 4, 5 });
            }
            if (! js.isEmpty()) notesDesc.add ("octave jumps on 16ths " + js.joinIntoString (","));
        }
        if (family == "gallop" || family == "machine-gun")
        {
            std::vector<int> cand;
            for (int i = 5; i < 12; ++i) if (hits[(size_t) i] && iv[(size_t) i] == 0) cand.push_back (i);
            if (! cand.empty())
            {
                const int i = rng.pick (cand);
                const auto& o = rng.pick (oddPool);
                iv[(size_t) i] = o.first; acc[(size_t) i] = 1;
                notesDesc.add (juce::String (o.second) + " on 16th " + juce::String (i + 1));
            }
        }
        int last = 0;
        for (int i = 0; i < 16; ++i) if (hits[(size_t) i]) last = i;
        if (last >= 12 && rng.uni() < 0.8)
        {
            const auto& o = rng.pick (pulls);
            iv[(size_t) last] = o.first; acc[(size_t) last] = 1;
            notesDesc.add (juce::String (o.second) + " on 16th " + juce::String (last + 1));
        }
        for (int i = 0; i < 16; ++i)
            if (iv[(size_t) i] == 0 && i % 4 == 2 && rng.uni() < 0.3) acc[(size_t) i] = 1;
        std::vector<bool> slides (16, false);
        for (int i = 0; i < 15; ++i)
            if (iv[(size_t) i] != REST && iv[(size_t) i + 1] != REST && std::abs (iv[(size_t) i + 1] - iv[(size_t) i]) >= 3 && rng.uni() < 0.25)
                slides[(size_t) i] = true;

        // call and response: every second bar may swap in an odd note near the end (like RY GLYPH 003)
        std::vector<int> answer = iv;
        juce::String answerDesc;
        if (rng.uni() < 0.6)
        {
            std::vector<int> cand;
            for (int i = 11; i < 16; ++i) if (iv[(size_t) i] == 0) cand.push_back (i);
            if (! cand.empty())
            {
                const int i = rng.pick (cand);
                const auto& o = rng.pick (oddPool);
                answer[(size_t) i] = o.first;
                answerDesc = "; every 2nd bar " + juce::String (o.second) + " on 16th " + juce::String (i + 1);
            }
        }

        Riff r;
        r.groove = Groove::loop16;
        for (int bar = 0; bar < RIFF_BARS; ++bar)
        {
            const auto& pat = bar % 2 == 1 ? answer : iv;
            for (int i = 0; i < 16; ++i)
            {
                if (pat[(size_t) i] == REST) continue;
                const bool nextRest = i == 15 || pat[(size_t) i + 1] == REST;
                int len;
                if (slides[(size_t) i]) len = S16 + 25;
                else if (nextRest && family != "machine-gun") len = (int) (S16 * 1.75);   // held into the gap
                else len = (int) (S16 * (acc[(size_t) i] ? 0.75 : 0.62));
                const int vel = acc[(size_t) i] ? rng.range (116, 124) : rng.range (82, 94);
                r.notes.push_back ({ (bar * 16 + i) * S16, len, root + pat[(size_t) i], vel });
            }
        }
        juce::String shape;
        for (bool h : hits) shape += h ? "x" : "-";
        juce::String gtxt;
        if (! grouping.empty())
        {
            juce::StringArray gs;
            for (int x : grouping) gs.add (juce::String (x));
            gtxt = " " + gs.joinIntoString ("-");
        }
        r.desc = family + gtxt + "  |  " + shape + "  |  " + (notesDesc.isEmpty() ? juce::String ("root pedal") : notesDesc.joinIntoString ("; ")) + answerDesc;
        return r;
    }

    //==========================================================================
    //  1/16 80s rock pluck chords
    struct Chord { int off; const char* q; };
    const std::vector<std::vector<Chord>> minorChordProgs {
        { { 0, "m" }, { 8, "M" }, { 10, "M" }, { 0, "m" } }, { { 0, "m" }, { 8, "M" }, { 3, "M" }, { 10, "M" } },
        { { 0, "m" }, { 5, "m" }, { 8, "M" }, { 10, "M" } }, { { 0, "m" }, { 10, "M" }, { 8, "M" }, { 10, "M" } },
        { { 0, "m" }, { 3, "M" }, { 10, "M" }, { 5, "m" } }, { { 0, "m" }, { 0, "m" }, { 8, "M" }, { 10, "M" } } };
    const std::vector<std::vector<Chord>> majorChordProgs {
        { { 0, "M" }, { 7, "M" }, { 9, "m" }, { 5, "M" } }, { { 0, "M" }, { 10, "M" }, { 5, "M" }, { 0, "M" } },
        { { 0, "M" }, { 5, "M" }, { 9, "m" }, { 7, "M" } }, { { 9, "m" }, { 5, "M" }, { 0, "M" }, { 7, "M" } } };
    const std::pair<const char*, const char*> pluckRhythms[] = {
        { "3-3-2 pulse", "C..C..C.C..C..C." }, { "driving 8ths+", "C.nCn.Cnb.nCn.Cn" }, { "modern 3s", "C..n..C..n..C.n." },
        { "arp run", "CnnnbnnnCnnnbnnn" }, { "stab & roll", "C...C.nnC...C.nn" }, { "offbeat stabs", "b.C.b.C.b.C.bCnC" },
        { "gallop", "C.CCC.CCb.CCC.Cn" }, { "syncopated", "C..C.n.C..C.n.Cn" } };

    std::vector<int> qualityIvs (const std::string& q)
    {
        if (q == "M") return { 0, 4, 7 };
        if (q == "m") return { 0, 3, 7 };
        if (q == "5") return { 0, 7, 12 };
        if (q == "sus2") return { 0, 2, 7 };
        return { 0, 5, 7 };                                   // sus4
    }

    std::vector<int> voice (int rootPc, const std::string& q, const std::vector<int>& prev, int lo = 52, int hi = 72)
    {
        const auto ivs = qualityIvs (q);
        std::vector<int> best;
        int bestCost = 1 << 30;
        for (int base = lo - 12; base < hi; ++base)
        {
            if (((base % 12) + 12) % 12 != ((rootPc % 12) + 12) % 12) continue;
            for (int inv = 0; inv < 3; ++inv)
            {
                std::vector<int> ns;
                for (int j = 0; j < 3; ++j) ns.push_back (base + ivs[(size_t) ((inv + j) % 3)] + (j + inv >= 3 ? 12 : 0));
                std::sort (ns.begin(), ns.end());
                if (ns.front() < lo || ns.back() > hi) continue;
                int cost = 0;
                if (! prev.empty()) for (size_t k = 0; k < 3; ++k) cost += std::abs (ns[k] - prev[k]);
                else cost = std::abs (ns[0] - 57);
                if (cost < bestCost) { bestCost = cost; best = ns; }
            }
        }
        if (best.empty()) for (int x : ivs) best.push_back (x + 60);
        return best;
    }

    Riff genPluck (Key key, Rng& rng, Decks& decks)
    {
        const auto& progs = key.minor ? minorChordProgs : majorChordProgs;
        const auto& prog = progs[(size_t) decks.draw (key.minor ? "pluck_prog_m" : "pluck_prog_M", (int) progs.size(), rng)];
        const int ri = decks.draw ("pluck_rhythm", 8, rng);
        int ai = rng.range (0, 6);
        if (ai >= ri) ++ai;
        const char* rhythm = pluckRhythms[ri].second;
        const char* alt = pluckRhythms[ai].second;
        const bool twoPerBar = rng.uni() < 0.3;
        const bool usePower = rng.uni() < 0.35;
        std::vector<std::array<Chord, 2>> chords;
        for (int bar = 0; bar < RIFF_BARS; ++bar)
            chords.push_back (twoPerBar ? std::array<Chord, 2> { prog[(size_t) ((bar * 2) % 4)], prog[(size_t) ((bar * 2 + 1) % 4)] }
                                        : std::array<Chord, 2> { prog[(size_t) (bar % 4)], prog[(size_t) (bar % 4)] });
        Riff r;
        r.groove = Groove::pluck16;
        r.chords = true;
        std::vector<int> prev;
        const auto arpOrder = rng.pick (std::vector<std::vector<int>> { { 0, 1, 2, 1 }, { 0, 2, 1, 2 }, { 2, 1, 0, 1 }, { 0, 1, 2, 3 } });
        for (int bar = 0; bar < RIFF_BARS; ++bar)
        {
            const char* cell = ((bar == 3 || bar == 7) && rng.uni() < 0.7) ? alt : rhythm;
            for (int s = 0; s < 16; ++s)
            {
                const char sym = cell[s];
                if (sym == '.') continue;
                const auto& ch = chords[(size_t) bar][s < 8 ? 0 : 1];
                std::string q = ch.q;
                if ((bar == 3 || bar == 7) && s >= 12) q = q == "M" ? "sus4" : "sus2";
                else if (usePower && bar % 2 == 1 && s < 8) q = "5";
                std::vector<int> v;
                if (q == "5") { const int r0 = 48 + (key.pc + ch.off) % 12; v = { r0, r0 + 7, r0 + 12 }; }
                else v = voice ((key.pc + ch.off) % 12, q, prev);
                if (s % 8 == 0) prev = v;
                const int t = (bar * 16 + s) * S16;
                const bool accent = sym == 'C' && (s % 4 == 0 || s % 4 == 3 || rng.uni() < 0.3);
                if (sym == 'C')
                    for (int n : v) r.notes.push_back ({ t, (int) (S16 * 0.62), n, accent ? rng.range (108, 120) : rng.range (86, 98) });
                else if (sym == 'n')
                {
                    auto ext = v;
                    ext.push_back (v[0] + 12);
                    r.notes.push_back ({ t, (int) (S16 * 0.55), ext[(size_t) (arpOrder[(size_t) (s % 4)] % (int) ext.size())], rng.range (72, 88) });
                }
                else if (sym == 'b')
                    r.notes.push_back ({ t, (int) (S16 * 0.7), (key.pc + ch.off) % 12 + 36, rng.range (96, 110) });
            }
        }
        if (rng.uni() < 0.5)                                        // bar 8 last beat: climb up the chord
        {
            const int cut = (RIFF_BARS * 16 - 4) * S16;
            r.notes.erase (std::remove_if (r.notes.begin(), r.notes.end(), [&] (const Note& n) { return n.t >= cut; }), r.notes.end());
            auto v = prev.empty() ? std::vector<int> { 57, 60, 64 } : prev;
            const int climb[] = { v[0], v[1], v[2], v[0] + 12 };
            for (int i = 0; i < 4; ++i) r.notes.push_back ({ cut + i * S16, (int) (S16 * 0.6), climb[i], 100 + i * 6 });
        }
        juce::StringArray names;
        for (auto& c : prog) names.add (roman (c.off, c.q[0]));
        r.desc = juce::String (pluckRhythms[ri].first) + " + " + pluckRhythms[ai].first + "  |  chords: " + names.joinIntoString (" ")
                 + (twoPerBar ? " (2 per bar)" : "");
        return r;
    }

    void sortNotes (Notes& n)
    {
        std::sort (n.begin(), n.end(), [] (const Note& a, const Note& b) { return a.t != b.t ? a.t < b.t : a.pitch < b.pitch; });
    }

    // never let two notes of the same pitch overlap (synths cut them off)
    void fixOverlaps (Notes& n)
    {
        sortNotes (n);
        for (size_t k = 0; k < n.size(); ++k)
            for (size_t j = k + 1; j < n.size(); ++j)
                if (n[j].pitch == n[k].pitch && n[j].t > n[k].t)
                {
                    if (n[k].t + n[k].len > n[j].t) n[k].len = std::max (20, n[j].t - n[k].t - 10);
                    break;
                }
    }

    Notes barsOf (const Notes& n, int b0, int b1)    // notes starting in bars [b0, b1), moved to start at 0
    {
        Notes out;
        for (auto& x : n)
            if (x.t >= b0 * BAR && x.t < b1 * BAR) out.push_back ({ x.t - b0 * BAR, x.len, x.pitch, x.vel });
        return out;
    }

    Notes pickHook (const Notes& notes)
    {
        std::vector<Notes> bars;
        for (int b = 0; b < 3; ++b) bars.push_back (barsOf (notes, b, b + 1));
        Notes hook = bars[0];
        if (hook.size() < 5)
            for (auto& b : bars) if (b.size() > hook.size()) hook = b;
        if (hook.empty()) return hook;
        int first = hook[0].t;
        for (auto& h : hook) first = std::min (first, h.t);
        std::set<int> firstPitches;
        for (auto& h : hook) if (h.t == first) firstPitches.insert (h.pitch);
        for (auto& h : hook)
            if (h.t + h.len > BAR) h.len = firstPitches.count (h.pitch) ? BAR - h.t - 10 : BAR - h.t + 30;
        return hook;
    }
}

//==============================================================================
juce::String grooveName (Groove g)
{
    switch (g)
    {
        case Groove::rock8:   return "1/8 rock'n'roll acid";
        case Groove::pluck16: return "1/16 pluck chords";
        case Groove::acid16:  return "1/16 acid line";
        case Groove::loop16:
        default:              return "1/16 loops";
    }
}

juce::String grooveShort (Groove g)
{
    switch (g)
    {
        case Groove::rock8:   return "8th";
        case Groove::pluck16: return "16th";
        case Groove::acid16:  return "16acid";
        case Groove::loop16:
        default:              return "16loop";
    }
}

juce::String Key::name (bool flats) const
{
    return juce::String ((flats ? flatNames : sharpNames)[pc]) + (minor ? " minor" : " major");
}

juce::String Key::shortName (bool flats) const
{
    return juce::String ((flats ? flatNames : sharpNames)[pc]) + (minor ? "m" : "");
}

int Decks::draw (const std::string& name, int n, Rng& rng)
{
    auto& pile = piles[name];
    if (pile.empty())
    {
        for (int i = 0; i < n; ++i) pile.push_back (i);
        rng.shuffle (pile);
    }
    const int v = pile.back();
    pile.pop_back();
    return juce::jlimit (0, n - 1, v);
}

Riff generate (Groove g, Key key, Rng& rng, Decks& decks)
{
    Riff r;
    switch (g)
    {
        case Groove::rock8:   r = genRock (key, rng, decks); break;
        case Groove::pluck16: r = genPluck (key, rng, decks); break;
        case Groove::acid16:  r = genAcid16 (key, rng, decks); break;
        case Groove::loop16:
        default:              r = genLoop16 (key, rng, decks); break;
    }
    sortNotes (r.notes);
    return r;
}

//==============================================================================
//  Arranging
//==============================================================================
juce::String kindName (Kind k)
{
    switch (k)
    {
        case Kind::sparse: return "1/4";
        case Kind::half:   return "1/2";
        case Kind::full:   return "FULL";
        case Kind::stabs:  return "STABS";
        case Kind::threeQ: return "3/4";
        case Kind::riser:
        default:           return "RISER";
    }
}

const Lift& lift (int i)
{
    static const Lift lifts[] = { { "KI/KI +2 +5", 2, 5 }, { "ROCK +5 +7", 5, 7 }, { "HALF +1 +2", 1, 2 }, { "OCTAVE", 12, 24 } };
    return lifts[juce::jlimit (0, NUM_LIFTS - 1, i)];
}

void clampBorders (Shape& s)
{
    s.bars = juce::jlimit (1, 256, s.bars);
    const int body = s.bodyBars();
    s.sparseEnd = juce::jlimit (0, body, s.sparseEnd);
    s.halfEnd = juce::jlimit (s.sparseEnd, body, s.halfEnd);
    s.threeEnd = juce::jlimit (s.halfEnd, body, s.threeEnd);
    // INTRO: whole 4-bar steps, then whole 2-bar steps, then single bars, then full bars
    s.stab4End = juce::jlimit (0, body, (s.stab4End / 4) * 4);
    s.stab2End = juce::jlimit (s.stab4End, body, s.stab4End + ((s.stab2End - s.stab4End) / 2) * 2);
    s.stab1End = juce::jlimit (s.stab2End, body, s.stab1End);
}

void bordersFromPattern (Shape& s)
{
    // hits every 4 bars (1/4 bar), every 2 (1/2 bar), every bar (3/4 bar), then full bars.
    // Low PATTERN stays longer on the every-4 hits, 0.5 gives about equal hit counts, high gets to
    // the every-bar hits sooner. The full bars at the end are about an eighth of the intro.
    const int body = s.bodyBars();
    const double p = juce::jlimit (0.0, 1.0, (double) s.pattern);
    int full = body >= 12 ? juce::jmax (2, (int) std::round (body * 0.125)) : (body >= 6 ? 1 : 0);
    const int stabBody = body - full;
    const double w4 = 0.25 + 1.75 * (1.0 - p), w2 = 1.0, w1 = 0.25 + 1.75 * p;
    const double unit = stabBody / (4.0 * w4 + 2.0 * w2 + 1.0 * w1);      // bars per "hit count"
    const int minEach = stabBody >= 14 ? 2 : (stabBody >= 7 ? 1 : 0);
    int n4 = juce::jmax (minEach, (int) std::round (unit * w4));
    while (n4 > 0 && 4 * n4 + 3 * minEach > stabBody) --n4;             // leave room for the others
    const int rest = stabBody - 4 * n4;
    int n2 = juce::jmax (minEach, (int) std::round (unit * w2));
    while (n2 > 0 && 2 * n2 + minEach > rest) --n2;
    s.stab4End = 4 * n4;
    s.stab2End = s.stab4End + 2 * n2;
    s.stab1End = stabBody;
    clampBorders (s);
}

juce::String introText (const Shape& s)
{
    const int body = s.bodyBars();
    const int n4 = s.stab4End / 4, n2 = (s.stab2End - s.stab4End) / 2, n1 = s.stab1End - s.stab2End, nf = body - s.stab1End;
    juce::StringArray parts;
    if (n4 > 0) parts.add ("4x" + juce::String (n4));
    if (n2 > 0) parts.add ("2x" + juce::String (n2));
    if (n1 > 0) parts.add ("1x" + juce::String (n1));
    if (nf > 0) parts.add ("full " + juce::String (nf));
    return parts.joinIntoString (" - ");
}

void bordersFromDensity (Shape& s)
{
    // DENSITY 0 = all 1/4 bars ... 1 = all full; in between the four bar densities share the build
    const int body = s.bodyBars();
    const double d = juce::jlimit (0.0, 1.0, (double) s.density), e = 1.0 - d;
    const double f1 = e * e * e, f2 = 3.0 * d * e * e, f3 = 3.0 * d * d * e;
    const int snap = body >= 16 ? 4 : (body >= 8 ? 2 : 1);           // keep phrases on 4-bar lines
    auto q = [&] (double bars) { return (int) std::round (bars / snap) * snap; };
    s.sparseEnd = q (body * f1);
    s.halfEnd = q (body * (f1 + f2));
    s.threeEnd = q (body * (f1 + f2 + f3));
    clampBorders (s);
}

std::vector<Section> sections (const Shape& s)
{
    std::vector<Section> out;
    const int body = s.bodyBars();
    if (s.intro)
    {
        if (s.stab4End > 0)             out.push_back ({ 0, s.stab4End, Kind::stabs, Kind::full, 4, 1 });
        if (s.stab2End > s.stab4End)    out.push_back ({ s.stab4End, s.stab2End, Kind::stabs, Kind::full, 2, 2 });
        if (s.stab1End > s.stab2End)    out.push_back ({ s.stab2End, s.stab1End, Kind::stabs, Kind::full, 1, 3 });
        if (body > s.stab1End)          out.push_back ({ s.stab1End, body, Kind::full, Kind::full, 1, 4 });
    }
    else if (s.build)
    {
        if (s.sparseEnd > 0)          out.push_back ({ 0, s.sparseEnd, Kind::sparse, Kind::full, 1, 1 });
        if (s.halfEnd > s.sparseEnd)  out.push_back ({ s.sparseEnd, s.halfEnd, Kind::half, Kind::full, 1, 2 });
        if (s.threeEnd > s.halfEnd)   out.push_back ({ s.halfEnd, s.threeEnd, Kind::threeQ, Kind::full, 1, 3 });
        if (body > s.threeEnd)        out.push_back ({ s.threeEnd, body, Kind::full, Kind::full, 1, 4 });
    }
    else if (body > 0)
        out.push_back ({ 0, body, Kind::full });
    if (s.riserBars() > 0)
    {
        Section r { body, s.bars, Kind::riser };
        // the riser keeps its own shape (bar density doesn't apply): it plays sparse, half or full
        // depending on what comes before it; on its own, DENSITY decides
        if (! out.empty())
        {
            const auto k = out.back().kind;
            r.riserDensity = k == Kind::sparse || k == Kind::stabs ? Kind::sparse : (k == Kind::half ? Kind::half : Kind::full);
        }
        else r.riserDensity = ! s.build ? Kind::full : (s.density < 0.34f ? Kind::sparse : (s.density < 0.67f ? Kind::half : Kind::full));
        out.push_back (r);
    }
    return out;
}

std::vector<Hit> hits (const Shape& s)
{
    std::vector<Hit> out;
    if (! s.intro && ! s.build) return out;
    for (auto& sec : sections (s))
    {
        if (sec.kind == Kind::riser) continue;
        int def = sec.quarters;
        if (s.intro && s.stabDensity > 0 && sec.kind == Kind::stabs) def = s.stabDensity;   // STAB knob (the full bars stay full)
        for (int b = sec.start; b < sec.end; b += juce::jmax (1, sec.period))
        {
            auto it = s.hitDensity.find (b);
            const bool ov = it != s.hitDensity.end();
            out.push_back ({ b, ov ? juce::jlimit (1, 4, it->second) : def, def, ov, sec.kind });
        }
    }
    return out;
}

Notes barPortion (const Notes& notes, int bars, int quarters)
{
    // the riff from the downbeat for 1-4 beats, cut off there - the riff revealed a beat at a time
    Notes out;
    const int keep = juce::jlimit (1, 4, quarters) * TPB;
    for (auto& x : notes)
    {
        const int b = x.t / BAR;
        if (b >= bars) continue;
        const int pos = x.t - b * BAR;
        if (pos >= keep) continue;
        auto y = x;
        if (quarters < 4) y.len = std::min (y.len, keep - pos);
        out.push_back (y);
    }
    return out;
}

int lengthTicks (int bars) { return bars * BAR; }

Notes oneShots (const Notes& notes, int step, int bars, bool lastBarRoll)
{
    // one tiny burst per bar: 4 evenly spaced steps from the part of the bar holding its strongest
    // hit, at the same position, using the riff's own notes - a miniature of the coming loop
    const int size = 4, nSteps = BAR / step;
    Notes out;
    for (int b = 0; b < bars; ++b)
    {
        const int b0 = b * BAR;
        std::map<int, std::map<int, int>> merged;          // step -> pitch -> loudest velocity
        for (auto& x : notes)
            if (x.t >= b0 && x.t < b0 + BAR)
            {
                const int k = std::min ((int) std::lround ((x.t - b0) / (double) step), nSteps - 1);
                auto& d = merged[k];
                d[x.pitch] = std::max (x.vel, d.count (x.pitch) ? d[x.pitch] : 0);
            }
        if (merged.empty()) continue;
        // the group holding the strongest hit, leaning towards the start of the bar so the
        // teaser lands where the ear expects it (a strong hit later in the bar still wins)
        int loud = merged.begin()->first;
        double loudV = -1e9;
        for (auto& [k, d] : merged)
        {
            int mv = 0;
            for (auto& [p, v] : d) mv = std::max (mv, v);
            const double score = mv - 4.0 * (k / size);
            if (score > loudV) { loudV = score; loud = k; }
        }
        int start = std::min ((loud / size) * size, nSteps - size);
        if (lastBarRoll && b == bars - 1) start = nSteps - size;
        const std::map<int, int>* first = nullptr;
        for (int k = start; k < start + size && first == nullptr; ++k) if (merged.count (k)) first = &merged[k];
        const std::map<int, int>* cur = nullptr;
        for (int k = start; k < start + size; ++k)
        {
            const bool hit = merged.count (k) > 0;
            if (hit) cur = &merged[k];
            const auto* chord = cur != nullptr ? cur : first;
            if (chord == nullptr) continue;
            for (auto& [p, v] : *chord)
                out.push_back ({ b0 + k * step, (int) (step * 0.7), p, hit ? v : std::max (70, v - 18) });
        }
    }
    sortNotes (out);
    return out;
}

Notes stepSequence (const Notes& riff, int liftIndex)
{
    const auto& L = lift (liftIndex);
    const Notes hook = pickHook (riff);
    const int levels[] = { 0, 0, 0, 0, L.up1, L.up1, L.up2, L.up2 };
    Notes out;
    if (hook.empty()) return out;
    for (int b = 0; b < RIFF_BARS; ++b)
        for (auto& h : hook)
        {
            if (b == RIFF_BARS - 1 && h.t >= 3 * TPB) continue;          // last beat of bar 8 becomes the roll
            int p = h.pitch + levels[b];
            while (p > 100) p -= 12;
            const int vel = (b >= 6 && (b == RIFF_BARS - 1 || h.vel >= 105)) ? std::max (h.vel, 118) : h.vel;
            out.push_back ({ b * BAR + h.t, h.len, p, vel });
        }
    int top = 0;
    for (auto& h : hook) top = std::max (top, h.pitch);
    top += L.up2;
    while (top > 100) top -= 12;
    for (int i = 0; i < 4; ++i)                                           // 16th roll, louder into the reset
        out.push_back ({ (RIFF_BARS - 1) * BAR + 3 * TPB + i * S16, (int) (S16 * 0.8), top, 104 + i * 7 });
    fixOverlaps (out);
    return out;
}

Notes halfBars (const Notes& notes, int bars)
{
    Notes out;
    for (int b = 0; b < bars; ++b)
    {
        const int b0 = b * BAR;
        int sum[2] = { 0, 0 };
        for (auto& x : notes)
            if (x.t >= b0 && x.t < b0 + BAR) sum[x.t - b0 >= BAR / 2 ? 1 : 0] += x.vel;
        const int keep = sum[1] > sum[0] ? 1 : 0;
        for (auto& x : notes)
            if (x.t >= b0 && x.t < b0 + BAR && (x.t - b0 >= BAR / 2 ? 1 : 0) == keep)
            {
                auto y = x;
                y.len = std::min (y.len, b0 + (keep + 1) * BAR / 2 - y.t + 30);   // don't ring into the silent half
                out.push_back (y);
            }
    }
    return out;
}

void applyAccents (Notes& n, float amount)
{
    // 0 = every note at 100 (no accents), 0.5 = the riff as generated, 1 = twice the spread
    const float k = juce::jlimit (0.0f, 1.0f, amount) * 2.0f;
    for (auto& x : n) x.vel = juce::jlimit (1, 127, (int) std::lround (100.0f + (float) (x.vel - 100) * k));
}

Riff pedalize (const Riff& in, Key key)
{
    // rock pedal point: every other step on the riff's grid snaps back to the home root, so the line
    // chugs root - note - root - note. Pluck chords keep their chords; the single notes become the root.
    Riff r = in;
    r.notes.clear();
    const int step = in.step;
    int lowest = 127;
    for (auto& x : in.notes) lowest = std::min (lowest, x.pitch);
    int root = lowest;
    while (((root - key.pc) % 12 + 12) % 12 != 0) --root;                // the home root at or below the riff
    if (lowest - root > 6) root += 12;
    std::map<int, std::vector<Note>> byTick;
    for (auto& x : in.notes) byTick[x.t].push_back (x);
    for (auto& [t, group] : byTick)
    {
        const bool onPedal = ((t / step) % 2) == 0;
        const bool chord = group.size() > 1;
        if (onPedal && ! chord)
        {
            auto x = group[0];
            x.pitch = root;
            r.notes.push_back (x);
        }
        else for (auto& x : group) r.notes.push_back (x);
    }
    // fill empty pedal steps so the chug never stops (not inside a gallop rest for 16th lines)
    if (in.groove == Groove::rock8 || in.groove == Groove::pluck16)
        for (int t = 0; t < RIFF_BARS * BAR; t += step * 2)
            if (byTick.count (t) == 0)
                r.notes.push_back ({ t, (int) (step * 0.7), root, 96 });
    r.desc = in.desc + "  |  pedal";
    sortNotes (r.notes);
    return r;
}

Notes arrange (const Riff& riffIn, const Shape& shapeIn, Key key)
{
    Shape s = shapeIn;
    clampBorders (s);
    const Riff riff = s.pedal ? pedalize (riffIn, key) : riffIn;
    const int total = s.bars;
    // the riff, looped to the full length
    Notes looped;
    for (int b = 0; b < total; b += RIFF_BARS)
        for (auto& x : riff.notes)
            if (b * BAR + x.t < total * BAR) looped.push_back ({ b * BAR + x.t, x.len, x.pitch, x.vel });
    const Notes bursts = oneShots (looped, riff.step, total);        // fallback for bars whose first beat is silent
    const Notes portions[5] = { {}, barPortion (looped, total, 1), barPortion (looped, total, 2), barPortion (looped, total, 3), looped };

    Notes out;
    auto takeBar = [&] (int quarters, int b)
    {
        bool any = false;
        for (auto& x : portions[quarters]) if (x.t >= b * BAR && x.t < (b + 1) * BAR) { out.push_back (x); any = true; }
        if (! any && quarters == 1)                                  // nothing on the downbeat: use the riff's burst
            for (auto& x : bursts) if (x.t >= b * BAR && x.t < (b + 1) * BAR) out.push_back (x);
    };
    for (auto& sec : sections (s))
    {
        if (sec.kind == Kind::riser)
        {
            Notes ss = stepSequence (riff.notes, s.lift);
            if (sec.riserDensity == Kind::sparse) ss = oneShots (ss, S16, RIFF_BARS, true);   // bar 8: the pickup roll
            else if (sec.riserDensity == Kind::half) ss = halfBars (ss, RIFF_BARS);
            for (auto& x : ss) out.push_back ({ x.t + sec.start * BAR, x.len, x.pitch, x.vel });
            continue;
        }
        if (! s.intro && ! s.build)
            for (int b = sec.start; b < sec.end; ++b) takeBar (4, b);        // FLAT: the riff as it is
    }
    // INTRO hits every 4 / 2 / 1 bars, BUILD every bar; each plays the first 1-4 beats of its bar
    for (auto& h : hits (s)) takeBar (h.quarters, h.bar);
    applyAccents (out, s.accents);
    fixOverlaps (out);
    // nothing rings past the end
    for (auto& x : out) x.len = std::min (x.len, total * BAR - x.t);
    return out;
}

Notes teaser (const Notes& arranged, int step, int bars)
{
    return oneShots (arranged, step, bars);
}

Notes pedalFile (Key key, int bars)
{
    Notes out;
    const int root = 24 + key.pc;
    for (int b = 0; b < bars; ++b)
        for (int i = 1; i < 8; i += 2) out.push_back ({ (b * 8 + i) * S8, (int) (S8 * 0.8), root, 100 });
    return out;
}

//==============================================================================
//  Clone
//==============================================================================
Notes readMidiNotes (const juce::File& f, double* bpmOut)
{
    Notes out;
    juce::FileInputStream in (f);
    if (! in.openedOk()) return out;
    juce::MidiFile mf;
    if (! mf.readFrom (in)) return out;
    const int tpq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 480;
    const double scale = (double) TPB / tpq;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* e = seq.getEventPointer (i);
            const auto& m = e->message;
            if (bpmOut != nullptr && m.isTempoMetaEvent()) *bpmOut = 60.0 / m.getTempoSecondsPerQuarterNote();
            if (! m.isNoteOn()) continue;
            const double on = m.getTimeStamp();
            const double off = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() : on + tpq / 4.0;
            out.push_back ({ (int) std::lround (on * scale), std::max (10, (int) std::lround ((off - on) * scale)), m.getNoteNumber(), m.getVelocity() });
        }
    }
    sortNotes (out);
    return out;
}

CloneSource readClone (const juce::File& f)
{
    CloneSource c;
    c.name = f.getFileNameWithoutExtension();
    auto notes = readMidiNotes (f);
    if (notes.empty()) { c.error = "No notes found in " + f.getFileName(); return c; }
    // start at the first bar that has notes
    const int firstBar = notes.front().t / BAR;
    for (auto& n : notes) n.t -= firstBar * BAR;
    int end = 0;
    for (auto& n : notes) end = std::max (end, n.t + std::min (n.len, S16));
    c.sourceBars = juce::jlimit (1, 64, (end + BAR - 1) / BAR);
    // key: the file's key signature if it has one, otherwise from the notes
    {
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        if (in.openedOk() && mf.readFrom (in))
            for (int t = 0; t < mf.getNumTracks() && ! c.keyFromFile; ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isKeySignatureMetaEvent())
                    {
                        const int sf = e->message.getKeySignatureNumberOfSharpsOrFlats();
                        const bool minor = ! e->message.isKeySignatureMajorKey();
                        int majorPc = ((sf * 7) % 12 + 12) % 12;
                        c.key = { minor ? (majorPc + 9) % 12 : majorPc, minor };
                        c.keyFromFile = true;
                        break;
                    }
    }
    if (! c.keyFromFile)
    {
        // Krumhansl-Kessler profiles over duration-weighted pitch classes, with a bonus for the lowest
        // and most repeated note (acid loops hammer the root)
        static const double maj[] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double mi[]  = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double h[12] = {};
        std::map<int, int> count;
        for (auto& n : notes) { h[n.pitch % 12] += std::min (n.len, S8) + 30; count[n.pitch % 12]++; }
        int top = 0;
        for (auto& [pc, k] : count) if (k > count[top]) top = pc;
        h[top] *= 1.5;
        double best = -1e9;
        for (int pc = 0; pc < 12; ++pc)
            for (int m = 0; m < 2; ++m)
            {
                const double* p = m ? mi : maj;
                double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const double x = h[(i + pc) % 12], y = p[i];
                    sx += x; sy += y; sxx += x * x; syy += y * y; sxy += x * y;
                }
                const double r = (12 * sxy - sx * sy) / std::sqrt (std::max (1e-9, (12 * sxx - sx * sx) * (12 * syy - sy * sy)));
                const double score = r + (m ? 0.02 : 0.0);     // acid leans minor on a tie
                if (score > best) { best = score; c.key = { pc, m == 1 }; }
            }
    }
    // grid: 8ths if nothing falls between them
    bool on8 = true;
    std::map<int, int> perTick;
    for (auto& n : notes) { if (n.t % S8 != 0) on8 = false; perTick[n.t]++; }
    c.step = on8 ? S8 : S16;
    for (auto& [t, k] : perTick) if (k > 1) c.chords = true;
    // normalise to 8 bars: shorter loops repeat, longer files keep their first 8 bars
    const int srcBars = std::min (c.sourceBars, RIFF_BARS);
    for (int b = 0; b < RIFF_BARS; b += srcBars)
        for (auto& n : notes)
            if (n.t < srcBars * BAR && b * BAR + n.t < RIFF_BARS * BAR)
                c.notes.push_back ({ b * BAR + n.t, n.len, n.pitch, n.vel });
    sortNotes (c.notes);
    c.valid = ! c.notes.empty();
    return c;
}

Riff cloneRiff (const CloneSource& src, Key target, float variation, Rng& rng, bool exact)
{
    Riff r;
    r.cloned = true;
    r.chords = src.chords;
    r.step = src.step;
    r.groove = src.step == S8 ? Groove::rock8 : (src.chords ? Groove::pluck16 : Groove::loop16);
    // transpose to the new key (nearest way), then fix the mode's 3rd / 6th / 7th
    int shift = ((target.pc - src.key.pc) % 12 + 12) % 12;
    if (shift > 6) shift -= 12;
    for (auto n : src.notes)
    {
        n.pitch += shift;
        const int deg = ((n.pitch - target.pc) % 12 + 12) % 12;
        if (src.key.minor && ! target.minor && (deg == 3 || deg == 8)) n.pitch += 1;
        if (! src.key.minor && target.minor && (deg == 4 || deg == 9 || deg == 11)) n.pitch -= 1;
        r.notes.push_back (n);
    }
    const float v = exact ? 0.0f : juce::jlimit (0.0f, 1.0f, variation);
    juce::String how = "exact copy";
    if (v > 0.0f)
    {
        // vary bar by bar, but bars that were identical stay identical so the loop still loops
        std::map<juce::String, Notes> done;
        Notes out;
        const float notesAmt = std::min (1.0f, v * 1.4f) * 0.45f;
        const float rhythmAmt = v > 0.5f ? (v - 0.5f) * 2.0f * 0.3f : 0.0f;
        for (int b = 0; b < RIFF_BARS; ++b)
        {
            Notes bar = barsOf (r.notes, b, b + 1);
            juce::String keyStr;
            for (auto& n : bar) keyStr << n.t << ":" << n.pitch << ",";
            if (! done.count (keyStr))
            {
                std::map<int, std::vector<Note>> byTick;
                for (auto& n : bar) byTick[n.t].push_back (n);
                Notes nb;
                int prevPitch = bar.empty() ? 48 + target.pc : bar.front().pitch;
                for (int st = 0; st < BAR / r.step; ++st)
                {
                    const int t = st * r.step;
                    auto it = byTick.find (t);
                    if (it != byTick.end())
                    {
                        if (st > 0 && rng.uni() < rhythmAmt * 0.6) continue;          // drop a hit
                        auto group = it->second;
                        if (group.size() == 1 && rng.uni() < notesAmt)
                        {
                            auto& n = group[0];
                            const double r2 = rng.uni();
                            if (r2 < 0.3) n.pitch += n.pitch < 48 + target.pc + 6 ? 12 : -12;   // octave jump
                            else
                            {
                                int p = n.pitch + rng.pick (std::vector<int> { -5, -3, -2, 2, 3, 5, 7 });
                                while (! inScale (p - target.pc, target.minor)) ++p;
                                n.pitch = p;
                            }
                        }
                        for (auto& n : group) { nb.push_back (n); prevPitch = n.pitch; }
                    }
                    else if (st > 0 && rng.uni() < rhythmAmt)                         // add a hit
                        nb.push_back ({ t, (int) (r.step * 0.7), prevPitch, rng.range (84, 100) });
                }
                done[keyStr] = nb;
            }
            for (auto& n : done[keyStr]) out.push_back ({ n.t + b * BAR, n.len, n.pitch, n.vel });
        }
        r.notes = out;
        how = v > 0.5f ? "notes and rhythm varied" : "notes varied, rhythm kept";
    }
    sortNotes (r.notes);
    r.desc = "clone of " + src.name + "  |  " + how;
    return r;
}

Riff transposeRiff (const Riff& in, Key from, Key to)
{
    Riff r = in;
    int shift = ((to.pc - from.pc) % 12 + 12) % 12;
    if (shift > 6) shift -= 12;
    for (auto& n : r.notes)
    {
        n.pitch += shift;
        const int deg = ((n.pitch - to.pc) % 12 + 12) % 12;
        if (from.minor && ! to.minor && (deg == 3 || deg == 8)) n.pitch += 1;
        if (! from.minor && to.minor && (deg == 4 || deg == 9 || deg == 11)) n.pitch -= 1;
        n.pitch = juce::jlimit (0, 127, n.pitch);
    }
    return r;
}

//==============================================================================
//  Files
//==============================================================================
bool writeMidi (const juce::File& file, const Notes& notes, double bpm, const juce::StringArray& texts,
                const juce::String& trackName, Key key, int totalTicks)
{
    juce::MidiMessageSequence seq;
    auto meta = [&] (juce::MidiMessage m) { m.setTimeStamp (0); seq.addEvent (m); };
    meta (juce::MidiMessage::textMetaEvent (3, trackName));
    for (auto& t : texts) meta (juce::MidiMessage::textMetaEvent (1, t));
    meta (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (20.0, bpm))));
    meta (juce::MidiMessage::timeSignatureMetaEvent (4, 4));
    {
        // sharps (+) / flats (-) of the relative major
        static const int sfSharp[] = { 0, 7, 2, -3, 4, -1, 6, 1, -4, 3, -2, 5 };
        const int majorPc = key.minor ? (key.pc + 3) % 12 : key.pc;
        meta (juce::MidiMessage::keySignatureMetaEvent (sfSharp[majorPc], key.minor));
    }
    for (auto& n : notes)
    {
        auto on = juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, n.pitch), (juce::uint8) juce::jlimit (1, 127, n.vel));
        on.setTimeStamp (n.t);
        auto off = juce::MidiMessage::noteOff (1, juce::jlimit (0, 127, n.pitch));
        off.setTimeStamp (n.t + std::max (1, n.len));
        seq.addEvent (on);
        seq.addEvent (off);
    }
    seq.sort();
    seq.updateMatchedPairs();
    auto end = juce::MidiMessage::endOfTrack();
    end.setTimeStamp (std::max ((double) totalTicks, seq.getEndTime()));
    seq.addEvent (end);
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (TPB);
    mf.addTrack (seq);
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk()) return false;
    return mf.writeTo (out, 0);
}

juce::String makeId (Rng& rng)
{
    juce::String s;
    s << (juce::juce_wchar) ('A' + rng.range (0, 25)) << (juce::juce_wchar) ('A' + rng.range (0, 25))
      << rng.range (0, 9) << rng.range (0, 9) << rng.range (0, 9) << (juce::juce_wchar) ('A' + rng.range (0, 25));
    return s;
}

juce::String notesToString (const Notes& n)
{
    juce::String s;
    for (auto& x : n) s << x.t << "," << x.len << "," << x.pitch << "," << x.vel << ";";
    return s;
}

Notes notesFromString (const juce::String& s)
{
    Notes out;
    for (auto& item : juce::StringArray::fromTokens (s, ";", ""))
    {
        auto p = juce::StringArray::fromTokens (item, ",", "");
        if (p.size() == 4) out.push_back ({ p[0].getIntValue(), p[1].getIntValue(), p[2].getIntValue(), p[3].getIntValue() });
    }
    return out;
}
}
