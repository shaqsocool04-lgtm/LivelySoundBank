#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "DSP/Sampler.h"

// The sound library on disk: one folder per bank (category), raw copies of the imported files inside.
class SoundLibrary
{
public:
    static juce::File base();                         // .../LivelySoundBank
    static juce::File root();                         // .../LivelySoundBank/Sounds
    static void setBaseForTesting (const juce::File&);
    static void ensureDefaults();                     // creates the starter banks the first time only
    static juce::StringArray banks();
    static juce::File bankDir (const juce::String& bank);
    static juce::Array<juce::File> sounds (const juce::String& bank);
    static bool isAudioFile (const juce::File&);
    static juce::String cleanName (const juce::String&);
    static bool createBank (const juce::String& name, juce::String& error);
    static bool renameBank (const juce::String& oldName, const juce::String& newName, juce::String& error);
    static bool deleteBank (const juce::String& name);
    static juce::Array<juce::File> importFiles (const juce::String& bank, const juce::Array<juce::File>& files, juce::String& report);
    static bool removeSound (const juce::File&);
    static juce::String bankOf (const juce::File&);   // "" when the file is not inside the library
};

class SoundBankProcessor : public juce::AudioProcessor
{
public:
    SoundBankProcessor();
    ~SoundBankProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Lively Sound Bank"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    std::atomic<double> soundLenSec { 0.0 };           // (declared before apvts: the Start parameter's text uses it)
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout (std::atomic<double>& lengthSeconds);

    bb::SbParams currentParams() const;
    float currentLengthSeconds() const;               // gate length used for Export

    // ----- sounds -----
    bool loadSound (const juce::File&, bool resetStart, juce::String& error);
    juce::File getSoundFile() const;
    juce::String getSoundName() const;                // "" when nothing is loaded
    std::shared_ptr<const bb::SampleData> getUiSample() const;
    int soundVersion() const { return version.load(); }
    static float firstSoundFraction (const bb::SampleData&, float thresholdDb = -48.f);
    juce::AudioFormatManager& formatManager() { return formats; }

    // PlayBack button: plays the loaded sound at its root pitch (like pressing the root key)
    void uiNoteOn()  { uiOn = true; }
    void uiNoteOff() { uiOff = true; }

    float outputLevelDb() const { return engine.getOutputLevelDb(); }
    float playFraction() const { return engine.getPlayFraction(); }
    int   heldNotes() const { return engine.getHeldCount(); }
    uint32_t noteCount() const { return engine.getNoteCount(); }

    bool exportWav (const juce::File& file, juce::String& error);

    struct FactoryPreset
    {
        const char* genre; const char* name;
        int wave; float sub, attack, hold, decay, sustain, release, dist, porta, glide;
        int length;
        float punch, filtEnv, highCut, lowBoost, floorLvl;
    };
    static const std::vector<FactoryPreset>& factoryPresets();
    void loadFactory (int index);
    juce::StringArray userPresetNames();
    bool loadUser (const juce::String& name);
    bool saveUser (const juce::String& name);
    juce::File userPresetDir() const;

    static juce::StringArray rootChoices();
    static juce::StringArray lengthChoices();
    static float lengthSecondsFor (int index);

private:
    void setParam (const char* id, float realValue);
    void restoreSoundFromState();

    bb::SamplerEngine engine;
    juce::AudioFormatManager formats;
    double sampleRateHz = 44100;

    // hand-over of a newly loaded sound to the audio thread (no locks held while audio runs)
    juce::SpinLock handoffLock;
    std::shared_ptr<const bb::SampleData> handoff, audioSample;
    std::atomic<bool> handoffReady { false };
    mutable juce::CriticalSection uiLock;
    std::shared_ptr<const bb::SampleData> uiSample;
    std::atomic<int> version { 0 };

    std::atomic<bool> uiOn { false }, uiOff { false };
    float bendSemis = 0.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundBankProcessor)
};
