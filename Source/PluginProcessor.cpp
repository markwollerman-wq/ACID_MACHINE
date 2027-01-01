#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace acid;

AcidMidProcessor::AcidMidProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "PARAMS", makeLayout())
{
    settings.shape.bars = 8;
    settings.shape.accents = 0.5f;
    message = "Pick a key, a groove and a length, then press GENERATE.";
}

juce::AudioProcessorValueTreeState::ParameterLayout AcidMidProcessor::makeLayout()
{
    using P = juce::AudioParameterFloat;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<P> (juce::ParameterID { "cutoff", 1 }, "Cutoff", 0.0f, 1.0f, 0.35f));
    l.add (std::make_unique<P> (juce::ParameterID { "reso", 1 }, "Resonance", 0.0f, 1.0f, 0.62f));
    l.add (std::make_unique<P> (juce::ParameterID { "env", 1 }, "Env Mod", 0.0f, 1.0f, 0.55f));
    l.add (std::make_unique<P> (juce::ParameterID { "decay", 1 }, "Decay", 0.0f, 1.0f, 0.38f));
    l.add (std::make_unique<P> (juce::ParameterID { "drive", 1 }, "Drive", 0.0f, 1.0f, 0.3f));
    l.add (std::make_unique<P> (juce::ParameterID { "volume", 1 }, "Volume", 0.0f, 1.0f, 0.7f));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "square", 1 }, "Square", false));
    return l;
}

bool AcidMidProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void AcidMidProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    synth.prepare (sampleRate);
    monoScratch.assign ((size_t) juce::jmax (8192, samplesPerBlock * 2), 0.0f);
}

//==============================================================================
//  Preview playback: the selected riff loops on the 303, locked to the host's bars
//  while it plays, on its own clock when it's stopped
//==============================================================================
void AcidMidProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    buffer.clear();
    midi.clear();

    bool playing = false;
    double ppq = 0.0, bpm = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    hostBpm.store (bpm);
    hostPlaying.store (playing);
    if (bpm <= 1.0) bpm = 140.0;

    SynthParams sp;
    sp.cutoff = params.getRawParameterValue ("cutoff")->load();
    sp.resonance = params.getRawParameterValue ("reso")->load();
    sp.envMod = params.getRawParameterValue ("env")->load();
    sp.decay = params.getRawParameterValue ("decay")->load();
    sp.drive = params.getRawParameterValue ("drive")->load();
    sp.volume = params.getRawParameterValue ("volume")->load();
    sp.square = params.getRawParameterValue ("square")->load() > 0.5f;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    float* Rr = R;                                    // mono output: render the right side into scratch
    if (R == L)
    {
        if ((size_t) n > monoScratch.size()) return;
        std::fill (monoScratch.begin(), monoScratch.begin() + n, 0.0f);
        Rr = monoScratch.data();
    }

    if (stopRequested.exchange (false))
    {
        synth.allOff();
        for (int p = 0; p < 128; ++p) midi.addEvent (juce::MidiMessage::noteOff (1, p), 0);
    }

    std::shared_ptr<PlayData> data;
    {
        const juce::SpinLock::ScopedTryLockType lock (playLock);
        if (lock.isLocked()) data = playData;
    }
    const int slot = playSlot.load();
    const double tps = bpm / 60.0 * TPB / sr;          // ticks per sample
    const double w = n * tps;
    int rendered = 0;
    if (slot >= 0 && data != nullptr && data->length > 0)
    {
        double start;
        if (playing)
        {
            start = ppq * TPB;
            if (! wasHostPlaying || std::abs (start - lastBlockEndTick) > tps * 4.0 + 1.0) synth.allOff();   // started or jumped
        }
        else
        {
            if (wasHostPlaying || restartRequested.exchange (false)) { synth.allOff(); internalTick = 0.0; }
            start = internalTick;
            internalTick += w;
        }
        lastBlockEndTick = start + w;
        const double len = data->length;
        double t0 = std::fmod (start, len);
        if (t0 < 0) t0 += len;

        struct Hit { int offset; const Ev* ev; };
        Hit hits[512];
        int numHits = 0;
        for (int pass = 0; pass < 2; ++pass)
        {
            const double base = pass == 0 ? 0.0 : len;
            if (pass == 1 && t0 + w < len) break;
            for (auto& e : data->events)
            {
                const double tt = e.tick + base;
                if (tt >= t0 && tt < t0 + w && numHits < 512)
                    hits[numHits++] = { juce::jlimit (0, n - 1, (int) ((tt - t0) / tps)), &e };
            }
        }
        for (int h = 0; h < numHits; ++h)
        {
            const int off = hits[h].offset;
            if (off > rendered) { synth.render (L + rendered, Rr + rendered, off - rendered, sp); rendered = off; }
            const auto& e = *hits[h].ev;
            if (e.on)
            {
                synth.noteOn (e.pitch, e.vel, e.glide);
                midi.addEvent (juce::MidiMessage::noteOn (1, e.pitch, (juce::uint8) e.vel), off);
            }
            else
            {
                synth.noteOff (e.pitch);
                midi.addEvent (juce::MidiMessage::noteOff (1, e.pitch), off);
            }
        }
        playTick.store (std::fmod (t0 + w, len));
    }
    else
        lastBlockEndTick = -1.0;
    if (rendered < n) synth.render (L + rendered, Rr + rendered, n - rendered, sp);
    if (R == L) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + Rr[i]);
    wasHostPlaying = playing;
}

//==============================================================================
//  Settings
//==============================================================================
void AcidMidProcessor::setKey (Key k)
{
    const Key old = settings.key;
    settings.key = k;
    for (auto& c : cards) if (c.valid) c.riff = transposeRiff (c.riff, old, k);
    rearrange();
    message = "Key: " + k.name (settings.flats) + ". The riffs moved with it.";
    changed();
}

void AcidMidProcessor::setGroove (Groove g)
{
    settings.groove = g;
    if (settings.clone) setCloneMode (false);
    message = grooveName (g) + ": press GENERATE for new riffs in this groove.";
    changed();
}

void AcidMidProcessor::setCloneMode (bool on)
{
    settings.clone = on;
    message = on ? (cloneSource.valid ? "Clone: " + cloneSource.name + " - press GENERATE."
                                      : juce::String ("Clone: drop a MIDI file on the plugin, or press LOAD MIDI."))
                 : juce::String ("From scratch: press GENERATE.");
    changed();
}

void AcidMidProcessor::setShape (const Shape& s, bool fromDensityKnob)
{
    settings.shape = s;
    if (fromDensityKnob) { bordersFromDensity (settings.shape); bordersFromPattern (settings.shape); }
    clampBorders (settings.shape);
    if (! fromDensityKnob && settings.shape.intro && settings.shape.bodyBars() > 0)
    {
        // INTRO borders dragged by hand: the PATTERN knob follows (share of stabs that are every-bar)
        auto& sh = settings.shape;
        const float n4 = (float) (sh.stab4End / 4), n1 = (float) (sh.stab1End - sh.stab2End);
        sh.pattern = n4 + n1 > 0.0f ? juce::jlimit (0.0f, 1.0f, n1 / (n4 + n1)) : 0.5f;
    }
    if (! fromDensityKnob && settings.shape.build && settings.shape.bodyBars() > 0)
    {
        // borders dragged by hand: the DENSITY knob shows roughly how full the build is
        auto& sh = settings.shape;
        const float body = (float) sh.bodyBars();
        sh.density = juce::jlimit (0.0f, 1.0f, ((float) (sh.halfEnd - sh.sparseEnd) / 3.0f + (float) (sh.threeEnd - sh.halfEnd) * 2.0f / 3.0f
                                                 + (body - (float) sh.threeEnd)) / body);
    }
    rearrange();
    changed();
}

bool AcidMidProcessor::loadCloneSource (const juce::File& f)
{
    auto c = readClone (f);
    if (! c.valid) { message = c.error.isNotEmpty() ? c.error : "Couldn't read " + f.getFileName(); changed(); return false; }
    cloneSource = c;
    cloneFile = f;
    settings.clone = true;
    message = "Clone source: " + c.name + "  (" + c.key.name (true) + (c.keyFromFile ? ", from the file" : ", detected") + ", "
              + juce::String (c.sourceBars) + (c.sourceBars == 1 ? " bar" : " bars") + "). Press GENERATE.";
    changed();
    return true;
}

void AcidMidProcessor::generate()
{
    if (settings.clone && ! cloneSource.valid)
    {
        message = "Clone mode: drop a MIDI file on the plugin (or LOAD MIDI) first.";
        changed();
        return;
    }
    lastSeed = (juce::uint32) (juce::Time::currentTimeMillis() & 0x7fffffff);
    Rng rng (lastSeed);
    Decks decks;
    stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H%M%S");
    for (int i = 0; i < NUM_CARDS; ++i)
    {
        auto& c = cards[(size_t) i];
        if (c.locked && c.valid) continue;
        // card 1 of a clone is the exact copy in your key; the others vary by the VARIATION amount
        c.riff = settings.clone ? cloneRiff (cloneSource, settings.key, settings.variation, rng, i == 0)
                                : acid::generate (settings.groove, settings.key, rng, decks);
        c.id = makeId (rng);
        c.valid = true;
    }
    rearrange();
    message = settings.clone ? "10 clones of " + cloneSource.name + " in " + settings.key.name (settings.flats) + "."
                             : "10 new " + grooveName (settings.groove) + " riffs in " + settings.key.name (settings.flats) + ".";
    changed();
}

void AcidMidProcessor::rearrange()
{
    for (auto& c : cards)
    {
        if (! c.valid) continue;
        c.arranged = arrange (c.riff, settings.shape, settings.key);
        c.teaser = teaser (c.arranged, c.riff.step, settings.shape.bars);
    }
    pushPlayData();
}

//==============================================================================
//  Preview
//==============================================================================
Notes AcidMidProcessor::notesFor (int slot, bool teaserOnly) const
{
    if (slot >= 0 && slot < NUM_CARDS)
    {
        const auto& c = cards[(size_t) slot];
        return teaserOnly ? c.teaser : c.arranged;
    }
    if (slot == kPedalSlot) return pedalFile (settings.key, settings.shape.bars);
    if (slot == kHistorySlot) return historyNotes;
    return {};
}

void AcidMidProcessor::pushPlayData()
{
    const int slot = playSlot.load();
    if (slot < 0) return;
    auto notes = notesFor (slot, playTeaserFlag.load());
    const int bars = slot == kHistorySlot ? historyBars : settings.shape.bars;
    auto d = std::make_shared<PlayData>();
    d->length = lengthTicks (bars);
    // a note slides when it starts while the single note before it is still sounding
    std::map<int, int> perTick;
    for (auto& x : notes) perTick[x.t]++;
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const auto& x = notes[k];
        bool glide = false;
        if (perTick[x.t] == 1)
            for (size_t j = k; j-- > 0;)
            {
                if (notes[j].t == x.t) continue;
                glide = perTick[notes[j].t] == 1 && notes[j].t + notes[j].len > x.t && notes[j].pitch != x.pitch;
                break;
            }
        const int t = x.t % d->length;
        d->events.push_back ({ t, true, x.pitch, x.vel, glide });
        d->events.push_back ({ (x.t + std::max (1, x.len)) % d->length, false, x.pitch, 0, false });
    }
    std::sort (d->events.begin(), d->events.end(), [] (const Ev& a, const Ev& b)
               { return a.tick != b.tick ? a.tick < b.tick : (a.on != b.on ? ! a.on : a.pitch < b.pitch); });
    playBars.store (bars);
    std::shared_ptr<PlayData> old;
    {
        const juce::SpinLock::ScopedLockType lock (playLock);
        old = playData;
        playData = d;
    }
    // 'old' is released here, on the message thread
}

void AcidMidProcessor::play (int slot, bool teaserOnly)
{
    if (slot >= 0 && slot < NUM_CARDS && ! cards[(size_t) slot].valid) return;
    stopRequested.store (true);
    restartRequested.store (true);
    playTeaserFlag.store (teaserOnly);
    playSlot.store (slot);
    pushPlayData();
    changed();
}

void AcidMidProcessor::stop()
{
    playSlot.store (-1);
    stopRequested.store (true);
    changed();
}

bool AcidMidProcessor::loadHistoryFile (const juce::File& f)
{
    double bpm = 0.0;
    auto notes = readMidiNotes (f, &bpm);
    if (notes.empty()) { message = "No notes in " + f.getFileName(); changed(); return false; }
    int end = 0;
    for (auto& x : notes) end = std::max (end, x.t + x.len);
    historyBars = juce::jlimit (1, 256, (end + BAR - 1 - 60) / BAR);
    historyNotes = notes;
    historyName = f.getFileNameWithoutExtension();
    return true;
}

//==============================================================================
//  Files
//==============================================================================
juce::File AcidMidProcessor::getSaveFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("WOLLER Acid Mid");
}

juce::String AcidMidProcessor::fileName (int slot, bool teaserOnly) const
{
    const auto ks = settings.key.shortName (settings.flats).replace ("#", "s");
    const juce::String bpm = juce::String (getBpm(), 0);
    const auto st = stamp.isNotEmpty() ? stamp : juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H%M%S");
    if (slot == kPedalSlot)
        return "SS-PEDAL_" + ks + "_" + bpm + "bpm_" + juce::String (settings.shape.bars) + "bars_" + st;
    const auto& c = cards[(size_t) juce::jlimit (0, NUM_CARDS - 1, slot)];
    const juce::String shape = juce::String (settings.shape.intro ? "intro" : (settings.shape.build ? "build" : "flat"))
                               + (settings.shape.rise ? "-rise" : "");
    return c.id + "-AcidMid_" + juce::String (slot + 1).paddedLeft ('0', 2) + "_" + ks + "_" + bpm + "bpm_"
           + (c.riff.cloned ? juce::String ("clone") : grooveShort (c.riff.groove)) + "_" + juce::String (settings.shape.bars) + "bars-"
           + shape + (settings.shape.pedal ? "-pedal" : "") + "_" + st + (teaserOnly ? "_OS" : "");
}

juce::File AcidMidProcessor::fileFor (int slot, bool teaserOnly, bool forDrag)
{
    juce::File f;
    if (slot == kHistorySlot) return {};
    const auto name = fileName (slot, teaserOnly) + ".mid";
    f = forDrag ? juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("WOLLER Acid Mid").getChildFile (name)
                : getSaveFolder().getChildFile (stamp.isNotEmpty() ? stamp : "loose").getChildFile (name);
    juce::StringArray texts { "WOLLER Acid Mid",
                              "Created: " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S"),
                              "Key: " + settings.key.name (settings.flats),
                              "BPM: " + juce::String (getBpm(), 1) };
    juce::String track;
    if (slot == kPedalSlot)
    {
        texts.add ("SS-PEDAL: home note on the offbeat 8ths - stays put while the riff climbs");
        track = "SS-PEDAL - " + settings.key.name (settings.flats);
    }
    else
    {
        const auto& c = cards[(size_t) slot];
        texts.add ("Groove: " + (c.riff.cloned ? juce::String ("clone") : grooveName (c.riff.groove)));
        texts.add ("Riff: " + c.riff.desc);
        juce::String sec;
        for (auto& s : sections (settings.shape))
            sec << (s.kind == Kind::stabs ? "HITS every " + juce::String (s.period) + " (" + juce::String (s.quarters) + "/4 bar)" : kindName (s.kind))
                << " " << s.start + 1 << "-" << s.end
                << (s.kind == Kind::riser ? " (" + juce::String (lift (settings.shape.lift).name) + ", " + kindName (s.riserDensity).toLowerCase() + ")" : juce::String()) << "  ";
        texts.add ("Shape: " + sec.trim());
        if (teaserOnly) texts.add ("One-shot teaser: a 4-step burst per bar from the riff");
        track = "Acid Mid " + juce::String (slot + 1).paddedLeft ('0', 2) + (teaserOnly ? " OS" : "") + " - " + settings.key.name (settings.flats);
    }
    writeMidi (f, notesFor (slot, teaserOnly), getBpm(), texts, track, settings.key, lengthTicks (settings.shape.bars));
    return f;
}

juce::File AcidMidProcessor::saveCard (int slot)
{
    auto f = fileFor (slot, false, false);
    if (slot >= 0 && slot < NUM_CARDS) fileFor (slot, true, false);     // its teaser, same ID
    message = "Saved " + f.getFileName() + (slot < NUM_CARDS ? " (and its _OS teaser)" : "") + " to Music/WOLLER Acid Mid.";
    changed();
    return f;
}

//==============================================================================
//  State
//==============================================================================
void AcidMidProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("ACIDMID");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("keyPc", settings.key.pc);
    xml.setAttribute ("minor", settings.key.minor);
    xml.setAttribute ("flats", settings.flats);
    xml.setAttribute ("groove", (int) settings.groove);
    xml.setAttribute ("clone", settings.clone);
    xml.setAttribute ("variation", settings.variation);
    const auto& s = settings.shape;
    xml.setAttribute ("bars", s.bars);
    xml.setAttribute ("build", s.build);
    xml.setAttribute ("intro", s.intro);
    xml.setAttribute ("pattern", s.pattern);
    xml.setAttribute ("stab4End", s.stab4End);
    xml.setAttribute ("stab2End", s.stab2End);
    xml.setAttribute ("stab1End", s.stab1End);
    xml.setAttribute ("threeEnd", s.threeEnd);
    xml.setAttribute ("stabDensity", s.stabDensity);
    {
        juce::String hd;
        for (auto& [b, q] : s.hitDensity) hd << b << ":" << q << ";";
        xml.setAttribute ("hitDensity", hd);
    }
    xml.setAttribute ("rise", s.rise);
    xml.setAttribute ("lift", s.lift);
    xml.setAttribute ("density", s.density);
    xml.setAttribute ("sparseEnd", s.sparseEnd);
    xml.setAttribute ("halfEnd", s.halfEnd);
    xml.setAttribute ("accents", s.accents);
    xml.setAttribute ("pedal", s.pedal);
    xml.setAttribute ("cloneFile", cloneFile.getFullPathName());
    xml.setAttribute ("stamp", stamp);
    for (int i = 0; i < NUM_CARDS; ++i)
    {
        const auto& c = cards[(size_t) i];
        if (! c.valid) continue;
        auto* e = xml.createNewChildElement ("CARD");
        e->setAttribute ("i", i);
        e->setAttribute ("id", c.id);
        e->setAttribute ("locked", c.locked);
        e->setAttribute ("desc", c.riff.desc);
        e->setAttribute ("groove", (int) c.riff.groove);
        e->setAttribute ("step", c.riff.step);
        e->setAttribute ("chords", c.riff.chords);
        e->setAttribute ("cloned", c.riff.cloned);
        e->setAttribute ("notes", notesToString (c.riff.notes));
    }
    if (auto st = params.copyState().createXml()) xml.addChildElement (st.release());
    copyXmlToBinary (xml, dest);
}

void AcidMidProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("ACIDMID")) return;
    settings.key = { juce::jlimit (0, 11, xml->getIntAttribute ("keyPc", 7)), xml->getBoolAttribute ("minor", true) };
    settings.flats = xml->getBoolAttribute ("flats", true);
    settings.groove = (Groove) juce::jlimit (0, 3, xml->getIntAttribute ("groove", 3));
    settings.clone = xml->getBoolAttribute ("clone", false);
    settings.variation = (float) xml->getDoubleAttribute ("variation", 0.3);
    auto& s = settings.shape;
    s.bars = xml->getIntAttribute ("bars", 8);
    s.build = xml->getBoolAttribute ("build", false);
    s.intro = xml->getBoolAttribute ("intro", false);
    s.pattern = (float) xml->getDoubleAttribute ("pattern", 0.5);
    s.stab4End = xml->getIntAttribute ("stab4End", 0);
    s.stab2End = xml->getIntAttribute ("stab2End", 0);
    s.stab1End = xml->getIntAttribute ("stab1End", s.stab2End);
    s.threeEnd = xml->getIntAttribute ("threeEnd", s.halfEnd);
    s.stabDensity = juce::jlimit (0, 4, xml->getIntAttribute ("stabDensity", 0));
    s.hitDensity.clear();
    for (auto& item : juce::StringArray::fromTokens (xml->getStringAttribute ("hitDensity"), ";", ""))
        if (item.contains (":")) s.hitDensity[item.upToFirstOccurrenceOf (":", false, false).getIntValue()]
                                     = juce::jlimit (1, 4, item.fromFirstOccurrenceOf (":", false, false).getIntValue());
    s.rise = xml->getBoolAttribute ("rise", false);
    s.lift = xml->getIntAttribute ("lift", 0);
    s.density = (float) xml->getDoubleAttribute ("density", 1.0);
    s.sparseEnd = xml->getIntAttribute ("sparseEnd", 0);
    s.halfEnd = xml->getIntAttribute ("halfEnd", 0);
    s.accents = (float) xml->getDoubleAttribute ("accents", 0.5);
    s.pedal = xml->getBoolAttribute ("pedal", false);
    clampBorders (s);
    stamp = xml->getStringAttribute ("stamp");
    cloneFile = juce::File (xml->getStringAttribute ("cloneFile"));
    if (cloneFile.existsAsFile()) cloneSource = readClone (cloneFile);
    for (auto* e : xml->getChildWithTagNameIterator ("CARD"))
    {
        const int i = e->getIntAttribute ("i", -1);
        if (i < 0 || i >= NUM_CARDS) continue;
        auto& c = cards[(size_t) i];
        c.id = e->getStringAttribute ("id");
        c.locked = e->getBoolAttribute ("locked");
        c.riff.desc = e->getStringAttribute ("desc");
        c.riff.groove = (Groove) juce::jlimit (0, 3, e->getIntAttribute ("groove", 3));
        c.riff.step = e->getIntAttribute ("step", S16);
        c.riff.chords = e->getBoolAttribute ("chords");
        c.riff.cloned = e->getBoolAttribute ("cloned");
        c.riff.notes = notesFromString (e->getStringAttribute ("notes"));
        c.valid = ! c.riff.notes.empty();
    }
    if (auto* st = xml->getChildByName (params.state.getType())) params.replaceState (juce::ValueTree::fromXml (*st));
    rearrange();
    changed();
}

juce::AudioProcessorEditor* AcidMidProcessor::createEditor() { return new AcidMidEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AcidMidProcessor(); }
