// Prints the arranged riffs as step grids, to check the engine against the examples.
#include "../Source/AcidEngine.h"
#include <cstdio>
using namespace acid;

static void grid (const char* title, const Notes& n, int bars)
{
    static const char* nm[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    std::printf ("%s  (%d notes)\n", title, (int) n.size());
    for (int b = 0; b < bars; ++b)
    {
        std::printf ("  bar%2d:", b + 1);
        for (int s = 0; s < 16; ++s)
        {
            juce::String cell = ".";
            int cnt = 0, vmax = 0;
            for (auto& x : n) if (x.t == b * BAR + s * S16) { if (cnt++ == 0) cell = juce::String (nm[x.pitch % 12]) + juce::String (x.pitch / 12 - 1); vmax = std::max (vmax, x.vel); }
            if (cnt > 1) cell << "+" << (cnt - 1);
            if (vmax >= 110) cell << "!";
            std::printf (" %-6s", cell.toRawUTF8());
        }
        std::printf ("\n");
    }
}

int main (int argc, char** argv)
{
    Rng rng (12345);
    Decks decks;
    // 1) RY GLYPH-like: G# minor, 1/16 loops, 8 bars FLAT, accents 0
    {
        Key k { 8, true };
        Shape s; s.bars = 8; s.build = false; s.accents = 0.0f;
        for (int i = 0; i < 3; ++i) { auto r = generate (Groove::loop16, k, rng, decks); std::printf ("loop: %s\n", r.desc.toRawUTF8()); grid ("  G#m 1/16 loops FLAT", arrange (r, s, k), 2); }
    }
    // 2) teaser-like: G minor pluck, 8 bars, BUILD, density 0, RISE
    {
        Key k { 7, true };
        Shape s; s.bars = 8; s.build = true; s.rise = true; s.density = 0.0f; bordersFromDensity (s); s.accents = 0.5f;
        auto r = generate (Groove::pluck16, k, rng, decks);
        std::printf ("pluck: %s\n", r.desc.toRawUTF8());
        for (auto& sec : sections (s)) std::printf ("  section %d-%d %s (riser at %s)\n", sec.start + 1, sec.end, kindName (sec.kind).toRawUTF8(), kindName (sec.riserDensity).toRawUTF8());
        grid ("  Gm pluck sparse riser", arrange (r, s, k), 8);
        s.density = 1.0f; bordersFromDensity (s);
        grid ("  same riff, full riser", arrange (r, s, k), 8);
    }
    // 3) 16 bars: sparse 1-8, full 9-16
    {
        Key k { 8, true };
        Shape s; s.bars = 16; s.build = true; s.sparseEnd = 8; s.halfEnd = 8; s.accents = 0.0f;
        auto r = generate (Groove::loop16, k, rng, decks);
        auto a = arrange (r, s, k);
        grid ("  16 bars sparse 1-8, full 9-16 (bars 7-10)", Notes (a.begin(), a.end()), 0);
        Notes part; for (auto& x : a) if (x.t >= 6 * BAR && x.t < 10 * BAR) part.push_back ({ x.t - 6 * BAR, x.len, x.pitch, x.vel });
        grid ("  bars 7-10", part, 4);
    }
    // 4) density borders for 32 bars + rise
    for (float d : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        Shape s; s.bars = 32; s.build = true; s.rise = true; s.density = d; bordersFromDensity (s);
        juce::String t;
        for (auto& sec : sections (s)) t << kindName (sec.kind) << " " << sec.start + 1 << "-" << sec.end << "  ";
        std::printf ("density %.2f: %s\n", d, t.toRawUTF8());
    }
    // 4b) INTRO: stabs every 4, then every 2, then every bar, filling the length
    for (int bars : { 35, 64, 128 })
        for (float p : { 0.0f, 0.5f, 1.0f })
        {
            Shape s; s.bars = bars; s.intro = true; s.pattern = p; bordersFromPattern (s);
            juce::String t;
            for (auto& sec : sections (s)) t << kindName (sec.kind) << " every " << sec.period << " q" << sec.quarters << " " << sec.start + 1 << "-" << sec.end << "  ";
            std::printf ("INTRO %3d bars, pattern %.1f: %s  [%s]\n", bars, p, introText (s).toRawUTF8(), t.toRawUTF8());
        }
    {
        Key k { 7, true };
        Shape s; s.bars = 35; s.intro = true; s.pattern = 0.5f; bordersFromPattern (s);
        auto r = generate (Groove::acid16, k, rng, decks);
        auto a = arrange (r, s, k);
        juce::String hitBars;
        for (int b = 0; b < 35; ++b) { bool any = false; for (auto& x : a) if (x.t >= b * BAR && x.t < (b + 1) * BAR) any = true; hitBars << (any ? "x" : "-"); }
        std::printf ("INTRO 35 bars %s -> bars with a stab: %s\n", introText (s).toRawUTF8(), hitBars.toRawUTF8());
        s.bars = 43; s.rise = true; bordersFromPattern (s);
        a = arrange (r, s, k);
        hitBars = "";
        for (int b = 0; b < 43; ++b) { bool any = false; for (auto& x : a) if (x.t >= b * BAR && x.t < (b + 1) * BAR) any = true; hitBars << (any ? "x" : "-"); }
        std::printf ("INTRO 43 bars + RISE %s -> %s\n", introText (s).toRawUTF8(), hitBars.toRawUTF8());
    }

    {
        // what each hit plays: beats used per bar for the 35-bar intro
        Key k { 7, true };
        Shape s; s.bars = 35; s.intro = true; s.pattern = 0.5f; bordersFromPattern (s);
        auto r = generate (Groove::loop16, k, rng, decks);
        auto a = arrange (r, s, k);
        juce::String line;
        for (int b = 0; b < 35; ++b)
        {
            int last = -1;
            for (auto& x : a) if (x.t >= b * BAR && x.t < (b + 1) * BAR) last = std::max (last, (x.t - b * BAR) / TPB);
            line << (last < 0 ? "-" : juce::String (last + 1));
        }
        std::printf ("INTRO 35 bars %s -> beats reached per bar: %s\n", introText (s).toRawUTF8(), line.toRawUTF8());
        Shape sb; sb.bars = 32; sb.build = true; sb.density = 0.5f; bordersFromDensity (sb);
        a = arrange (r, sb, k);
        line = "";
        for (int b = 0; b < 32; ++b)
        {
            int last = -1;
            for (auto& x : a) if (x.t >= b * BAR && x.t < (b + 1) * BAR) last = std::max (last, (x.t - b * BAR) / TPB);
            line << (last < 0 ? "-" : juce::String (last + 1));
        }
        juce::String t;
        for (auto& sec : sections (sb)) t << kindName (sec.kind) << " " << sec.start + 1 << "-" << sec.end << "  ";
        std::printf ("BUILD 32 bars density 0.5: %s-> beats reached: %s\n", t.toRawUTF8(), line.toRawUTF8());
    }

    {
        // STAB knob + per-hit overrides
        Key k { 7, true };
        Shape s; s.bars = 35; s.intro = true; s.pattern = 0.5f; bordersFromPattern (s);
        auto r = generate (Groove::loop16, k, rng, decks);
        auto beats = [&] (const Shape& sh)
        {
            auto a = arrange (r, sh, k);
            juce::String line;
            for (int b = 0; b < sh.bars; ++b)
            {
                int last = -1;
                for (auto& x : a) if (x.t >= b * BAR && x.t < (b + 1) * BAR) last = std::max (last, (x.t - b * BAR) / TPB);
                line << (last < 0 ? "-" : juce::String (last + 1));
            }
            return line;
        };
        s.stabDensity = 0; std::printf ("STAB GROW: %s\n", beats (s).toRawUTF8());
        s.stabDensity = 2; std::printf ("STAB 1/2:  %s\n", beats (s).toRawUTF8());
        s.stabDensity = 4; std::printf ("STAB FULL: %s\n", beats (s).toRawUTF8());
        s.stabDensity = 1; s.hitDensity[0] = 4; s.hitDensity[8] = 2; s.hitDensity[16] = 3;
        std::printf ("STAB 1/4 + bar1 full, bar9 1/2, bar17 3/4: %s\n", beats (s).toRawUTF8());
        Shape b; b.bars = 16; b.build = true; b.density = 0.5f; bordersFromDensity (b); b.hitDensity[0] = 4; b.hitDensity[15] = 1;
        std::printf ("BUILD 16 + bar1 full, bar16 1/4:  %s\n", beats (b).toRawUTF8());
    }

    // 5) rock pedal mode
    {
        Key k { 9, true };
        Shape s; s.bars = 8; s.pedal = true;
        auto r = generate (Groove::rock8, k, rng, decks);
        std::printf ("rock: %s\n", r.desc.toRawUTF8());
        Shape s0 = s; s0.pedal = false;
        grid ("  Am rock riff", arrange (r, s0, k), 2);
        grid ("  Am rock riff, PEDAL", arrange (r, s, k), 2);
    }
    // 6) clone
    if (argc > 1)
    {
        auto c = readClone (juce::File (juce::String (argv[1])));
        std::printf ("clone %s: valid %d, key %s (%s), bars %d, step %d, chords %d\n", c.name.toRawUTF8(), (int) c.valid,
                     c.key.name().toRawUTF8(), c.keyFromFile ? "file" : "detected", c.sourceBars, c.step, (int) c.chords);
        Shape s; s.bars = 8;
        auto r0 = cloneRiff (c, { 7, true }, 0.0f, rng, true);
        grid ("  clone exact in G minor", arrange (r0, s, { 7, true }), 4);
        auto r1 = cloneRiff (c, { 7, true }, 0.3f, rng, false);
        grid ("  clone variation 0.3", arrange (r1, s, { 7, true }), 4);
        auto r2 = cloneRiff (c, { 7, true }, 0.9f, rng, false);
        grid ("  clone variation 0.9", arrange (r2, s, { 7, true }), 4);
        writeMidi (juce::File ("/tmp/clone_test.mid"), arrange (r1, s, { 7, true }), 155, { "WOLLER Acid Mid" }, "test", { 7, true }, lengthTicks (8));
        auto back = readMidiNotes (juce::File ("/tmp/clone_test.mid"));
        std::printf ("wrote + read back %d notes\n", (int) back.size());
    }
    return 0;
}
