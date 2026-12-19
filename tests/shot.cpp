// Dev tool: screenshots of every tab and the Sounds panel (uses a throw-away library folder).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
static void writeWav (const juce::File& f, int seconds100)
{
    const double sr = 48000; const int n = (int) (sr * seconds100 / 100.0);
    juce::AudioBuffer<float> b (2, n);
    double ph = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr; const double fr = 42.0 + 90.0 * std::exp (-t * 22.0); ph += fr / sr;
        const float v = t < 0.12 ? 0.f : (float) (0.9 * std::sin (6.2831853 * ph) * std::exp (-(t - 0.12) * 2.6) + 0.15 * std::sin (6.2831853 * ph * 2.0) * std::exp (-(t - 0.12) * 9.0));
        b.setSample (0, i, v); b.setSample (1, i, v * 0.98f);
    }
    juce::WavAudioFormat wav; f.deleteFile();
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, n);
}
int main (int, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argv[1]);
    auto base = out.getChildFile ("lib"); base.deleteRecursively();
    SoundLibrary::setBaseForTesting (base);
    SoundBankProcessor proc; proc.setPlayConfigDetails (0, 2, 48000, 512); proc.prepareToPlay (48000, 512);
    auto tmp = out.getChildFile ("src"); tmp.createDirectory();
    juce::Array<juce::File> imp;
    for (auto* n : { "808 Boom Long", "808 Dark F", "808 Glide Slap", "Sub Drop" }) { auto f = tmp.getChildFile (juce::String (n) + ".wav"); writeWav (f, 140); imp.add (f); }
    juce::String rep; SoundLibrary::importFiles ("808s", imp, rep);
    SoundLibrary::createBank ("Vocal Chops", rep);
    juce::String err; proc.loadSound (SoundLibrary::sounds ("808s")[0], true, err);
    proc.loadFactory (0);

    SoundBankEditor ed (proc); ed.setSize (1480, 780);
    auto shot = [&] (const juce::String& name)
    {
        for (int k = 0; k < 6; ++k) ed.timerCallbackForTest();
        auto img = ed.createComponentSnapshot (ed.getLocalBounds());
        juce::PNGImageFormat png; juce::FileOutputStream fo (out.getChildFile (name)); fo.setPosition (0); fo.truncate(); png.writeImageToStream (img, fo);
    };
    auto feed = [&] (int blocks) { for (int i = 0; i < blocks; ++i) { juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; if (i == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0); proc.processBlock (b, m); } };
    proc.apvts.getParameter ("start")->setValueNotifyingHost (0.0f);
    feed (2); proc.apvts.getParameter ("start")->setValueNotifyingHost (0.0857f);   // marker just before the hit
    for (int t = 0; t < 5; ++t) { ed.showTabForTest (t); if (t == 2) proc.apvts.getParameter ("punch")->setValueNotifyingHost (0.5f); feed (6); shot ("tab" + juce::String (t) + ".png"); }
    ed.showTabForTest (0);
    ed.showSoundsForTest (true); shot ("sounds.png");
    ed.showSoundsForTest (false);
    proc.apvts.getParameter ("envon")->setValueNotifyingHost (0.f); shot ("envoff.png");
}
