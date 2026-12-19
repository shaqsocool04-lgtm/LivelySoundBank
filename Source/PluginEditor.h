#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui
{
    inline juce::Colour cyan()    { return juce::Colour (0xff22d3ff); }
    inline juce::Colour magenta() { return juce::Colour (0xffff2d95); }
    inline juce::Colour amber()   { return juce::Colour (0xffffb02e); }
    inline juce::Colour green()   { return juce::Colour (0xff3dff8b); }
    inline juce::Colour violet()  { return juce::Colour (0xffb065ff); }
    inline juce::Colour red()     { return juce::Colour (0xffff3b4a); }
}

class SbLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SbLookAndFeel();
    juce::Font ui (float height, bool bold = true) const;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui (13.f * scale); }
    juce::Font getPopupMenuFont() override { return ui (15.f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    float scale = 1.f;
    juce::String fontName;
};

class GlowButton : public juce::Button
{
public:
    GlowButton (const juce::String& t, SbLookAndFeel& l, juce::Colour c) : juce::Button (t), laf (l), col (c) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
    SbLookAndFeel& laf;
    juce::Colour col;
    float fontScale = 1.f;
};

// red PlayBack button: holds the root note while pressed
class PlayButton : public juce::Component
{
public:
    PlayButton (SoundBankProcessor& p, SbLookAndFeel& l) : proc (p), laf (l) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true;  proc.uiNoteOn();  repaint(); }
    void mouseUp   (const juce::MouseEvent&) override { down = false; proc.uiNoteOff(); repaint(); }
private:
    SoundBankProcessor& proc; SbLookAndFeel& laf; bool down = false;
};

// 2x2 tiles choosing the waveform of the optional sub layer
class WaveSelector : public juce::Component
{
public:
    WaveSelector (juce::AudioProcessorValueTreeState& s, SbLookAndFeel& l) : apvts (s), laf (l) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> tile (int i) const;
    juce::AudioProcessorValueTreeState& apvts; SbLookAndFeel& laf;
};

class EnvelopeView : public juce::Component
{
public:
    EnvelopeView (SoundBankProcessor& p, SbLookAndFeel& l) : proc (p), laf (l) {}
    void paint (juce::Graphics&) override;
    bool refreshIfChanged();
private:
    SoundBankProcessor& proc; SbLookAndFeel& laf; float lastSig = -1.f;
};

// scrolling output level with a mark for every note and shading while keys are held
class LevelView : public juce::Component
{
public:
    LevelView (SoundBankProcessor& p, SbLookAndFeel& l) : proc (p), laf (l) {}
    void paint (juce::Graphics&) override;
    void tick();
private:
    static constexpr int N = 180;
    float level[N] {}; bool held[N] {}; uint32_t notes[N] {};
    int pos = 0;
    SoundBankProcessor& proc; SbLookAndFeel& laf;
};

class ToneView : public juce::Component
{
public:
    ToneView (SoundBankProcessor& p, SbLookAndFeel& l) : proc (p), laf (l) {}
    void paint (juce::Graphics&) override;
private:
    SoundBankProcessor& proc; SbLookAndFeel& laf;
};

// waveform of the loaded sound with a draggable start marker
class StartView : public juce::Component
{
public:
    StartView (SoundBankProcessor& p, SbLookAndFeel& l);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void tick();
    GlowButton autoBtn;
private:
    juce::Rectangle<float> waveArea() const;
    void setFromMouse (const juce::MouseEvent&);
    void setStart (float frac);
    void rebuildPeaks (int width);
    SoundBankProcessor& proc; SbLookAndFeel& laf;
    std::shared_ptr<const bb::SampleData> cached;
    std::vector<float> pkMin, pkMax;
    int pkWidth = 0, pkVersion = -1;
    float lastStart = -1.f, lastPlay = -2.f;
    bool dragging = false;
};

// the library browser: bank sub-tabs across the top, the sounds of the chosen bank underneath
class SoundsPanel : public juce::Component, private juce::ListBoxModel
{
public:
    SoundsPanel (SoundBankProcessor& p, SbLookAndFeel& l);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    void startImport();
    void importDropped (const juce::Array<juce::File>&);
    juce::String currentBank() const { return bankIdx >= 0 && bankIdx < banks.size() ? banks[bankIdx] : juce::String(); }
    void selectBank (const juce::String& name);
    std::function<void()> onClose, onLoaded;

    // used by the tests
    int numSounds() const { return files.size(); }
    void clickSound (int row) { selectedRowsChanged (row); }

private:
    int getNumRows() override { return files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int lastRow) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void layoutChips();
    void loadRow (int row);
    void promptName (const juce::String& title, const juce::String& message, const juce::String& initial, std::function<void (juce::String)> done);
    void confirm (const juce::String& title, const juce::String& message, const juce::String& okText, std::function<void()> done);
    void message (const juce::String& title, const juce::String& text);

    SoundBankProcessor& proc; SbLookAndFeel& laf;
    juce::StringArray banks; int bankIdx = -1;
    juce::Array<juce::File> files; juce::StringArray infos;
    std::vector<juce::Rectangle<int>> chipRects;
    juce::ListBox list;
    GlowButton createBtn, renameBtn, deleteBtn, importBtn, removeBtn, showBtn, closeBtn;
    std::unique_ptr<juce::FileChooser> chooser;
    bool suppress = false;
    int chipsBottom = 0;
};

class SoundBankEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit SoundBankEditor (SoundBankProcessor&);
    ~SoundBankEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    void showTabForTest (int i) { showTab (i); }
    void showSoundsForTest (bool b) { showSounds (b); }
    void timerCallbackForTest() { timerCallback(); }
    SoundsPanel& soundsPanelForTest() { return sounds; }

private:
    void timerCallback() override;
    void showTab (int index);
    void showSounds (bool show);
    void rebuildPresetMenu();
    void promptSave();
    void doExport();
    void drawLogo (juce::Graphics&, juce::Rectangle<float>);
    float s() const { return (float) getWidth() / 1480.f; }
    juce::Rectangle<int> R (float x, float y, float w, float h) const
    { const auto k = s(); return { juce::roundToInt (x * k), juce::roundToInt (y * k), juce::roundToInt (w * k), juce::roundToInt (h * k) }; }

    SoundBankProcessor& proc;
    SbLookAndFeel laf;

    static constexpr int numKnobs = 9;
    juce::Slider knobs[numKnobs];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> knobAtt[numKnobs];

    PlayButton play;
    WaveSelector wave;
    EnvelopeView env;
    LevelView level;
    ToneView toneView;
    StartView startView;
    SoundsPanel sounds;

    GlowButton save, soundsBtn, importBtn, exportBtn, envBtn, keyBtn, oneBtn, monoBtn, limiterBtn;
    GlowButton tabBtn[5];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> envAtt, keyAtt, oneAtt, monoAtt, limAtt;
    juce::ComboBox preset, rootBox, lengthBox, distType, subOct;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rootAtt, lengthAtt, distAtt, subAtt;

    int tab = 0;
    static constexpr int maxExtra = 5;
    juce::Slider xKnobs[maxExtra];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> xAtt[maxExtra];
    int numExtra = 0;
    struct ExtraDef { const char* id; const char* label; };
    std::vector<ExtraDef> extraDefs;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::StringArray userNames;
    int lastVersion = -1; float pulse = 0.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoundBankEditor)
};
