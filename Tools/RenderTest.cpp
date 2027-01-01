// Drives the plugin like a host: generates riffs with the settings from the examples,
// plays a card on the 303 (stopped transport, then host-synced), checks the audio,
// writes MIDI files, and saves screenshots of the editor.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

using namespace acid;

struct FakeHead : public juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (playing);
        p.setPpqPosition (ppq);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature {});
        return p;
    }
    double bpm = 155.0, ppq = 0.0;
    bool playing = false;
};

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

class App : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "AcidMidRenderTest"; }
    const juce::String getApplicationVersion() override { return "1"; }
    void initialise (const juce::String& cmd) override
    {
        juce::MessageManager::callAsync ([this, cmd] { const int r = run (cmd); std::fflush (stdout); std::_Exit (r); });
    }
    void shutdown() override {}

    int run (const juce::String& cmd)
    {
        std::setvbuf (stdout, nullptr, _IONBF, 0);
        auto args = juce::StringArray::fromTokens (cmd, true);
        const juce::File outDir (args.size() > 0 ? args[0].unquoted() : "/tmp/acidmid");
        outDir.createDirectory();
        AcidMidProcessor proc;
        FakeHead head;
        proc.setPlayHead (&head);
        const double sr = 44100.0;
        const int block = 512;
        proc.prepareToPlay (sr, block);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;

        auto render = [&] (double seconds, bool hostPlaying, double& peak, int& noteOns)
        {
            head.playing = hostPlaying;
            const int blocks = (int) (seconds * sr / block);
            peak = 0; noteOns = 0;
            bool nan = false;
            for (int b = 0; b < blocks; ++b)
            {
                proc.processBlock (buf, midi);
                for (const auto m : midi) if (m.getMessage().isNoteOn()) ++noteOns;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                    {
                        const float v = buf.getSample (c, i);
                        if (! std::isfinite (v)) nan = true;
                        peak = std::max (peak, (double) std::abs (v));
                    }
                if (hostPlaying) head.ppq += block / sr * head.bpm / 60.0;
            }
            return ! nan;
        };

        // 1) the RY GLYPH settings: G# minor, 1/16 loops, 8 bars, FLAT, accents 0
        proc.setFlats (false);
        proc.setKey ({ 8, true });
        proc.setGroove (Groove::loop16);
        auto s = proc.getSettings().shape;
        s.bars = 8; s.build = false; s.rise = false; s.accents = 0.0f;
        proc.setShape (s, false);
        proc.generate();
        std::printf ("generated: %s\n", proc.getMessage().toRawUTF8());
        for (int i = 0; i < NUM_CARDS; ++i)
            std::printf ("  card %2d %s  %3d notes  %s\n", i + 1, proc.getCard (i).id.toRawUTF8(), (int) proc.getCard (i).arranged.size(),
                         proc.getCard (i).riff.desc.toRawUTF8());

        proc.play (0, false);
        double peak = 0; int ons = 0;
        bool ok = render (4.0, false, peak, ons);
        std::printf ("preview (transport stopped): finite %d, peak %.3f, note-ons %d (4 s at 155 BPM ~ %d expected)\n", (int) ok, peak, ons,
                     (int) (proc.getCard (0).arranged.size() * 4.0 / (8 * 4 * 60.0 / 155.0)));
        head.ppq = 32.0;            // host plays from bar 9
        ok = render (4.0, true, peak, ons);
        std::printf ("preview (host playing):      finite %d, peak %.3f, note-ons %d, play bar %.2f\n", (int) ok, peak, ons, proc.getPlayBar());
        proc.stop();
        render (0.5, false, peak, ons);
        std::printf ("after STOP: peak in last block %.5f\n", peak);

        // 2) the teaser settings: G minor pluck, 8 bars, BUILD, density 0, RISE
        proc.setFlats (true);
        proc.setKey ({ 7, true });
        proc.setGroove (Groove::pluck16);
        s = proc.getSettings().shape;
        s.bars = 8; s.build = true; s.rise = true; s.density = 0.0f; s.accents = 0.6f;
        proc.setShape (s, true);
        proc.generate();
        const auto& c = proc.getCard (2);
        std::printf ("pluck teaser card 3: %d notes; bars with notes in their first beat:", (int) c.arranged.size());
        for (int b = 0; b < 8; ++b) { int k = 0; for (auto& n : c.arranged) if (n.t >= b * BAR && n.t < b * BAR + TPB) ++k; std::printf (" %d", k); }
        std::printf ("\n");
        auto f = proc.saveCard (2);
        std::printf ("saved: %s (exists %d), teaser exists %d\n", f.getFullPathName().toRawUTF8(), (int) f.existsAsFile(),
                     (int) f.getSiblingFile (f.getFileNameWithoutExtension() + "_OS.mid").existsAsFile());
        auto drag = proc.fileFor (2, true, true);
        std::printf ("drag file: %s (%d notes read back)\n", drag.getFileName().toRawUTF8(), (int) readMidiNotes (drag).size());

        // 3) 24 bars: sparse 1-8, full 9-16, riser 17-24, rock groove with pedal
        proc.setKey ({ 9, true });
        proc.setGroove (Groove::rock8);
        s = proc.getSettings().shape;
        s.bars = 24; s.build = true; s.rise = true; s.sparseEnd = 8; s.halfEnd = 8; s.pedal = true; s.accents = 0.5f;
        proc.setShape (s, false);
        proc.generate();
        juce::String secTxt;
        for (auto& sec : sections (proc.getSettings().shape)) secTxt << kindName (sec.kind) << " " << sec.start + 1 << "-" << sec.end << "  ";
        std::printf ("24 bars rock+pedal: %s| card 1 %d notes\n", secTxt.toRawUTF8(), (int) proc.getCard (0).arranged.size());
        proc.play (AcidMidProcessor::kPedalSlot, false);
        render (1.0, false, peak, ons);
        std::printf ("pedal preview: peak %.3f, note-ons %d\n", peak, ons);
        proc.play (0, false);

        // 4) clone
        if (args.size() > 1)
        {
            const bool loaded = proc.loadCloneSource (juce::File (args[1].unquoted()));
            proc.setVariation (0.3f);
            s = proc.getSettings().shape;
            s.bars = 16; s.build = true; s.rise = false; s.sparseEnd = 8; s.halfEnd = 8; s.pedal = false; s.accents = 0.0f;
            proc.setShape (s, false);
            proc.setKey ({ 7, true });
            proc.generate();
            std::printf ("clone loaded %d: %s\n  card 1 (exact): %s\n  card 2: %s\n", (int) loaded, proc.getMessage().toRawUTF8(),
                         proc.getCard (0).riff.desc.toRawUTF8(), proc.getCard (1).riff.desc.toRawUTF8());
        }

        // state round trip
        juce::MemoryBlock st;
        proc.getStateInformation (st);
        AcidMidProcessor p2;
        p2.setStateInformation (st.getData(), (int) st.getSize());
        std::printf ("state: %d bytes, restored card 1 %s with %d notes (orig %d), bars %d\n", (int) st.getSize(), p2.getCard (0).id.toRawUTF8(),
                     (int) p2.getCard (0).arranged.size(), (int) proc.getCard (0).arranged.size(), p2.getSettings().shape.bars);

        // screenshots
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        ed->setSize (1400, 900);
        auto shot = [&] (const juce::String& name)
        {
            for (int i = 0; i < 10; ++i) pump (20);
            auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto file = outDir.getChildFile (name + ".png");
            file.deleteFile();
            juce::FileOutputStream o (file);
            juce::PNGImageFormat().writeImageToStream (im, o);
            std::printf ("saved %s\n", file.getFullPathName().toRawUTF8());
        };
        render (1.5, false, peak, ons);
        shot ("acidmid_clone16");
        proc.setCloneMode (false);
        proc.setGroove (Groove::loop16);
        s = proc.getSettings().shape;
        s.bars = 32; s.build = true; s.rise = true; s.density = 0.5f; s.accents = 0.5f;
        proc.setShape (s, true);
        proc.generate();
        render (2.0, false, peak, ons);
        shot ("acidmid_build32");
        // INTRO at 64 bars
        s = proc.getSettings().shape;
        s.bars = 64; s.build = false; s.intro = true; s.rise = true; s.pattern = 0.5f; s.stabDensity = 0;
        proc.setShape (s, true);
        s = proc.getSettings().shape;
        s.hitDensity[0] = 4; s.hitDensity[4] = 3; s.hitDensity[8] = 2;      // a few hits set by hand
        proc.setShape (s, false);
        proc.play (0, false);
        render (2.0, false, peak, ons);
        std::printf ("INTRO 64 bars + RISE: %s, card 1 %d notes\n", introText (proc.getSettings().shape).toRawUTF8(), (int) proc.getCard (0).arranged.size());
        shot ("acidmid_intro64");
        ed.reset();
        std::printf ("done\n");
        return 0;
    }
};

START_JUCE_APPLICATION (App)
