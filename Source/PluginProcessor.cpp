#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

namespace
{
    File& baseOverride() { static File f; return f; }
    const char* kSoundPath = "soundPath";
}

// =====================================================================================
//  Sound library
// =====================================================================================
File SoundLibrary::base()
{
    if (baseOverride() != File()) return baseOverride();
   #if JUCE_MAC
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Application Support").getChildFile ("LivelySoundBank");
   #else
    return File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("LivelySoundBank");
   #endif
}
File SoundLibrary::root() { return base().getChildFile ("Sounds"); }
void SoundLibrary::setBaseForTesting (const File& f) { baseOverride() = f; }

void SoundLibrary::ensureDefaults()
{
    const auto marker = base().getChildFile (".initialised");
    if (marker.exists()) return;
    for (auto* n : { "808s", "Drums", "Keys", "Pads", "Leads" }) root().getChildFile (n).createDirectory();
    marker.create();
}

String SoundLibrary::cleanName (const String& s)
{
    auto n = File::createLegalFileName (s.trim()).trim();
    while (n.startsWithChar ('.')) n = n.substring (1);
    return n;
}

StringArray SoundLibrary::banks()
{
    StringArray a;
    for (auto& d : root().findChildFiles (File::findDirectories | File::ignoreHiddenFiles, false)) a.add (d.getFileName());
    a.sortNatural();
    return a;
}

File SoundLibrary::bankDir (const String& bank) { return root().getChildFile (bank); }

bool SoundLibrary::isAudioFile (const File& f)
{
    static const StringArray ext { "wav", "aif", "aiff", "aifc", "flac", "mp3", "m4a", "aac", "ogg", "caf" };
    return ext.contains (f.getFileExtension().trimCharactersAtStart (".").toLowerCase());
}

Array<File> SoundLibrary::sounds (const String& bank)
{
    Array<File> out;
    for (auto& f : bankDir (bank).findChildFiles (File::findFiles | File::ignoreHiddenFiles, false))
        if (isAudioFile (f)) out.add (f);
    struct Cmp { static int compareElements (const File& a, const File& b) { return a.getFileName().compareNatural (b.getFileName()); } };
    Cmp c; out.sort (c);
    return out;
}

bool SoundLibrary::createBank (const String& name, String& error)
{
    const auto n = cleanName (name);
    if (n.isEmpty()) { error = "Type a name for the bank."; return false; }
    for (auto& b : banks()) if (b.equalsIgnoreCase (n)) { error = "There is already a bank called " + b + "."; return false; }
    if (! bankDir (n).createDirectory().wasOk()) { error = "Couldn't create the folder " + bankDir (n).getFullPathName(); return false; }
    return true;
}

bool SoundLibrary::renameBank (const String& oldName, const String& newName, String& error)
{
    const auto n = cleanName (newName);
    if (n.isEmpty()) { error = "Type a name for the bank."; return false; }
    if (n == oldName) return true;
    for (auto& b : banks()) if (b.equalsIgnoreCase (n) && ! b.equalsIgnoreCase (oldName)) { error = "There is already a bank called " + b + "."; return false; }
    if (! bankDir (oldName).moveFileTo (bankDir (n))) { error = "Couldn't rename the folder."; return false; }
    return true;
}

bool SoundLibrary::deleteBank (const String& name)
{
    auto d = bankDir (name);
    if (! d.isDirectory() || d.getParentDirectory() != root()) return false;
    return d.moveToTrash() || d.deleteRecursively();
}

Array<File> SoundLibrary::importFiles (const String& bank, const Array<File>& files, String& report)
{
    Array<File> done; int skipped = 0, failed = 0;
    auto dir = bankDir (bank);
    if (! dir.createDirectory().wasOk()) { report = "Couldn't open the bank folder."; return done; }
    for (auto& f : files)
    {
        if (! f.existsAsFile() || ! isAudioFile (f)) { ++skipped; continue; }
        auto dest = dir.getChildFile (f.getFileName());
        if (dest == f) { done.add (f); continue; }
        if (dest.exists()) dest = dest.getNonexistentSibling();
        if (f.copyFileTo (dest)) done.add (dest); else ++failed;
    }
    report = {};
    if (skipped > 0) report << String (skipped) << " file(s) were not audio files and were skipped. ";
    if (failed > 0)  report << String (failed) << " file(s) couldn't be copied.";
    return done;
}

bool SoundLibrary::removeSound (const File& f)
{
    if (! f.existsAsFile()) return false;
    return f.moveToTrash() || f.deleteFile();
}

String SoundLibrary::bankOf (const File& f)
{
    if (f.isAChildOf (root()) && f.getParentDirectory().getParentDirectory() == root()) return f.getParentDirectory().getFileName();
    return {};
}

// =====================================================================================
//  Processor
// =====================================================================================
StringArray SoundBankProcessor::rootChoices()
{
    static const char* n[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
    StringArray a;
    for (int m = 12; m <= 96; ++m) a.add (String (n[m % 12]) + String (m / 12 - 1));    // C0 .. C7
    return a;
}

StringArray SoundBankProcessor::lengthChoices() { return { "0.25 s", "0.5 s", "1 s", "1.5 s", "2 s", "3 s", "4 s" }; }
float SoundBankProcessor::lengthSecondsFor (int i) { static const float v[] = { 0.25f, 0.5f, 1.f, 1.5f, 2.f, 3.f, 4.f }; return v[jlimit (0, 6, i)]; }

namespace
{
    String timeText (float s)
    {
        if (s < 0.01f) return String (s * 1000.f, 1) + " ms";
        if (s < 0.1f)  return String (roundToInt (s * 1000.f)) + " ms";
        if (s < 1.0f)  return String (roundToInt (s * 1000.f)) + " ms";
        return String (s, 2) + " s";
    }
}

AudioProcessorValueTreeState::ParameterLayout SoundBankProcessor::createLayout (std::atomic<double>& lengthSeconds)
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def, std::function<String (float, int)> text)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                     NormalisableRange<float> (0.f, 100.f, 0.1f), def,
                     AudioParameterFloatAttributes().withStringFromValueFunction (text)));
    };
    auto pct = [] (float v, int) { return String (roundToInt (v)) + " %"; };

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "wave", 1 }, "Sub Waveform", StringArray { "Sine", "Triangle", "Saw", "Square" }, 0));
    knob ("sub",     "Sub",     0,  pct);
    knob ("attack",  "Attack",  8,  [] (float v, int) { return timeText (bb::knobAttack (v)); });
    knob ("decay",   "Decay",   62, [] (float v, int) { return timeText (bb::knobDecay (v)); });
    knob ("sustain", "Sustain", 30, pct);
    knob ("release", "Release", 30, [] (float v, int) { return timeText (bb::knobRelease (v)); });
    knob ("hold",    "Hold",    12, [] (float v, int) { return timeText (bb::knobHold (v)); });
    knob ("dist",    "Dist",    0,  pct);
    knob ("porta",   "Porta",   0,  [] (float v, int) { return v < 0.5f ? String ("Off") : timeText (bb::knobPorta (v)); });
    knob ("glide",   "Glide",   0,  [] (float v, int) { return String (bb::knobGlide (v), 1) + " st"; });
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Export Length", lengthChoices(), 3));

    auto real = [&] (const char* id, const char* name, float lo, float hi, float def, float skewMid, const String& unit, int dec)
    {
        NormalisableRange<float> r (lo, hi, dec == 0 ? 1.f : 0.1f);
        if (skewMid > 0) r.setSkewForCentre (skewMid);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                     AudioParameterFloatAttributes().withStringFromValueFunction ([unit, dec] (float v, int)
                     { return String (v, dec) + (unit.isEmpty() ? "" : " " + unit); })));
    };
    real ("depth",    "Depth",      0.f,   100.f,  100.f, 0.f,    "%",  0);
    real ("floor",    "Floor",      0.f,   100.f,  0.f,   0.f,    "%",  0);
    real ("curve",    "Curve",     -100.f, 100.f,  0.f,   0.f,    "",   0);
    real ("punch",    "Punch",      0.f,   100.f,  0.f,   0.f,    "%",  0);
    real ("lowcut",   "Low Cut",    20.f,  500.f,  20.f,  80.f,   "Hz", 0);
    real ("highcut",  "High Cut",   1000.f,20000.f,20000.f,5000.f,"Hz", 0);
    real ("filtenv",  "Filter Env", 0.f,   100.f,  0.f,   0.f,    "%",  0);
    real ("lowboost", "Low Boost", -12.f,  12.f,   0.f,   0.f,    "dB", 1);
    real ("presence", "Presence",  -12.f,  12.f,   0.f,   0.f,    "dB", 1);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "disttype", 1 }, "Dist Type", StringArray { "Soft", "Hard", "Fold" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "suboct", 1 }, "Sub Octave", StringArray { "0 Oct", "-1 Oct", "-2 Oct" }, 1));
    real ("outgain",  "Output",    -24.f,  12.f,   0.f,   0.f,    "dB", 1);
    real ("pan",      "Pan",       -100.f, 100.f,  0.f,   0.f,    "",   0);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "limiter", 1 }, "Limiter", false));

    // ----- sound / playback -----
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "envon", 1 },    "Envelope", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "oneshot", 1 },  "One-Shot", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "mono", 1 },     "Mono", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "keytrack", 1 }, "Key Track", true));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "root", 1 }, "Root Note", rootChoices(), 48));      // C4 = MIDI 60
    real ("tune",    "Tune",     -24.f,  24.f,  0.f, 0.f, "st",  0);
    real ("fine",    "Fine",     -100.f, 100.f, 0.f, 0.f, "ct",  0);
    real ("velsens", "Velocity",  0.f,   100.f, 0.f, 0.f, "%",   0);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "start", 1 }, "Start", NormalisableRange<float> (0.f, 100.f, 0.01f), 0.f,
                 AudioParameterFloatAttributes().withStringFromValueFunction ([&lengthSeconds] (float v, int)
                 { const double len = lengthSeconds.load(); return len > 0 ? String (v * 0.01 * len, 3) + " s" : String (v, 1) + " %"; })));
    return { p.begin(), p.end() };
}

SoundBankProcessor::SoundBankProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout (soundLenSec))
{
    formats.registerBasicFormats();
    SoundLibrary::ensureDefaults();
}

bool SoundBankProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == AudioChannelSet::stereo() || o == AudioChannelSet::mono();
}

bb::SbParams SoundBankProcessor::currentParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    bb::SbParams p;
    p.envOn = v ("envon") > 0.5f;   p.oneShot = v ("oneshot") > 0.5f;
    p.mono = v ("mono") > 0.5f;     p.keyTrack = v ("keytrack") > 0.5f;
    p.root = 12 + (int) v ("root");
    p.tune = v ("tune"); p.fine = v ("fine"); p.velSens = v ("velsens") / 100.f;
    p.startFrac = v ("start") / 100.f;
    p.wave    = (int) v ("wave");
    p.sub     = v ("sub") / 100.f;
    p.subOct  = (int) v ("suboct");
    p.attack  = bb::knobAttack (v ("attack"));
    p.hold    = bb::knobHold (v ("hold"));
    p.decay   = bb::knobDecay (v ("decay"));
    p.sustain = v ("sustain") / 100.f;
    p.release = bb::knobRelease (v ("release"));
    p.dist    = v ("dist") / 100.f;
    p.porta   = bb::knobPorta (v ("porta"));
    p.glide   = bb::knobGlide (v ("glide"));
    p.depth      = v ("depth") / 100.f;
    p.floorLevel = v ("floor") / 100.f;
    p.curve      = v ("curve") / 100.f;
    p.punch      = v ("punch") / 100.f;
    p.lowCutHz   = v ("lowcut");
    p.highCutHz  = v ("highcut");
    p.filterEnv  = v ("filtenv") / 100.f;
    p.lowBoostDb = v ("lowboost");
    p.presenceDb = v ("presence");
    p.distType   = (int) v ("disttype");
    p.outGainDb  = v ("outgain");
    p.pan        = v ("pan") / 100.f;
    p.limiter    = v ("limiter") > 0.5f;
    return p;
}

float SoundBankProcessor::currentLengthSeconds() const { return lengthSecondsFor ((int) apvts.getRawParameterValue ("length")->load()); }

void SoundBankProcessor::prepareToPlay (double sr, int)
{
    sampleRateHz = sr;
    engine.prepare (sr);
    engine.setSample (audioSample.get());
    engine.setParams (currentParams());
    setLatencySamples (0);
}

void SoundBankProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd;
    const int n = buffer.getNumSamples();
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    // pick up a sound that was just loaded (never blocks the audio thread)
    if (handoffReady.load())
    {
        const SpinLock::ScopedTryLockType tl (handoffLock);
        if (tl.isLocked() && handoffReady.exchange (false))
        {
            std::swap (handoff, audioSample);          // the old sound lands in 'handoff' and is freed on the message thread
            engine.setSample (audioSample.get());
        }
    }
    engine.setParams (currentParams());

    if (uiOn.exchange (false))  engine.noteOn (bb::SamplerEngine::previewId, (float) (12 + (int) apvts.getRawParameterValue ("root")->load()), 1.f);
    if (uiOff.exchange (false)) engine.noteOff (bb::SamplerEngine::previewId);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    int pos = 0;
    auto render = [&] (int upTo)
    {
        upTo = jlimit (pos, n, upTo);
        if (upTo > pos) { engine.process (L + pos, R != nullptr ? R + pos : nullptr, upTo - pos); pos = upTo; }
    };

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        render (meta.samplePosition);
        if (m.isNoteOn())            engine.noteOn (m.getNoteNumber(), (float) m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())      engine.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        else if (m.isPitchWheel())   engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f * 2.f);   // +/- 2 semitones
    }
    render (n);
    midi.clear();
}

// ---------------- sounds ----------------
bool SoundBankProcessor::loadSound (const File& f, bool resetStart, String& error)
{
    if (! f.existsAsFile()) { error = "That file isn't there any more."; return false; }
    std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr) { error = "Couldn't read that file. Use WAV, AIFF, FLAC, MP3 or M4A."; return false; }
    const int len = (int) jmin<int64> (r->lengthInSamples, (int64) (r->sampleRate * 60.0));       // up to one minute
    if (len < 16) { error = "That file is empty."; return false; }

    const int chans = jlimit (1, 2, (int) r->numChannels);
    AudioBuffer<float> buf (chans, len);
    if (! r->read (&buf, 0, len, 0, true, chans > 1)) { error = "Reading the file failed."; return false; }

    auto sd = std::make_shared<bb::SampleData>();
    sd->channels = chans; sd->sr = r->sampleRate; sd->length = len; sd->name = f.getFileNameWithoutExtension().toStdString();
    for (int c = 0; c < chans; ++c) sd->ch[c].assign (buf.getReadPointer (c), buf.getReadPointer (c) + len);

    {
        const SpinLock::ScopedLockType sl (handoffLock);
        handoff = sd;                                   // frees whatever was waiting here (message thread)
        handoffReady.store (true);
    }
    {
        const ScopedLock sl (uiLock);
        uiSample = sd;
    }
    soundLenSec.store ((double) len / sd->sr);
    apvts.state.setProperty (kSoundPath, f.getFullPathName(), nullptr);
    if (resetStart)
        if (auto* prm = apvts.getParameter ("start")) prm->setValueNotifyingHost (0.f);
    ++version;
    return true;
}

File SoundBankProcessor::getSoundFile() const
{
    const auto s = apvts.state.getProperty (kSoundPath).toString();
    return s.isEmpty() ? File() : File (s);
}

String SoundBankProcessor::getSoundName() const
{
    const ScopedLock sl (uiLock);
    return uiSample != nullptr ? String (uiSample->name) : String();
}

std::shared_ptr<const bb::SampleData> SoundBankProcessor::getUiSample() const
{
    const ScopedLock sl (uiLock);
    return uiSample;
}

float SoundBankProcessor::firstSoundFraction (const bb::SampleData& s, float thresholdDb)
{
    const float thr = std::pow (10.f, thresholdDb / 20.f);
    for (int i = 0; i < s.length; ++i)
        if (std::fabs (s.left()[i]) >= thr || std::fabs (s.right()[i]) >= thr)
        {
            const int back = (int) (s.sr * 0.001);                 // start 1 ms early so the attack isn't clipped
            return (float) std::max (0, i - back) / (float) s.length;
        }
    return 0.f;
}

// ---------------- state ----------------
void SoundBankProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void SoundBankProcessor::restoreSoundFromState()
{
    const auto path = apvts.state.getProperty (kSoundPath).toString();
    if (path.isEmpty()) return;
    const File f (path);
    if (! f.existsAsFile()) return;
    String err; loadSound (f, false, err);
}

void SoundBankProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        apvts.replaceState (ValueTree::fromXml (*xml));
        restoreSoundFromState();
    }
}

// ---------------- export ----------------
bool SoundBankProcessor::exportWav (const File& file, String& error)
{
    auto smp = getUiSample();
    if (smp == nullptr) { error = "Load a sound first (Sounds button)."; return false; }
    std::vector<float> l, r;
    bb::renderNote (smp.get(), currentParams(), currentLengthSeconds(), smp->sr, l, r);      // at the file's own sample rate
    if (l.size() < 16) { error = "Nothing to export."; return false; }

    file.deleteFile();
    std::unique_ptr<FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr) { error = "Couldn't write to " + file.getFullPathName(); return false; }
    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> writer (wav.createWriterFor (stream.get(), smp->sr, 2, 24, {}, 0));
    if (writer == nullptr) { error = "Couldn't create the WAV writer."; return false; }
    stream.release();

    AudioBuffer<float> buf (2, (int) l.size());
    buf.copyFrom (0, 0, l.data(), (int) l.size());
    buf.copyFrom (1, 0, r.data(), (int) r.size());
    if (! writer->writeFromAudioSampleBuffer (buf, 0, buf.getNumSamples())) { error = "Writing the file failed."; return false; }
    return true;
}

// ---------------- presets ----------------
const std::vector<SoundBankProcessor::FactoryPreset>& SoundBankProcessor::factoryPresets()
{
    static const std::vector<FactoryPreset> v = {
        { "Trap",    "Classic Trap",    0, 0, 8, 12, 62, 30, 30, 12, 0, 18, 3, 0, 0, 20000, 0, 0 },
        { "Trap",    "Hard Trap",       0, 0, 5, 25, 55, 28, 32, 30, 0, 32, 2, 0, 0, 20000, 0, 0 },
        { "Trap",    "Dark Trap",       0, 0, 12, 30, 72, 45, 28, 18, 0, 10, 6, 0, 0, 20000, 0, 0 },
        { "Trap",    "Atlanta Slap",    1, 0, 3, 15, 45, 15, 35, 22, 0, 45, 1, 0, 0, 20000, 0, 0 },
        { "Trap",    "Mumble Bounce",   0, 0, 6, 20, 58, 32, 40, 10, 15, 22, 3, 0, 0, 20000, 0, 0 },
        { "Drill",   "UK Drill Slide",  0, 0, 10, 22, 70, 45, 22, 25, 38, 10, 6, 0, 0, 20000, 0, 0 },
        { "Drill",   "Chicago Drill",   0, 0, 6, 15, 58, 35, 38, 20, 18, 15, 3, 0, 0, 20000, 0, 0 },
        { "Drill",   "Drill Grit",      2, 0, 8, 18, 60, 40, 30, 55, 30, 12, 3, 0, 0, 20000, 0, 0 },
        { "R&B",     "Smooth R&B",      0, 0, 22, 6, 72, 55, 12, 8, 6, 4, 4, 0, 0, 20000, 0, 0 },
        { "R&B",     "Neo Soul Warm",   1, 0, 28, 10, 70, 50, 14, 12, 8, 3, 4, 0, 0, 20000, 0, 0 },
        { "R&B",     "Late Night R&B",  0, 0, 24, 8, 76, 62, 10, 15, 14, 3, 5, 0, 0, 20000, 0, 0 },
        { "Soft",    "Soft Sub",        0, 0, 30, 0, 60, 48, 60, 0, 0, 0, 3, 0, 0, 20000, 0, 0 },
        { "Soft",    "Lo-fi Soft",      1, 0, 26, 6, 50, 35, 55, 14, 0, 6, 2, 0, 0, 20000, 0, 0 },
        { "Soft",    "Velvet Sub",      0, 0, 35, 5, 65, 55, 40, 3, 0, 2, 4, 0, 0, 20000, 0, 0 },
        { "Glide",   "Long Glide",      0, 0, 8, 10, 70, 50, 24, 12, 62, 22, 4, 0, 0, 20000, 0, 0 },
        { "Glide",   "Slide Lord",      0, 0, 6, 12, 66, 48, 20, 15, 48, 35, 4, 0, 0, 20000, 0, 0 },
        { "Glide",   "Dive Bomb",       0, 0, 4, 20, 62, 28, 40, 22, 0, 80, 3, 0, 0, 20000, 0, 0 },
        { "Glide",   "Gliding Sub",     0, 0, 18, 5, 78, 60, 30, 6, 75, 10, 5, 0, 0, 20000, 0, 0 },
        { "Hip-Hop", "Boom Bap",        0, 0, 3, 8, 40, 10, 45, 8, 0, 10, 1, 0, 0, 20000, 0, 0 },
        { "Hip-Hop", "Cloud Rap",       0, 0, 15, 20, 68, 52, 20, 5, 12, 8, 4, 0, 0, 20000, 0, 0 },
        { "Latin",   "Reggaeton Boom",  1, 0, 4, 10, 48, 22, 35, 18, 0, 30, 2, 0, 0, 20000, 0, 0 },
        { "Phonk",   "Phonk Crunch",    2, 0, 6, 22, 58, 40, 35, 70, 10, 20, 3, 0, 0, 20000, 0, 0 },
        { "Hyperpop", "Hyperpop Crunch", 3, 0, 3, 10, 40, 30, 30, 85, 0, 40, 2, 0, 0, 20000, 0, 0 },
        { "Shape",   "Tight 808",       0, 0, 2, 4, 32, 10, 12, 8, 0, 0, 2, 25, 0, 20000, 0, 0 },
        { "Shape",   "Boom Extender",   0, 0, 6, 20, 78, 70, 62, 10, 0, 0, 5, 0, 0, 20000, 3, 0 },
        { "Shape",   "Gate Chop",       0, 0, 0, 0, 22, 0, 8, 0, 0, 0, 2, 20, 0, 20000, 0, 0 },
        { "Shape",   "Pluck Filter",    2, 0, 2, 0, 40, 10, 20, 15, 0, 0, 2, 0, 80, 1800, 0, 0 },
        { "Shape",   "Sidechain Duck",  0, 0, 40, 0, 60, 100, 10, 0, 0, 0, 3, 0, 0, 20000, 0, 35 },
    };
    return v;
}

void SoundBankProcessor::setParam (const char* id, float real)
{
    if (auto* prm = apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (real));
}

void SoundBankProcessor::loadFactory (int i)
{
    const auto& v = factoryPresets();
    if (i < 0 || i >= (int) v.size()) return;
    const auto& f = v[(size_t) i];
    // start from defaults so nothing from the last sound lingers, but keep what belongs to the loaded sound / your setup
    static const StringArray keep { "root", "keytrack", "tune", "fine", "start", "velsens", "oneshot", "outgain", "pan", "limiter" };
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (prm))
            if (! keep.contains (rp->getParameterID())) rp->setValueNotifyingHost (rp->getDefaultValue());
    setParam ("envon", 1.f);
    setParam ("mono", f.porta > 0.5f ? 1.f : 0.f);
    setParam ("wave", (float) f.wave);   setParam ("sub", f.sub);       setParam ("attack", f.attack);
    setParam ("hold", f.hold);           setParam ("decay", f.decay);   setParam ("sustain", f.sustain);
    setParam ("release", f.release);     setParam ("dist", f.dist);     setParam ("porta", f.porta);
    setParam ("glide", f.glide);         setParam ("length", (float) f.length);
    setParam ("punch", f.punch);         setParam ("filtenv", f.filtEnv);   setParam ("highcut", f.highCut);
    setParam ("lowboost", f.lowBoost);   setParam ("floor", f.floorLvl);
}

File SoundBankProcessor::userPresetDir() const { return SoundLibrary::base().getChildFile ("Presets"); }

StringArray SoundBankProcessor::userPresetNames()
{
    StringArray names;
    auto files = userPresetDir().findChildFiles (File::findFiles, false, "*.xml");
    files.sort();
    for (auto& f : files) names.add (f.getFileNameWithoutExtension());
    return names;
}

bool SoundBankProcessor::loadUser (const String& name)
{
    if (auto xml = parseXML (userPresetDir().getChildFile (name + ".xml")))
    {
        apvts.replaceState (ValueTree::fromXml (*xml));
        restoreSoundFromState();
        return true;
    }
    return false;
}

bool SoundBankProcessor::saveUser (const String& name)
{
    const auto clean = File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userPresetDir();
    if (! dir.createDirectory().wasOk()) return false;
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (dir.getChildFile (clean + ".xml"));
    return false;
}

AudioProcessorEditor* SoundBankProcessor::createEditor() { return new SoundBankEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SoundBankProcessor(); }
