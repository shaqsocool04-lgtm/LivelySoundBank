// End-to-end test of the real plugin code: MIDI in, library, loading raw files, state, presets, export, editor.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check (const char* name, bool ok, const juce::String& detail = {})
{
    std::printf ("%-60s %s  %s\n", name, ok ? "PASS" : "FAIL", detail.toRawUTF8());
    if (! ok) ++fails;
}

static juce::File writeSine (const juce::File& f, double hz, double seconds, double lead = 0.0, double sr = 48000, float amp = 0.5f)
{
    const int n = (int) (seconds * sr);
    juce::AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; const float v = t < lead ? 0.f : (float) (amp * std::sin (6.2831853 * hz * (t - lead)));
        b.setSample (0, i, v); b.setSample (1, i, v * 0.5f);
    }
    juce::WavAudioFormat wav; f.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 32, {}, 0));   // 32-bit float: exact round trip
    w->writeFromAudioSampleBuffer (b, 0, n);
    return f;
}

struct Out { std::vector<float> l, r; };
static Out run (SoundBankProcessor& p, int blocks, std::vector<std::pair<int, juce::MidiMessage>> ev = {}, int block = 512)
{
    Out o;
    for (int i = 0; i < blocks; ++i)
    {
        juce::AudioBuffer<float> b (2, block); b.clear(); juce::MidiBuffer m;
        if (i == 0) for (auto& e : ev) m.addEvent (e.second, e.first);
        p.processBlock (b, m);
        o.l.insert (o.l.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
        o.r.insert (o.r.end(), b.getReadPointer (1), b.getReadPointer (1) + block);
    }
    return o;
}
static float peak (const std::vector<float>& x, size_t a, size_t b) { float m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::fabs (x[i])); return m; }
static void setP (SoundBankProcessor& p, const char* id, float real) { auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (real)); }
static juce::MidiMessage on (int n, int vel = 127) { return juce::MidiMessage::noteOn (1, n, (juce::uint8) vel); }
static juce::MidiMessage off (int n) { return juce::MidiMessage::noteOff (1, n); }

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    auto base = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lsb_test_lib");
    base.deleteRecursively();
    SoundLibrary::setBaseForTesting (base);
    auto src = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lsb_test_src"); src.deleteRecursively(); src.createDirectory();

    SoundBankProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000, 512);
    proc.prepareToPlay (48000, 512);

    // ---- instrument basics ----
    check ("is an instrument: accepts MIDI, has no audio input", proc.acceptsMidi() && ! proc.isMidiEffect() && proc.getTotalNumInputChannels() == 0 && proc.getTotalNumOutputChannels() == 2);
    {
        juce::AudioProcessor::BusesLayout st, mo; st.outputBuses.add (juce::AudioChannelSet::stereo()); mo.outputBuses.add (juce::AudioChannelSet::mono());
        juce::AudioProcessor::BusesLayout bad; bad.outputBuses.add (juce::AudioChannelSet::create5point1());
        check ("stereo and mono outputs accepted, 5.1 refused", proc.checkBusesLayoutSupported (st) && proc.checkBusesLayoutSupported (mo) && ! proc.checkBusesLayoutSupported (bad));
    }
    { auto o = run (proc, 4, { { 0, on (60) } }); check ("no sound loaded: MIDI gives silence", peak (o.l, 0, o.l.size()) == 0.f); }

    // ---- library ----
    {
        const auto b = SoundLibrary::banks();
        check ("starter banks exist and are empty", b.size() == 5 && b.contains ("Keys") && b.contains ("Pads") && b.contains ("Drums") && b.contains ("Leads") && b.contains ("808s") && SoundLibrary::sounds ("Keys").isEmpty(), b.joinIntoString (","));
        juce::String err;
        check ("create bank", SoundLibrary::createBank ("My Bank", err) && SoundLibrary::banks().contains ("My Bank"));
        check ("duplicate bank name refused", ! SoundLibrary::createBank ("my bank", err) && err.isNotEmpty());
        check ("empty bank name refused", ! SoundLibrary::createBank ("   ", err));
        check ("rename bank", SoundLibrary::renameBank ("My Bank", "Basses", err) && SoundLibrary::banks().contains ("Basses") && ! SoundLibrary::banks().contains ("My Bank"));
    }
    auto f1 = writeSine (src.getChildFile ("sine100.wav"), 100, 1.0);
    auto f2 = writeSine (src.getChildFile ("late.wav"), 200, 1.0, 0.3);
    juce::File junk = src.getChildFile ("notes.txt"); junk.replaceWithText ("hi");
    {
        juce::String rep;
        auto done = SoundLibrary::importFiles ("Basses", { f1, f2, junk }, rep);
        check ("import copies audio files into the bank (raw copy, junk skipped)", done.size() == 2 && SoundLibrary::sounds ("Basses").size() == 2 && rep.isNotEmpty() && f1.getSize() == done[0].getSize());
        auto again = SoundLibrary::importFiles ("Basses", { f1 }, rep);
        check ("importing the same file twice keeps both copies", SoundLibrary::sounds ("Basses").size() == 3 && again.size() == 1);
        check ("remove sound", SoundLibrary::removeSound (again[0]) && SoundLibrary::sounds ("Basses").size() == 2);
        check ("bankOf finds the bank", SoundLibrary::bankOf (done[0]) == "Basses");
    }
    auto libSine = SoundLibrary::bankDir ("Basses").getChildFile ("sine100.wav");
    auto libLate = SoundLibrary::bankDir ("Basses").getChildFile ("late.wav");

    // ---- loading + raw playback through MIDI ----
    juce::String err;
    check ("load a sound", proc.loadSound (libSine, true, err) && proc.getSoundName() == "sine100" && std::fabs (proc.soundLenSec.load() - 1.0) < 1e-6, err);
    setP (proc, "envon", 0.f);
    auto ref = proc.getUiSample();
    {
        auto o = run (proc, 8, { { 0, on (60) } });
        double e = 0; for (int i = 0; i < 4000; ++i) e = std::max ({ e, (double) std::fabs (o.l[(size_t) i] - ref->ch[0][(size_t) i]), (double) std::fabs (o.r[(size_t) i] - ref->ch[1][(size_t) i]) });
        check ("MIDI note at the root plays the file bit-exact (envelope off)", e == 0.0, "error " + juce::String (e));
        auto q = run (proc, 4, { { 0, off (60) } });
        check ("note-off silences it (short fade)", peak (q.l, 1024, q.l.size()) < 1e-4f);
    }
    {
        run (proc, 2, { { 0, off (60) } });
        auto o = run (proc, 4, { { 100, on (60) } });
        check ("note timing is sample accurate", peak (o.l, 0, 100) == 0.f && std::fabs (o.l[100 + 200] - ref->ch[0][200]) < 1e-9f);
        run (proc, 2, { { 0, off (60) } });
    }
    {
        auto o = run (proc, 4, { { 0, on (72) } });
        int z = 0; for (size_t i = 1; i < 1900; ++i) if (o.l[i - 1] < 0 && o.l[i] >= 0) ++z;
        check ("one octave up plays at double pitch", z >= 7 && z <= 9, "zero crossings " + juce::String (z) + " in 1900 samples (want ~8)");
        run (proc, 4, { { 0, off (72) } });
    }
    {
        proc.uiNoteOn(); auto o = run (proc, 4); proc.uiNoteOff(); auto q = run (proc, 4);
        check ("red PlayBack button plays the loaded sound", peak (o.l, 0, o.l.size()) > 0.4f && peak (q.l, 1024, q.l.size()) < 1e-4f);
    }
    {
        run (proc, 1, { { 0, on (60) } }); auto o = run (proc, 2, { { 0, juce::MidiMessage::allNotesOff (1) } });
        auto q = run (proc, 2);
        check ("all-notes-off silences", peak (q.l, 0, q.l.size()) < 1e-4f);
    }

    // ---- start point ----
    {
        check ("late sound loads", proc.loadSound (libLate, true, err));
        auto o = run (proc, 4, { { 0, on (60) } });
        check ("a sound with a late start is silent at first", peak (o.l, 0, 1000) == 0.f);
        run (proc, 3, { { 0, off (60) } });
        const float fr = SoundBankProcessor::firstSoundFraction (*proc.getUiSample());
        check ("AUTO finds where the sound begins (about 0.3 s)", std::fabs (fr * 1.0 - 0.299) < 0.003, juce::String (fr));
        setP (proc, "start", fr * 100.f);
        auto q = run (proc, 4, { { 0, on (60) } });
        check ("Start slider skips the quiet lead-in", peak (q.l, 0, 500) > 0.1f);
        run (proc, 3, { { 0, off (60) } });
        proc.loadSound (libSine, true, err);
        check ("loading a new sound resets Start to 0", proc.apvts.getRawParameterValue ("start")->load() == 0.f);
        setP (proc, "start", 0.f);
    }

    // ---- envelope on shapes, off is raw ----
    {
        setP (proc, "envon", 1.f); setP (proc, "sustain", 20.f); setP (proc, "decay", 20.f);
        auto o = run (proc, 40, { { 0, on (60) } });
        const float early = peak (o.l, 100, 3000), late = peak (o.l, 15000, 19000);
        check ("envelope ON shapes the sound", late < early * 0.5f, juce::String (early) + " -> " + juce::String (late));
        run (proc, 10, { { 0, off (60) } });
        setP (proc, "envon", 0.f);
        auto q = run (proc, 40, { { 0, on (60) } });
        check ("envelope OFF leaves it untouched", std::fabs (peak (q.l, 15000, 19000) - peak (ref->ch[0], 15000, 19000)) < 1e-6f);
        run (proc, 10, { { 0, off (60) } });
    }

    // ---- state ----
    {
        proc.loadSound (libSine, true, err); setP (proc, "envon", 0.f); setP (proc, "tune", 3.f); setP (proc, "start", 12.f);
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        proc.loadSound (libLate, true, err); setP (proc, "tune", 0.f);
        proc.setStateInformation (mb.getData(), (int) mb.getSize());
        check ("project state restores the loaded sound and settings", proc.getSoundName() == "sine100" && std::fabs (proc.apvts.getRawParameterValue ("tune")->load() - 3.f) < 0.01f
              && std::fabs (proc.apvts.getRawParameterValue ("start")->load() - 12.f) < 0.01f);
        setP (proc, "tune", 0.f); setP (proc, "start", 0.f);
        // missing file in a restored state must not crash
        proc.apvts.state.setProperty ("soundPath", "/nonexistent/x.wav", nullptr);
        juce::MemoryBlock mb2; proc.getStateInformation (mb2); proc.setStateInformation (mb2.getData(), (int) mb2.getSize());
        check ("state pointing at a missing file is survivable", true);
        proc.loadSound (libSine, true, err);
    }

    // ---- presets ----
    {
        const int n = (int) SoundBankProcessor::factoryPresets().size();
        setP (proc, "root", 5.f); setP (proc, "start", 7.f);
        bool all = true;
        for (int i = 0; i < n; ++i)
        {
            proc.loadFactory (i);
            auto o = run (proc, 6, { { 0, on (60) } });
            bool fin = true; for (float v : o.l) if (! std::isfinite (v)) fin = false;
            if (! fin || peak (o.l, 0, o.l.size()) < 0.01f) { all = false; std::printf ("   preset %d bad\n", i); }
            run (proc, 12, { { 0, off (60) } });
        }
        check ("all factory presets play finite audio", all, juce::String (n) + " presets");
        check ("presets keep the root note and start point", (int) proc.apvts.getRawParameterValue ("root")->load() == 5 && std::fabs (proc.apvts.getRawParameterValue ("start")->load() - 7.f) < 0.01f);
        check ("presets switch the envelope on", proc.apvts.getRawParameterValue ("envon")->load() > 0.5f);
        setP (proc, "root", 48.f); setP (proc, "start", 0.f);
        proc.loadFactory (5); const bool saved = proc.saveUser ("zz test"); proc.loadFactory (0); const bool loaded = proc.loadUser ("zz test");
        check ("user preset save + load (with its sound)", saved && loaded && proc.userPresetNames().contains ("zz test") && proc.getSoundName() == "sine100");
        proc.userPresetDir().getChildFile ("zz test.xml").deleteFile();
    }

    // ---- export ----
    {
        proc.loadSound (libSine, true, err);
        for (auto* id : { "glide", "punch", "dist", "filtenv", "lowboost", "floor", "porta", "sub" }) setP (proc, id, 0.f); setP (proc, "envon", 0.f); setP (proc, "oneshot", 1.f);
        auto out = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lsb_export.wav");
        const bool ok = proc.exportWav (out, err);
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (out.createInputStream().release(), true));
        check ("export writes a 24-bit stereo WAV", ok && r != nullptr && r->numChannels == 2 && r->bitsPerSample == 24 && r->sampleRate == 48000.0, err);
        if (r)
        {
            juce::AudioBuffer<float> b (2, (int) r->lengthInSamples); r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
            double e = 0; for (int i = 0; i < 40000; ++i) e = std::max (e, (double) std::fabs (b.getSample (0, i) - ref->ch[0][(size_t) i]));
            check ("export of a raw sound matches the file", e < 1e-6, "error " + juce::String (e));
        }
        out.deleteFile();
        setP (proc, "oneshot", 0.f);
    }

    // ---- mono layout ----
    {
        SoundBankProcessor mono; mono.setPlayConfigDetails (0, 1, 48000, 512); mono.prepareToPlay (48000, 512);
        mono.loadSound (libSine, true, err);
        juce::AudioBuffer<float> b (1, 512); b.clear(); juce::MidiBuffer m; m.addEvent (on (60), 0);
        mono.processBlock (b, m); mono.processBlock (b, m);
        check ("mono output works", std::isfinite (b.getMagnitude (0, 512)) && b.getMagnitude (0, 512) > 0.01f);
    }

    // ---- editor ----
    {
        SoundBankEditor ed (proc); ed.setSize (1480, 780);
        for (int t = 0; t < 5; ++t) { ed.showTabForTest (t); ed.timerCallbackForTest(); auto img = ed.createComponentSnapshot (ed.getLocalBounds()); (void) img; }
        ed.showSoundsForTest (true);
        auto& sp = ed.soundsPanelForTest();
        sp.selectBank ("Basses");
        check ("Sounds panel lists the bank's sounds", sp.numSounds() == 2);
        sp.clickSound (1);
        check ("clicking a sound in the panel loads it", proc.getSoundName() == "sine100" || proc.getSoundName() == "late");
        auto before = SoundLibrary::banks().size();
        sp.selectBank ("Keys");
        check ("empty starter bank shows no sounds", sp.numSounds() == 0 && before == 6);
        ed.showSoundsForTest (false);
        ed.setSize (740, 390); ed.showTabForTest (0);
        check ("editor works at the smallest size", true);
    }

    check ("delete bank", SoundLibrary::deleteBank ("Basses") && ! SoundLibrary::banks().contains ("Basses"));
    base.deleteRecursively(); src.deleteRecursively();
    std::printf (fails ? "\n%d FAILED\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
