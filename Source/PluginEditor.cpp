#include "PluginEditor.h"
#include <complex>

using namespace juce;

namespace
{
    const Colour bgTop (0xff090a12), bgBottom (0xff1a0f2b);
    const Colour panelCol (0xff0d0f18), edge (0xff2a2d46), textDim (0xffb4b9d6);

    void glowStroke (Graphics& g, const Path& p, Colour c, float w)
    {
        g.setColour (c.withAlpha (0.08f)); g.strokePath (p, PathStrokeType (w * 4.5f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c.withAlpha (0.18f)); g.strokePath (p, PathStrokeType (w * 2.4f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (c);                   g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
    }

    void panel (Graphics& g, Rectangle<float> r, float k, float radius = 12.f)
    {
        g.setGradientFill (ColourGradient (Colour (0xff0d0f1a), 0.f, r.getY(), Colour (0xff090a11), 0.f, r.getBottom(), false));
        g.fillRoundedRectangle (r.reduced (1.f), radius * k);
        g.setColour (edge); g.drawRoundedRectangle (r.reduced (1.f), radius * k, 1.5f);
    }

    const char* kAudioWildcard = "*.wav;*.aif;*.aiff;*.aifc;*.flac;*.mp3;*.m4a;*.aac;*.ogg;*.caf";
}

// ===================== look and feel =====================
SbLookAndFeel::SbLookAndFeel()
{
    auto names = Font::findAllTypefaceNames();
    fontName = Font::getDefaultSansSerifFontName();
    for (auto* f : { "Futura", "Avenir Next", "Helvetica Neue", "Montserrat" })
        if (names.contains (f)) { fontName = f; break; }
    setColour (PopupMenu::backgroundColourId, Colour (0xff0d0f18));
    setColour (PopupMenu::textColourId, Colours::white);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::magenta());
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, Colours::white);
    setColour (AlertWindow::backgroundColourId, Colour (0xff12131f));
    setColour (AlertWindow::textColourId, Colours::white);
    setColour (AlertWindow::outlineColourId, ui::magenta());
    setColour (TextButton::buttonColourId, Colour (0xff2a2d46));
    setColour (TextEditor::backgroundColourId, Colours::black);
    setColour (TextEditor::textColourId, Colours::white);
    setColour (TextEditor::outlineColourId, Colour (0xff2a2d46));
    setColour (ScrollBar::thumbColourId, ui::cyan().withAlpha (0.55f));
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
}

Font SbLookAndFeel::ui (float h, bool bold) const { return Font (FontOptions (fontName, h, bold ? Font::bold : Font::plain)); }

void SbLookAndFeel::positionComboBoxText (ComboBox& c, Label& l)
{
    l.setBounds (6, 1, c.getWidth() - 26, c.getHeight() - 2);
    l.setJustificationType (Justification::centredLeft);
    l.setFont (getComboBoxFont (c));
}

void SbLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& cb)
{
    auto b = Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (1.f);
    const auto c = cb.findColour (ComboBox::outlineColourId);
    g.setColour (Colour (0xff0d0f18)); g.fillRoundedRectangle (b, 6.f * scale);
    g.setColour (c.withAlpha (0.18f)); g.drawRoundedRectangle (b.expanded (1.f), 6.f * scale, 3.f);
    g.setColour (c); g.drawRoundedRectangle (b, 6.f * scale, 1.4f);
    Path t; const float cx = (float) w - 14.f * scale, cy = (float) h * 0.5f, r = 4.f * scale;
    t.addTriangle (cx - r, cy - r * 0.5f, cx + r, cy - r * 0.5f, cx, cy + r * 0.7f);
    g.setColour (c); g.fillPath (t);
}

void SbLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto col = s.findColour (Slider::rotarySliderFillColourId);
    const float d = (float) jmin (w, h), r = d * 0.5f - 6.f * scale;
    const Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);
    const float ang = start + pos * (end - start);
    const float th = jmax (4.f, 6.f * scale);

    Path track; track.addCentredArc (c.x, c.y, r, r, 0.f, start, end, true);
    g.setColour (Colour (0xff262a44)); g.strokePath (track, PathStrokeType (th, PathStrokeType::curved, PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, r, r, 0.f, start, ang, true);
    glowStroke (g, val, col, th * 0.9f);

    const float hub = r - th * 1.3f;
    g.setGradientFill (ColourGradient (Colour (0xff1c2036), c.x, c.y - hub, Colour (0xff0a0b14), c.x, c.y + hub, false));
    g.fillEllipse (c.x - hub, c.y - hub, hub * 2, hub * 2);
    g.setColour (col.withAlpha (0.5f)); g.drawEllipse (c.x - hub, c.y - hub, hub * 2, hub * 2, 1.2f);

    const float pl = hub * 0.82f;
    Path ptr; ptr.startNewSubPath (c.x + std::sin (ang) * hub * 0.35f, c.y - std::cos (ang) * hub * 0.35f);
    ptr.lineTo (c.x + std::sin (ang) * pl, c.y - std::cos (ang) * pl);
    g.setColour (Colours::white); g.strokePath (ptr, PathStrokeType (2.6f * scale, PathStrokeType::curved, PathStrokeType::rounded));
}

// ===================== buttons =====================
void GlowButton::paintButton (Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (1.5f);
    const bool on = getToggleState();
    const float k = laf.scale;
    g.setColour (on ? col.withAlpha (down ? 0.45f : 0.30f) : Colour (over ? 0xff1a1d2e : 0xff0d0f18));
    g.fillRoundedRectangle (b, 7.f * k);
    if (on) { g.setColour (col.withAlpha (0.18f)); g.drawRoundedRectangle (b.expanded (1.5f), 7.f * k, 4.f); }
    g.setColour (on ? col : col.withAlpha (over ? 0.85f : 0.5f)); g.drawRoundedRectangle (b, 7.f * k, 1.5f);
    g.setColour (on ? Colours::white : Colour (0xffd0d4ee));
    g.setFont (laf.ui (jmin (b.getHeight() * 0.42f, 14.f * k) * fontScale));
    g.drawText (getButtonText(), getLocalBounds(), Justification::centred);
}

void PlayButton::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (3.f);
    const float k = laf.scale;
    g.setColour (ui::red().withAlpha (down ? 0.35f : 0.2f)); g.drawRoundedRectangle (b.expanded (2.f), 12.f * k, 6.f);
    g.setGradientFill (ColourGradient (ui::red().brighter (down ? 0.5f : 0.1f), 0.f, b.getY(), ui::red().darker (0.7f), 0.f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 12.f * k);
    g.setColour (ui::red().brighter (0.4f)); g.drawRoundedRectangle (b, 12.f * k, 1.8f);
    g.setColour (Colours::white);
    const float cy = b.getCentreY(), ts = b.getHeight() * 0.2f, tx = b.getX() + b.getWidth() * 0.2f;
    Path tri; tri.addTriangle (tx, cy - ts, tx, cy + ts, tx + ts * 1.5f, cy);
    g.fillPath (tri);
    g.setFont (laf.ui (b.getHeight() * 0.34f));
    g.drawText ("PLAYBACK", b.withTrimmedLeft (b.getWidth() * 0.3f).toNearestInt(), Justification::centredLeft);
}

// ===================== waveform tiles =====================
Rectangle<float> WaveSelector::tile (int i) const
{
    const float k = laf.scale;
    auto a = getLocalBounds().toFloat().reduced (12.f * k).withTrimmedTop (22.f * k);
    const float gap = 8.f * k, w = (a.getWidth() - gap) * 0.5f, h = (a.getHeight() - gap) * 0.5f;
    return { a.getX() + (float) (i % 2) * (w + gap), a.getY() + (float) (i / 2) * (h + gap), w, h };
}

void WaveSelector::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 4; ++i)
        if (tile (i).contains (e.position))
        {
            if (auto* p = apvts.getParameter ("wave"))
            { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); }
            repaint(); return;
        }
}

void WaveSelector::paint (Graphics& g)
{
    const float k = laf.scale;
    panel (g, getLocalBounds().toFloat(), k);
    g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
    g.drawText ("SUB LAYER WAVEFORM", Rectangle<float> (14.f * k, 8.f * k, 240.f * k, 16.f * k).toNearestInt(), Justification::centredLeft);
    static const char* names[4] = { "SINE", "TRIANGLE", "SAW", "SQUARE" };
    const int sel = (int) std::lround (apvts.getRawParameterValue ("wave")->load());
    for (int i = 0; i < 4; ++i)
    {
        const auto t = tile (i);
        const bool on = i == sel;
        g.setColour (on ? ui::cyan().withAlpha (0.16f) : Colour (0xff12141f)); g.fillRoundedRectangle (t, 8.f * k);
        g.setColour (on ? ui::cyan() : edge); g.drawRoundedRectangle (t, 8.f * k, on ? 1.8f : 1.2f);
        auto ic = t.reduced (t.getWidth() * 0.16f, 0).withTrimmedBottom (t.getHeight() * 0.3f).withTrimmedTop (t.getHeight() * 0.12f);
        Path p;
        const float x0 = ic.getX(), x1 = ic.getRight(), y0 = ic.getY(), y1 = ic.getBottom(), mid = ic.getCentreY(), w = ic.getWidth();
        switch (i)
        {
            case 0: p.startNewSubPath (x0, mid);
                    for (int q = 1; q <= 40; ++q) { const float u = (float) q / 40.f; p.lineTo (x0 + u * w, mid - std::sin (u * 6.2831853f) * ic.getHeight() * 0.42f); }
                    break;
            case 1: p.startNewSubPath (x0, mid); p.lineTo (x0 + w * 0.25f, y0); p.lineTo (x0 + w * 0.75f, y1); p.lineTo (x1, mid); break;
            case 2: p.startNewSubPath (x0, y1); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y0); p.lineTo (x1, y1); break;
            case 3: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break;
        }
        if (on) glowStroke (g, p, ui::cyan(), 1.8f * k);
        else { g.setColour (Colour (0xff8a90b4)); g.strokePath (p, PathStrokeType (1.6f * k, PathStrokeType::curved, PathStrokeType::rounded)); }
        g.setColour (on ? Colours::white : textDim); g.setFont (laf.ui (10.5f * k));
        g.drawText (names[i], t.withTrimmedTop (t.getHeight() * 0.72f).toNearestInt(), Justification::centred);
    }
}

// ===================== envelope =====================
bool EnvelopeView::refreshIfChanged()
{
    const auto p = proc.currentParams();
    const float sig = p.attack * 7.f + p.hold * 11.f + p.decay * 13.f + p.sustain * 17.f + p.release * 19.f + p.glide * 0.37f + 0.01f * (float) p.wave
                    + p.depth * 23.f + p.floorLevel * 29.f + p.curve * 31.f + p.punch * 37.f + (p.envOn ? 3.3f : 0.f);
    if (std::fabs (sig - lastSig) < 1e-6f) return false;
    lastSig = sig; repaint(); return true;
}

void EnvelopeView::paint (Graphics& g)
{
    const float k = laf.scale;
    const auto b = getLocalBounds().toFloat();
    panel (g, b, k);
    const auto area = b.reduced (b.getWidth() * 0.035f, b.getHeight() * 0.1f);
    g.setColour (Colour (0xff1a1d2e));
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) i / 4.f), area.getX(), area.getRight());
    for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 8.f), area.getY(), area.getBottom());

    const auto p = proc.currentParams();
    g.setFont (laf.ui (11.f * k));
    if (! p.envOn)
    {
        Path flat; const float y = area.getY() + area.getHeight() * 0.18f;
        flat.startNewSubPath (area.getX(), y); flat.lineTo (area.getRight(), y);
        g.setColour (textDim.withAlpha (0.45f)); g.strokePath (flat, PathStrokeType (2.f * k));
        g.setColour (Colours::white.withAlpha (0.9f)); g.setFont (laf.ui (22.f * k));
        g.drawText ("ENVELOPE OFF", area.withTrimmedTop (area.getHeight() * 0.3f).withHeight (36.f * k).toNearestInt(), Justification::centred);
        g.setColour (textDim); g.setFont (laf.ui (13.f * k, false));
        g.drawText ("the sound plays exactly as it was recorded", area.withTrimmedTop (area.getHeight() * 0.3f + 34.f * k).withHeight (24.f * k).toNearestInt(), Justification::centred);
        return;
    }

    std::vector<float> amp, pitch; float total = 0.f;
    const int N = 400;
    bb::envelopeCurve (p, N, amp, pitch, total);
    float ymax = 1.f; for (float a : amp) ymax = std::max (ymax, a);
    auto xAt = [&] (int q) { return area.getX() + area.getWidth() * (float) q / (float) (N - 1); };
    auto yAt = [&] (float v) { return area.getBottom() - (v / ymax) * area.getHeight(); };
    if (ymax > 1.01f)
    {
        g.setColour (Colour (0xff3b3f63)); g.drawHorizontalLine ((int) yAt (1.f), area.getX(), area.getRight());
        g.setColour (textDim); g.drawText ("0 dB", Rectangle<float> (area.getX() + 4, yAt (1.f) - 16, 60, 14).toNearestInt(), Justification::left);
    }
    Path line, fill;
    for (int q = 0; q < N; ++q)
    {
        const float x = xAt (q), y = yAt (amp[(size_t) q]);
        if (q == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, area.getBottom()); fill.lineTo (x, y); }
        else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (xAt (N - 1), area.getBottom()); fill.closeSubPath();
    g.setGradientFill (ColourGradient (ui::cyan().withAlpha (0.38f), 0.f, area.getY(), ui::cyan().withAlpha (0.02f), 0.f, area.getBottom(), false));
    g.fillPath (fill);
    if (p.glide > 0.05f)
    {
        Path pl; const float h = jlimit (0.15f, 1.f, p.glide / 24.f);
        for (int q = 0; q < N; ++q)
        {
            const float x = xAt (q), y = area.getBottom() - pitch[(size_t) q] * h * area.getHeight();
            if (q == 0) pl.startNewSubPath (x, y); else pl.lineTo (x, y);
        }
        Path dashed; const float dl[] = { 6.f * k, 5.f * k };
        PathStrokeType (2.f).createDashedStroke (dashed, pl, dl, 2);
        g.setColour (ui::amber()); g.fillPath (dashed);
    }
    glowStroke (g, line, ui::cyan(), 2.2f * k);
    g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
    g.drawText (String (total, 2) + " s", b.withTrimmedRight (12.f * k).withTrimmedBottom (6.f * k).toNearestInt(), Justification::bottomRight);
    g.drawText ("volume" + String (p.glide > 0.05f ? "  /  pitch (dashed)" : ""), b.withTrimmedLeft (12.f * k).withTrimmedBottom (6.f * k).toNearestInt(), Justification::bottomLeft);
}

// ===================== level history =====================
void LevelView::tick()
{
    level[pos] = proc.outputLevelDb(); held[pos] = proc.heldNotes() > 0; notes[pos] = proc.noteCount();
    pos = (pos + 1) % N;
    repaint();
}

void LevelView::paint (Graphics& g)
{
    const float k = laf.scale;
    const auto b = getLocalBounds().toFloat();
    panel (g, b, k);
    const auto area = b.reduced (b.getWidth() * 0.035f, b.getHeight() * 0.1f);
    auto yAt = [&] (float db) { return area.getBottom() - jlimit (0.f, 1.f, (db + 60.f) / 60.f) * area.getHeight(); };
    g.setColour (Colour (0xff1a1d2e));
    for (int i = 1; i < 6; ++i) g.drawHorizontalLine ((int) (area.getY() + area.getHeight() * (float) i / 6.f), area.getX(), area.getRight());
    g.setColour (textDim); g.setFont (laf.ui (10.5f * k, false));
    for (int db = -60; db <= 0; db += 20)
        g.drawText (String (db), Rectangle<float> (area.getX() - 2, yAt ((float) db) - 7, 40, 14).toNearestInt(), Justification::left);

    const float cw = area.getWidth() / (float) (N - 1);
    Path line, fill; fill.startNewSubPath (area.getX(), area.getBottom());
    for (int q = 0; q < N; ++q)
    {
        const int i = (pos + q) % N;
        const float x = area.getX() + cw * (float) q;
        if (held[i]) { g.setColour (ui::magenta().withAlpha (0.14f)); g.fillRect (x, area.getY(), cw + 1.f, area.getHeight()); }
        if (q > 0 && notes[i] != notes[(i + N - 1) % N]) { g.setColour (ui::amber()); g.fillRect (x, area.getY(), 2.f * k, area.getHeight()); }
        const float y = yAt (level[i] > -119.f ? level[i] : -60.f);
        if (q == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (area.getRight(), area.getBottom()); fill.closeSubPath();
    g.setGradientFill (ColourGradient (ui::green().withAlpha (0.3f), 0.f, area.getY(), ui::green().withAlpha (0.02f), 0.f, area.getBottom(), false));
    g.fillPath (fill);
    glowStroke (g, line, ui::green(), 1.8f * k);
    g.setColour (textDim); g.setFont (laf.ui (11.f * k, false));
    g.drawText ("output level      amber = note played      pink = key held", b.withTrimmedLeft (14.f * k).withTrimmedBottom (6.f * k).toNearestInt(), Justification::bottomLeft);
}

// ===================== tone response =====================
void ToneView::paint (Graphics& g)
{
    const float k = laf.scale;
    const auto b = getLocalBounds().toFloat();
    panel (g, b, k);
    const auto area = b.reduced (b.getWidth() * 0.035f, b.getHeight() * 0.1f);
    const auto p = proc.currentParams();
    const double sr = 48000.0;
    bb::Biquad hp, ls, ps, lp;
    hp.setHighpass (sr, p.lowCutHz); ls.setLowShelf (sr, 70.0, p.lowBoostDb);
    ps.setHighShelf (sr, 3500.0, p.presenceDb); lp.setLowpass (sr, p.highCutHz);
    auto mag = [&] (const bb::Biquad& q, double f)
    {
        const double w = 2.0 * bb::kPi * f / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2 * w);
        return std::abs ((double) q.b0 + (double) q.b1 * z1 + (double) q.b2 * z2) / std::abs (1.0 + (double) q.a1 * z1 + (double) q.a2 * z2);
    };
    auto xAt = [&] (double f) { return area.getX() + area.getWidth() * (float) (std::log10 (f / 20.0) / 3.0); };
    auto yAt = [&] (double db) { return area.getCentreY() - (float) jlimit (-30.0, 30.0, db) / 30.f * area.getHeight() * 0.5f; };
    g.setColour (Colour (0xff1a1d2e));
    for (double f : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xAt (f), area.getY(), area.getBottom());
    for (int db = -24; db <= 24; db += 12) g.drawHorizontalLine ((int) yAt (db), area.getX(), area.getRight());
    g.setColour (textDim); g.setFont (laf.ui (10.5f * k, false));
    for (double f : { 100.0, 1000.0, 10000.0 })
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f), Rectangle<float> (xAt (f) + 3, area.getBottom() - 16, 40, 14).toNearestInt(), Justification::left);
    g.drawText ("0 dB", Rectangle<float> (area.getX() + 3, yAt (0) - 15, 50, 14).toNearestInt(), Justification::left);

    Path line;
    for (int q = 0; q <= 300; ++q)
    {
        const double f = 20.0 * std::pow (1000.0, (double) q / 300.0);
        const double db = 20.0 * std::log10 (std::max (1e-6, mag (hp, f) * mag (ls, f) * mag (ps, f) * mag (lp, f)));
        if (q == 0) line.startNewSubPath (xAt (f), yAt (db)); else line.lineTo (xAt (f), yAt (db));
    }
    glowStroke (g, line, ui::violet(), 2.2f * k);
    if (p.filterEnv > 0.01f)
    {
        g.setColour (ui::amber()); g.setFont (laf.ui (11.5f * k));
        g.drawText ("High Cut opens with each note", b.withTrimmedRight (12.f * k).withTrimmedBottom (6.f * k).toNearestInt(), Justification::bottomRight);
    }
}

// ===================== start point strip =====================
StartView::StartView (SoundBankProcessor& p, SbLookAndFeel& l) : autoBtn ("AUTO", l, ui::amber()), proc (p), laf (l)
{
    autoBtn.fontScale = 0.9f;
    autoBtn.onClick = [this]
    {
        if (auto s = proc.getUiSample()) setStart (SoundBankProcessor::firstSoundFraction (*s));
    };
    addAndMakeVisible (autoBtn);
}

void StartView::resized()
{
    const float k = laf.scale;
    autoBtn.setBounds (Rectangle<int> (getWidth() - roundToInt (74.f * k), roundToInt (6.f * k), roundToInt (62.f * k), roundToInt (22.f * k)));
}

Rectangle<float> StartView::waveArea() const
{
    const float k = laf.scale;
    return getLocalBounds().toFloat().reduced (14.f * k, 0.f).withTrimmedTop (36.f * k).withTrimmedBottom (10.f * k);
}

void StartView::setStart (float frac)
{
    if (auto* prm = proc.apvts.getParameter ("start"))
    { prm->beginChangeGesture(); prm->setValueNotifyingHost (jlimit (0.f, 1.f, frac)); prm->endChangeGesture(); }
    repaint();
}

void StartView::setFromMouse (const MouseEvent& e)
{
    const auto wa = waveArea();
    if (wa.getWidth() < 2.f) return;
    const float frac = jlimit (0.f, 1.f, (e.position.x - wa.getX()) / wa.getWidth());
    if (auto* prm = proc.apvts.getParameter ("start")) prm->setValueNotifyingHost (frac);
    repaint();
}

void StartView::mouseDown (const MouseEvent& e)
{
    if (cached == nullptr) return;
    dragging = true;
    if (auto* prm = proc.apvts.getParameter ("start")) prm->beginChangeGesture();
    setFromMouse (e);
}
void StartView::mouseDrag (const MouseEvent& e) { if (dragging) setFromMouse (e); }
void StartView::mouseUp (const MouseEvent&)
{
    if (dragging) { if (auto* prm = proc.apvts.getParameter ("start")) prm->endChangeGesture(); }
    dragging = false;
}
void StartView::mouseDoubleClick (const MouseEvent&) { if (cached != nullptr) setStart (0.f); }

void StartView::tick()
{
    const float st = proc.apvts.getRawParameterValue ("start")->load(), pl = proc.playFraction();
    if (st != lastStart || std::fabs (pl - lastPlay) > 1e-5f || pkVersion != proc.soundVersion())
    { lastStart = st; lastPlay = pl; repaint(); }
}

void StartView::rebuildPeaks (int width)
{
    pkWidth = width; pkVersion = proc.soundVersion();
    cached = proc.getUiSample();
    pkMin.assign ((size_t) jmax (1, width), 0.f); pkMax = pkMin;
    if (cached == nullptr) return;
    const auto& s = *cached;
    float norm = 1e-6f;
    for (int b = 0; b < width; ++b)
    {
        const int i0 = (int) ((int64) b * s.length / width), i1 = jmax (i0 + 1, (int) ((int64) (b + 1) * s.length / width));
        float lo = 0.f, hi = 0.f;
        for (int i = i0; i < i1 && i < s.length; ++i)
        {
            const float v = 0.5f * (s.left()[i] + s.right()[i]);
            lo = jmin (lo, v); hi = jmax (hi, v);
            lo = jmin (lo, jmin (s.left()[i], s.right()[i])); hi = jmax (hi, jmax (s.left()[i], s.right()[i]));
        }
        pkMin[(size_t) b] = lo; pkMax[(size_t) b] = hi;
        norm = jmax (norm, jmax (-lo, hi));
    }
    for (int b = 0; b < width; ++b) { pkMin[(size_t) b] /= norm; pkMax[(size_t) b] /= norm; }
}

void StartView::paint (Graphics& g)
{
    const float k = laf.scale;
    const auto full = getLocalBounds().toFloat();
    panel (g, full, k);
    const auto wa = waveArea();
    const int width = jmax (1, (int) wa.getWidth());
    if (width != pkWidth || pkVersion != proc.soundVersion()) rebuildPeaks (width);

    g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
    g.drawText ("START POINT", Rectangle<float> (14.f * k, 8.f * k, 120.f * k, 18.f * k).toNearestInt(), Justification::centredLeft);

    g.setColour (Colour (0xff080910)); g.fillRoundedRectangle (wa, 6.f * k);

    if (cached == nullptr)
    {
        g.setColour (textDim); g.setFont (laf.ui (13.5f * k, false));
        g.drawText ("No sound loaded. Click SOUNDS to pick one, or IMPORT to add your own audio files.", wa.toNearestInt(), Justification::centred);
        g.setColour (edge); g.drawRoundedRectangle (wa, 6.f * k, 1.2f);
        return;
    }

    const auto& s = *cached;
    const double dur = (double) s.length / s.sr;
    // grid
    static const double steps[] = { 0.005, 0.01, 0.025, 0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 30.0 };
    double step = steps[11]; for (double st : steps) if (dur / st <= 11.0) { step = st; break; }
    g.setFont (laf.ui (9.5f * k, false));
    for (double t = 0.0; t < dur; t += step)
    {
        const float x = wa.getX() + wa.getWidth() * (float) (t / dur);
        g.setColour (Colour (0xff1a1d2e)); g.drawVerticalLine ((int) x, wa.getY(), wa.getBottom());
        g.setColour (textDim.withAlpha (0.8f));
        g.drawText (step < 1.0 ? String (roundToInt (t * 1000.0)) + "ms" : String (t, 1) + "s", Rectangle<float> (x + 3.f, wa.getBottom() - 14.f * k, 48.f * k, 12.f * k).toNearestInt(), Justification::left);
    }
    g.setColour (Colour (0xff1a1d2e));
    for (float f : { 0.25f, 0.5f, 0.75f }) g.drawHorizontalLine ((int) (wa.getY() + wa.getHeight() * f), wa.getX(), wa.getRight());

    // waveform
    const float mid = wa.getCentreY(), half = wa.getHeight() * 0.44f;
    Path wf;
    for (int x = 0; x < width && x < (int) pkMax.size(); ++x)
    { const float px = wa.getX() + (float) x + 0.5f; if (x == 0) wf.startNewSubPath (px, mid - pkMax[(size_t) x] * half); else wf.lineTo (px, mid - pkMax[(size_t) x] * half); }
    for (int x = jmin (width, (int) pkMin.size()) - 1; x >= 0; --x) wf.lineTo (wa.getX() + (float) x + 0.5f, mid - pkMin[(size_t) x] * half);
    wf.closeSubPath();
    g.setGradientFill (ColourGradient (ui::cyan().withAlpha (0.85f), 0.f, wa.getY(), ui::violet().withAlpha (0.85f), 0.f, wa.getBottom(), false));
    g.fillPath (wf);
    g.setColour (ui::cyan().withAlpha (0.9f)); g.strokePath (wf, PathStrokeType (0.8f));
    g.setColour (Colour (0xff2e3250)); g.drawHorizontalLine ((int) mid, wa.getX(), wa.getRight());

    // start marker: everything before it is dimmed (it is skipped)
    const float startFrac = proc.apvts.getRawParameterValue ("start")->load() * 0.01f;
    const float sx = wa.getX() + wa.getWidth() * startFrac;
    g.setColour (Colours::black.withAlpha (0.62f)); g.fillRoundedRectangle (wa.withRight (jmax (wa.getX() + 1.f, sx)), 3.f * k);
    Path ml; ml.startNewSubPath (sx, wa.getY()); ml.lineTo (sx, wa.getBottom());
    glowStroke (g, ml, ui::magenta(), 1.8f * k);
    Path flag; const float fw = 15.f * k, fh = 17.f * k;
    flag.addRoundedRectangle (sx - fw * 0.5f, wa.getY() - 4.f * k, fw, fh, 3.f * k);
    g.setColour (ui::magenta().withAlpha (0.3f)); g.strokePath (flag, PathStrokeType (5.f * k));
    g.setColour (ui::magenta()); g.fillPath (flag);
    g.setColour (Colours::white.withAlpha (0.9f));
    for (int i = -1; i <= 1; i += 2) g.fillRect (sx + (float) i * 2.2f * k - 0.7f * k, wa.getY() + 1.f * k, 1.4f * k, 8.f * k);

    // play position
    const float pf = proc.playFraction();
    if (pf >= 0.f) { g.setColour (Colours::white.withAlpha (0.9f)); g.fillRect (wa.getX() + wa.getWidth() * jmin (1.f, pf) - 0.75f, wa.getY(), 1.5f, wa.getHeight()); }
    g.setColour (edge); g.drawRoundedRectangle (wa, 6.f * k, 1.2f);

    g.setColour (Colours::white); g.setFont (laf.ui (13.f * k));
    g.drawText (String (startFrac * dur, 3) + " s", Rectangle<float> (112.f * k, 8.f * k, 110.f * k, 18.f * k).toNearestInt(), Justification::centredLeft);
    g.setColour (textDim); g.setFont (laf.ui (11.f * k, false));
    g.drawText ("of " + String (dur, 3) + " s   -   drag the pink marker, double-click to reset", Rectangle<float> (206.f * k, 8.f * k, 420.f * k, 18.f * k).toNearestInt(), Justification::centredLeft);
}

// ===================== sounds panel =====================
SoundsPanel::SoundsPanel (SoundBankProcessor& p, SbLookAndFeel& l)
    : proc (p), laf (l), list ("sounds", this),
      createBtn ("+  CREATE BANK", l, ui::green()), renameBtn ("RENAME BANK", l, ui::violet()), deleteBtn ("DELETE BANK", l, ui::red()),
      importBtn ("IMPORT SOUNDS", l, ui::cyan()), removeBtn ("REMOVE SOUND", l, ui::red()), showBtn ("SHOW IN FINDER", l, ui::amber()),
      closeBtn ("DONE", l, ui::magenta())
{
    list.setRowHeight (34);
    list.setOutlineThickness (0);
    addAndMakeVisible (list);
    for (auto* b : { &createBtn, &renameBtn, &deleteBtn, &importBtn, &removeBtn, &showBtn, &closeBtn }) addAndMakeVisible (*b);

    createBtn.onClick = [this]
    {
        promptName ("Create bank", "Name your new bank (for example Keys, Pads, Drums or Leads):", "New Bank", [this] (String name)
        {
            String err;
            if (! SoundLibrary::createBank (name, err)) { message ("Couldn't create the bank", err); return; }
            refresh(); selectBank (SoundLibrary::cleanName (name));
        });
    };
    renameBtn.onClick = [this]
    {
        if (currentBank().isEmpty()) return;
        const auto old = currentBank();
        promptName ("Rename bank", "New name for " + old + ":", old, [this, old] (String name)
        {
            String err;
            if (! SoundLibrary::renameBank (old, name, err)) { message ("Couldn't rename the bank", err); return; }
            refresh(); selectBank (SoundLibrary::cleanName (name));
        });
    };
    deleteBtn.onClick = [this]
    {
        if (currentBank().isEmpty()) return;
        const auto b = currentBank();
        confirm ("Delete bank", "Move the bank " + b + " and its " + String (files.size()) + " sound(s) to the Trash?", "Delete", [this, b]
        { SoundLibrary::deleteBank (b); bankIdx = -1; refresh(); });
    };
    importBtn.onClick = [this] { startImport(); };
    removeBtn.onClick = [this]
    {
        const int row = list.getSelectedRow();
        if (row < 0 || row >= files.size()) return;
        const auto f = files[row];
        confirm ("Remove sound", "Move " + f.getFileName() + " to the Trash? (the sound that is already loaded keeps playing until you pick another)", "Remove", [this, f]
        { SoundLibrary::removeSound (f); refresh(); });
    };
    showBtn.onClick = [this] { if (currentBank().isNotEmpty()) SoundLibrary::bankDir (currentBank()).revealToUser(); else SoundLibrary::root().revealToUser(); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
}

void SoundsPanel::message (const String& title, const String& text)
{
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, title, text, "OK");
}

void SoundsPanel::promptName (const String& title, const String& msg, const String& initial, std::function<void (String)> done)
{
    auto* w = new AlertWindow (title, msg, MessageBoxIconType::NoIcon, getTopLevelComponent());
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    Component::SafePointer<SoundsPanel> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w, done] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        done (w->getTextEditorContents ("name"));
    }), true);
}

void SoundsPanel::confirm (const String& title, const String& msg, const String& okText, std::function<void()> done)
{
    auto* w = new AlertWindow (title, msg, MessageBoxIconType::WarningIcon, getTopLevelComponent());
    w->addButton (okText, 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    Component::SafePointer<SoundsPanel> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, done] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        done();
    }), true);
}

void SoundsPanel::selectBank (const String& name)
{
    const int i = banks.indexOf (name);
    if (i < 0) return;
    bankIdx = i; refresh();
}

void SoundsPanel::refresh()
{
    const auto keepName = currentBank();
    banks = SoundLibrary::banks();
    bankIdx = banks.isEmpty() ? -1 : banks.indexOf (keepName);
    if (bankIdx < 0 && ! banks.isEmpty())
    {
        const auto loaded = SoundLibrary::bankOf (proc.getSoundFile());
        bankIdx = jmax (0, banks.indexOf (loaded));
    }
    files.clear(); infos.clear();
    if (bankIdx >= 0)
    {
        files = SoundLibrary::sounds (banks[bankIdx]);
        for (auto& f : files)
        {
            String info;
            if (std::unique_ptr<AudioFormatReader> r { proc.formatManager().createReaderFor (f) })
                info = String ((double) r->lengthInSamples / r->sampleRate, 2) + " s   " + String (r->sampleRate / 1000.0, 1) + " kHz   " + (r->numChannels > 1 ? "stereo" : "mono");
            infos.add (info);
        }
    }
    const bool hasBank = bankIdx >= 0;
    renameBtn.setEnabled (hasBank); deleteBtn.setEnabled (hasBank); importBtn.setEnabled (hasBank); showBtn.setEnabled (true);
    removeBtn.setEnabled (! files.isEmpty());
    suppress = true;
    list.updateContent();
    list.deselectAllRows();
    const int loadedRow = files.indexOf (proc.getSoundFile());
    if (loadedRow >= 0) list.selectRow (loadedRow, true, true);
    suppress = false;
    resized(); repaint();
}

void SoundsPanel::layoutChips()
{
    chipRects.clear();
    const float k = laf.scale;
    const int pad = roundToInt (16.f * k), maxX = getWidth() - pad - roundToInt (240.f * k), h = roundToInt (34.f * k), gap = roundToInt (8.f * k);
    int x = pad, y = roundToInt (48.f * k);
    const auto font = laf.ui (13.f * k);
    for (auto& b : banks)
    {
        const int w = GlyphArrangement::getStringWidthInt (font, b.toUpperCase()) + roundToInt (40.f * k);
        if (x + w > maxX && x > pad) { x = pad; y += h + gap; }
        chipRects.push_back ({ x, y, w, h });
        x += w + gap;
    }
    chipsBottom = banks.isEmpty() ? y : y + h;
}

void SoundsPanel::resized()
{
    const float k = laf.scale;
    const int pad = roundToInt (16.f * k), colW = roundToInt (220.f * k), bh = roundToInt (40.f * k), gap = roundToInt (10.f * k);
    layoutChips();
    const int top = jmax (chipsBottom + roundToInt (14.f * k), roundToInt (96.f * k));
    list.setBounds (pad, top, getWidth() - pad * 3 - colW, getHeight() - top - pad);
    list.setRowHeight (jmax (20, roundToInt (34.f * k)));
    const int x = getWidth() - pad - colW;
    int y = roundToInt (48.f * k);
    createBtn.setBounds (x, y, colW, bh); y += bh + gap;
    renameBtn.setBounds (x, y, colW, bh); y += bh + gap;
    deleteBtn.setBounds (x, y, colW, bh); y += bh + gap * 2;
    importBtn.setBounds (x, y, colW, bh); y += bh + gap;
    removeBtn.setBounds (x, y, colW, bh); y += bh + gap;
    showBtn.setBounds (x, y, colW, bh);
    closeBtn.setBounds (x, getHeight() - pad - bh, colW, bh);
}

void SoundsPanel::mouseDown (const MouseEvent& e)
{
    for (size_t i = 0; i < chipRects.size(); ++i)
        if (chipRects[i].contains (e.getPosition())) { bankIdx = (int) i; refresh(); return; }
}

void SoundsPanel::paint (Graphics& g)
{
    const float k = laf.scale;
    const auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0a0b14)); g.fillRoundedRectangle (b.reduced (1.f), 14.f * k);
    g.setColour (ui::cyan().withAlpha (0.12f)); g.drawRoundedRectangle (b.reduced (1.f).expanded (1.f), 14.f * k, 4.f);
    g.setColour (ui::cyan().withAlpha (0.7f)); g.drawRoundedRectangle (b.reduced (1.f), 14.f * k, 1.5f);

    g.setGradientFill (ColourGradient (ui::cyan(), 16.f * k, 0.f, ui::magenta(), 200.f * k, 0.f, false));
    g.setFont (laf.ui (22.f * k));
    g.drawText ("SOUNDS", Rectangle<float> (16.f * k, 10.f * k, 200.f * k, 30.f * k).toNearestInt(), Justification::centredLeft);
    g.setColour (textDim); g.setFont (laf.ui (12.f * k, false));
    g.drawText ("click a sound to load it  -  double-click to load and close  -  drop audio files here to import", Rectangle<float> (130.f * k, 14.f * k, (float) getWidth() - 400.f * k, 22.f * k).toNearestInt(), Justification::centredLeft);

    const auto font = laf.ui (13.f * k);
    for (size_t i = 0; i < chipRects.size(); ++i)
    {
        const auto r = chipRects[i].toFloat();
        const bool on = (int) i == bankIdx;
        g.setColour (on ? ui::magenta().withAlpha (0.28f) : Colour (0xff0d0f18)); g.fillRoundedRectangle (r, 8.f * k);
        if (on) { g.setColour (ui::magenta().withAlpha (0.2f)); g.drawRoundedRectangle (r.expanded (1.5f), 8.f * k, 4.f); }
        g.setColour (on ? ui::magenta() : edge); g.drawRoundedRectangle (r, 8.f * k, on ? 1.6f : 1.2f);
        g.setColour (on ? Colours::white : Colour (0xffd0d4ee)); g.setFont (font);
        g.drawText (banks[(int) i].toUpperCase(), r.toNearestInt(), Justification::centred);
    }
    if (banks.isEmpty())
    {
        g.setColour (textDim); g.setFont (laf.ui (14.f * k, false));
        g.drawText ("No banks yet. Click + CREATE BANK to make one (Keys, Pads, Drums, 808s...).", Rectangle<float> (16.f * k, 48.f * k, (float) getWidth() - 280.f * k, 34.f * k).toNearestInt(), Justification::centredLeft);
    }

    const auto lb = list.getBounds().toFloat();
    g.setColour (Colour (0xff080910)); g.fillRoundedRectangle (lb, 8.f * k);
    g.setColour (edge); g.drawRoundedRectangle (lb, 8.f * k, 1.2f);
    if (files.isEmpty() && ! banks.isEmpty())
    {
        g.setColour (Colours::white.withAlpha (0.85f)); g.setFont (laf.ui (20.f * k));
        g.drawText ("THIS BANK IS EMPTY", lb.withTrimmedTop (lb.getHeight() * 0.3f).withHeight (34.f * k).toNearestInt(), Justification::centred);
        g.setColour (textDim); g.setFont (laf.ui (13.5f * k, false));
        g.drawText ("Click IMPORT SOUNDS (or drop audio files onto this window) to add raw WAV, AIFF, FLAC, MP3 or M4A files.",
                    lb.withTrimmedTop (lb.getHeight() * 0.3f + 36.f * k).withHeight (24.f * k).toNearestInt(), Justification::centred);
    }
}

void SoundsPanel::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= files.size()) return;
    const float k = laf.scale;
    const bool loaded = files[row] == proc.getSoundFile();
    auto r = Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (4.f * k, 2.f * k);
    if (selected) { g.setColour (ui::magenta().withAlpha (0.22f)); g.fillRoundedRectangle (r, 6.f * k); g.setColour (ui::magenta().withAlpha (0.8f)); g.drawRoundedRectangle (r, 6.f * k, 1.2f); }
    if (loaded) { g.setColour (ui::green()); g.fillEllipse (r.getX() + 10.f * k, r.getCentreY() - 4.f * k, 8.f * k, 8.f * k); }
    g.setColour (loaded ? ui::green() : Colours::white); g.setFont (laf.ui (14.f * k));
    g.drawText (files[row].getFileNameWithoutExtension(), r.withTrimmedLeft (28.f * k).withTrimmedRight (280.f * k).toNearestInt(), Justification::centredLeft);
    g.setColour (textDim); g.setFont (laf.ui (12.f * k, false));
    g.drawText (infos[row], r.withTrimmedRight (12.f * k).toNearestInt(), Justification::centredRight);
}

void SoundsPanel::selectedRowsChanged (int lastRow)
{
    if (suppress || lastRow < 0 || lastRow >= files.size()) return;
    loadRow (lastRow);
}

void SoundsPanel::listBoxItemDoubleClicked (int row, const MouseEvent&)
{
    if (row >= 0 && row < files.size()) { loadRow (row); if (onClose) onClose(); }
}

void SoundsPanel::loadRow (int row)
{
    String err;
    if (! proc.loadSound (files[row], true, err)) { message ("Couldn't load the sound", err); return; }
    list.repaint();
    if (onLoaded) onLoaded();
}

void SoundsPanel::startImport()
{
    if (currentBank().isEmpty()) { refresh(); }
    if (currentBank().isEmpty()) { message ("Create a bank first", "Click + CREATE BANK in the Sounds panel, then import."); return; }
    chooser = std::make_unique<FileChooser> ("Import sounds into " + currentBank(), File::getSpecialLocation (File::userDesktopDirectory), kAudioWildcard);
    Component::SafePointer<SoundsPanel> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::canSelectMultipleItems,
        [safe] (const FileChooser& fc) { if (safe != nullptr && fc.getResults().size() > 0) safe->importDropped (fc.getResults()); });
}

void SoundsPanel::importDropped (const Array<File>& in)
{
    if (currentBank().isEmpty()) refresh();
    if (currentBank().isEmpty()) { message ("Create a bank first", "Click + CREATE BANK in the Sounds panel, then import."); return; }
    String report;
    const auto done = SoundLibrary::importFiles (currentBank(), in, report);
    refresh();
    if (! done.isEmpty())
    {
        const int row = files.indexOf (done[0]);
        if (row >= 0) { loadRow (row); suppress = true; list.selectRow (row, false, true); suppress = false; }
    }
    if (report.isNotEmpty()) message ("Import", report);
}

// ===================== editor =====================
namespace
{
    struct KnobDef { const char* id; const char* label; };
    const KnobDef knobDefs[9] = {
        { "sub", "SUB" }, { "attack", "ATTACK" }, { "decay", "DECAY" }, { "sustain", "SUSTAIN" }, { "release", "RELEASE" },
        { "hold", "HOLD" }, { "dist", "DIST" }, { "porta", "PORTA" }, { "glide", "GLIDE" } };
    Colour knobColour (int i)
    {
        static const Colour c[] = { ui::violet(), ui::green(), ui::cyan(), ui::amber(), ui::magenta(), ui::green(), ui::red(), ui::cyan(), ui::amber() };
        return c[i % 9];
    }
    float knobCx (int i) { return 24.f + (1432.f / 9.f) * ((float) i + 0.5f); }
}

SoundBankEditor::SoundBankEditor (SoundBankProcessor& p)
    : AudioProcessorEditor (&p), proc (p), play (p, laf), wave (p.apvts, laf), env (p, laf), level (p, laf), toneView (p, laf),
      startView (p, laf), sounds (p, laf),
      save ("SAVE", laf, ui::cyan()), soundsBtn ("SOUNDS", laf, ui::green()), importBtn ("IMPORT", laf, ui::cyan()), exportBtn ("EXPORT", laf, ui::amber()),
      envBtn ("ENVELOPE", laf, ui::cyan()), keyBtn ("KEY TRACK", laf, ui::green()), oneBtn ("ONE-SHOT", laf, ui::amber()),
      monoBtn ("MONO", laf, ui::violet()), limiterBtn ("LIMITER", laf, ui::magenta()),
      tabBtn { GlowButton ("ENVELOPE", laf, ui::cyan()), GlowButton ("SAMPLE", laf, ui::cyan()), GlowButton ("SHAPE", laf, ui::cyan()),
               GlowButton ("TONE", laf, ui::cyan()), GlowButton ("OUTPUT", laf, ui::cyan()) }
{
    setLookAndFeel (&laf);

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        k.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        k.setColour (Slider::rotarySliderFillColourId, knobColour (i));
        k.setPopupDisplayEnabled (true, true, this);
        addAndMakeVisible (k);
        knobAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, knobDefs[i].id, k);
        if (auto* prm = p.apvts.getParameter (knobDefs[i].id)) k.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    for (int i = 0; i < maxExtra; ++i)
    {
        auto& k = xKnobs[i];
        k.setSliderStyle (Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        k.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        k.setColour (Slider::rotarySliderFillColourId, knobColour (i + 2));
        k.setPopupDisplayEnabled (true, true, this);
        addChildComponent (k);
    }

    addAndMakeVisible (play); addAndMakeVisible (wave); addAndMakeVisible (env); addAndMakeVisible (startView);
    addChildComponent (level); addChildComponent (toneView);

    for (int i = 0; i < 5; ++i)
    {
        tabBtn[i].onClick = [this, i] { showTab (i); };
        addAndMakeVisible (tabBtn[i]);
    }

    auto toggle = [this] (GlowButton& b, const char* id, std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment>& att, std::function<String (bool)> text)
    {
        b.setClickingTogglesState (true);
        att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b);
        b.onStateChange = [&b, text] { b.setButtonText (text (b.getToggleState())); };
        b.setButtonText (text (b.getToggleState()));
        addAndMakeVisible (b);
    };
    toggle (envBtn, "envon", envAtt, [] (bool on) { return String (on ? "ENVELOPE: ON" : "ENVELOPE: OFF"); });
    toggle (keyBtn, "keytrack", keyAtt, [] (bool) { return String ("KEY TRACK"); });
    toggle (oneBtn, "oneshot", oneAtt, [] (bool) { return String ("ONE-SHOT"); });
    toggle (monoBtn, "mono", monoAtt, [] (bool on) { return String (on ? "VOICES: MONO (slides)" : "VOICES: POLY"); });
    toggle (limiterBtn, "limiter", limAtt, [] (bool on) { return String (on ? "LIMITER: ON" : "LIMITER: OFF"); });
    limiterBtn.setVisible (false);
    envBtn.fontScale = 1.15f;

    rootBox.addItemList (SoundBankProcessor::rootChoices(), 1);
    rootBox.setColour (ComboBox::outlineColourId, ui::green());
    lengthBox.addItemList (SoundBankProcessor::lengthChoices(), 1);
    lengthBox.setColour (ComboBox::outlineColourId, ui::amber());
    distType.addItemList (StringArray { "Soft", "Hard", "Fold" }, 1);
    subOct.addItemList (StringArray { "0 Oct", "-1 Oct", "-2 Oct" }, 1);
    distType.setColour (ComboBox::outlineColourId, ui::red()); subOct.setColour (ComboBox::outlineColourId, ui::violet());
    rootAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "root", rootBox);
    lengthAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "length", lengthBox);
    distAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "disttype", distType);
    subAtt    = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "suboct", subOct);
    addAndMakeVisible (rootBox); addAndMakeVisible (lengthBox); addChildComponent (distType); addChildComponent (subOct);

    addAndMakeVisible (save); addAndMakeVisible (soundsBtn); addAndMakeVisible (importBtn); addAndMakeVisible (exportBtn);
    save.onClick = [this] { promptSave(); };
    exportBtn.onClick = [this] { doExport(); };
    importBtn.onClick = [this] { sounds.startImport(); };
    soundsBtn.onClick = [this] { showSounds (! sounds.isVisible()); };

    preset.setText ("PRESETS", dontSendNotification);
    preset.setColour (ComboBox::outlineColourId, ui::magenta());
    preset.onChange = [this]
    {
        const int id = preset.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.loadFactory (id - 1);
        else if (id - 1000 < userNames.size()) proc.loadUser (userNames[id - 1000]);
        preset.setText ("PRESETS", dontSendNotification);
    };
    rebuildPresetMenu();
    addAndMakeVisible (preset);

    addChildComponent (sounds);
    sounds.onClose = [this] { showSounds (false); };
    sounds.onLoaded = [this] { repaint(); startView.tick(); };

    setResizable (true, true);
    setResizeLimits (740, 390, 1480, 780);
    getConstrainer()->setFixedAspectRatio (1480.0 / 780.0);
    setSize (1000, 527);
    startTimerHz (30);
    showTab (0);
}

SoundBankEditor::~SoundBankEditor() { setLookAndFeel (nullptr); }

void SoundBankEditor::rebuildPresetMenu()
{
    auto* root = preset.getRootMenu(); root->clear();
    const auto& f = SoundBankProcessor::factoryPresets();
    StringArray genres;
    for (auto& fp : f) genres.addIfNotAlreadyThere (fp.genre);
    for (auto& g : genres)
    {
        PopupMenu sub;
        for (size_t i = 0; i < f.size(); ++i) if (g == f[i].genre) sub.addItem ((int) i + 1, f[i].name);
        root->addSubMenu (g, sub);
    }
    userNames = proc.userPresetNames();
    if (userNames.size() > 0)
    {
        PopupMenu sub; for (int i = 0; i < userNames.size(); ++i) sub.addItem (1000 + i, userNames[i]);
        root->addSubMenu ("My Presets", sub);
    }
}

void SoundBankEditor::promptSave()
{
    auto* w = new AlertWindow ("Save preset", "Name your preset (the loaded sound is saved with it):", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", "My Sound");
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    Component::SafePointer<SoundBankEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (result != 1 || safe == nullptr) return;
        if (safe->proc.saveUser (w->getTextEditorContents ("name"))) safe->rebuildPresetMenu();
    }), true);
}

void SoundBankEditor::doExport()
{
    auto name = proc.getSoundName();
    auto start = File::getSpecialLocation (File::userDesktopDirectory).getChildFile ((name.isEmpty() ? String ("sound") : name) + "_export.wav");
    chooser = std::make_unique<FileChooser> ("Export the shaped sound as WAV", start, "*.wav");
    Component::SafePointer<SoundBankEditor> safe (this);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
        [safe] (const FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto f = fc.getResult();
            if (f == File()) return;
            if (! f.hasFileExtension ("wav")) f = f.withFileExtension ("wav");
            String err;
            const bool ok = safe->proc.exportWav (f, err);
            AlertWindow::showAsync (MessageBoxOptions().withIconType (ok ? MessageBoxIconType::InfoIcon : MessageBoxIconType::WarningIcon)
                                        .withTitle (ok ? "Exported" : "Export failed")
                                        .withMessage (ok ? "Saved " + f.getFileName() + " (24-bit stereo WAV)." : err)
                                        .withButton ("OK"), nullptr);
        });
}

bool SoundBankEditor::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (SoundLibrary::isAudioFile (File (f))) return true;
    return false;
}

void SoundBankEditor::filesDropped (const StringArray& files, int, int)
{
    Array<File> fs; for (auto& f : files) fs.add (File (f));
    sounds.refresh();
    sounds.importDropped (fs);
    showSounds (true);
}

void SoundBankEditor::showSounds (bool show)
{
    if (show) { sounds.refresh(); }
    sounds.setVisible (show);
    if (show) sounds.toFront (false);
    soundsBtn.setToggleState (show, dontSendNotification);
    repaint();
}

void SoundBankEditor::showTab (int index)
{
    tab = index;
    for (int i = 0; i < 5; ++i) tabBtn[i].setToggleState (i == tab, dontSendNotification);
    switch (tab)
    {
        case 1:  extraDefs = { { "tune", "TUNE" }, { "fine", "FINE" }, { "velsens", "VELOCITY" } }; break;
        case 2:  extraDefs = { { "depth", "DEPTH" }, { "floor", "FLOOR" }, { "curve", "CURVE" }, { "punch", "PUNCH" } }; break;
        case 3:  extraDefs = { { "lowcut", "LOW CUT" }, { "highcut", "HIGH CUT" }, { "filtenv", "FILTER ENV" }, { "lowboost", "LOW BOOST" }, { "presence", "PRESENCE" } }; break;
        case 4:  extraDefs = { { "outgain", "OUTPUT" }, { "pan", "PAN" } }; break;
        default: extraDefs.clear(); break;
    }
    numExtra = (int) extraDefs.size();
    for (int i = 0; i < maxExtra; ++i)
    {
        xAtt[i].reset();
        xKnobs[i].setVisible (i < numExtra);
        if (i < numExtra)
        {
            xAtt[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, extraDefs[(size_t) i].id, xKnobs[i]);
            if (auto* prm = proc.apvts.getParameter (extraDefs[(size_t) i].id))
                xKnobs[i].setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        }
    }
    env.setVisible (tab == 0 || tab == 2);
    level.setVisible (tab == 1 || tab == 4);
    toneView.setVisible (tab == 3);
    distType.setVisible (tab == 3); subOct.setVisible (tab == 3);
    limiterBtn.setVisible (tab == 4);
    resized(); repaint();
}

void SoundBankEditor::timerCallback()
{
    pulse += 0.12f;
    env.refreshIfChanged();
    if (level.isVisible()) level.tick();
    if (toneView.isVisible()) toneView.repaint();
    startView.tick();
    if (proc.soundVersion() != lastVersion)
    {
        lastVersion = proc.soundVersion();
        repaint();
        if (sounds.isVisible()) sounds.repaint();
    }
    repaint (R (404, 90, 430, 44));
    repaint (R (0, 640, 1480, 140));
    if (tab != 0) repaint (R (404, 400, 680, 120));
}

void SoundBankEditor::resized()
{
    laf.scale = s();
    save.setBounds    (R (846, 90, 80, 44));
    preset.setBounds  (R (938, 90, 216, 44));
    soundsBtn.setBounds (R (1166, 90, 160, 44));
    importBtn.setBounds (R (1338, 90, 118, 44));

    for (int i = 0; i < 5; ++i) tabBtn[i].setBounds (R (404.f + 138.f * (float) i, 150, 130, 38));

    play.setBounds (R (24, 198, 360, 84));
    wave.setBounds (R (24, 296, 360, 222));

    const auto graph = tab == 0 ? R (404, 198, 680, 320) : R (404, 198, 680, 200);
    env.setBounds (graph); level.setBounds (graph); toneView.setBounds (graph);
    for (int i = 0; i < numExtra; ++i)
    {
        const float cx = 404.f + 680.f * ((float) i + 0.5f) / (float) numExtra;
        xKnobs[i].setBounds (R (cx - 36, 424, 72, 66));
    }
    startView.setBounds (R (404, 530, 680, 110));

    envBtn.setBounds   (R (1104, 150, 352, 48));
    rootBox.setBounds  (R (1104, 232, 352, 40));
    keyBtn.setBounds   (R (1104, 286, 170, 38));
    oneBtn.setBounds   (R (1286, 286, 170, 38));
    monoBtn.setBounds  (R (1104, 336, 352, 38));
    distType.setBounds (R (1104, 404, 352, 36));
    subOct.setBounds   (R (1104, 466, 352, 36));
    limiterBtn.setBounds (R (1104, 392, 352, 44));
    lengthBox.setBounds (R (1104, 562, 170, 38));
    exportBtn.setBounds (R (1286, 562, 170, 38));

    for (int i = 0; i < numKnobs; ++i) knobs[i].setBounds (R (knobCx (i) - 36, 664, 72, 66));
    sounds.setBounds (R (24, 148, 1432, 492));
}

void SoundBankEditor::drawLogo (Graphics& g, Rectangle<float> b)
{
    const float r = b.getWidth() * 0.26f;
    g.setGradientFill (ColourGradient (Colour (0xff1a1230), b.getX(), b.getY(), Colour (0xff0a0b14), b.getRight(), b.getBottom(), false));
    g.fillRoundedRectangle (b, r);
    ColourGradient eg (ui::cyan(), b.getX(), b.getBottom(), ui::magenta(), b.getRight(), b.getY(), false);
    g.setColour (ui::magenta().withAlpha (0.22f)); g.drawRoundedRectangle (b.expanded (1.5f), r, 4.f);
    g.setGradientFill (eg); g.drawRoundedRectangle (b, r, jmax (1.6f, b.getWidth() * 0.045f));

    auto in = b.reduced (b.getWidth() * 0.17f, b.getHeight() * 0.17f);
    auto keys = in.removeFromBottom (in.getHeight() * 0.26f);
    const int bars = 7; const float bw = in.getWidth() / (float) bars;
    for (int i = 0; i < bars; ++i)           // a decaying 808 hit
    {
        const float h = in.getHeight() * (0.96f * std::exp (-0.33f * (float) i) + 0.08f), x = in.getX() + bw * (float) i + bw * 0.15f;
        g.setGradientFill (ColourGradient (ui::cyan(), 0.f, in.getBottom() - h, ui::magenta(), 0.f, in.getBottom(), false));
        g.fillRoundedRectangle (x, in.getBottom() - h - 2.f, bw * 0.7f, h, bw * 0.2f);
    }
    g.setColour (Colours::white.withAlpha (0.9f)); g.fillRoundedRectangle (keys.reduced (0.f, 1.f), 2.f);
    g.setColour (Colour (0xff0a0b14));
    for (int i = 1; i < 5; ++i) g.fillRect (keys.getX() + keys.getWidth() * (float) i / 5.f - 0.8f, keys.getY() + 1.f, 1.6f, keys.getHeight() - 2.f);
}

void SoundBankEditor::paint (Graphics& g)
{
    const float k = s();
    g.setGradientFill (ColourGradient (bgTop, 0.f, 0.f, bgBottom, (float) getWidth(), (float) getHeight(), false));
    g.fillAll();
    g.setGradientFill (ColourGradient (ui::magenta().withAlpha (0.10f), 0.f, 0.f, Colours::transparentBlack, 520.f * k, 300.f * k, true)); g.fillAll();
    g.setGradientFill (ColourGradient (ui::cyan().withAlpha (0.10f), (float) getWidth(), (float) getHeight(), Colours::transparentBlack, (float) getWidth() - 600.f * k, (float) getHeight() - 360.f * k, true)); g.fillAll();

    drawLogo (g, R (20, 10, 54, 54).toFloat());
    g.setGradientFill (ColourGradient (ui::cyan(), 88.f * k, 0.f, ui::magenta(), 420.f * k, 0.f, false));
    g.setFont (laf.ui (36.f * k));
    g.drawText ("LIVELY SOUND BANK", R (88, 6, 500, 42), Justification::centredLeft);
    g.setColour (textDim); g.setFont (laf.ui (12.5f * k));
    g.drawText ("I N S T R U M E N T   -   M I D I   I N", R (89, 46, 500, 20), Justification::centredLeft);
    g.setColour (Colour (0xff22253a)); g.fillRect (0.f, 76.f * k, (float) getWidth(), 1.5f * k);

    // loaded-sound chip
    const auto smp = proc.getUiSample();
    const auto file = proc.getSoundFile();
    const bool has = smp != nullptr;
    auto chip = R (404, 90, 430, 44).toFloat();
    const Colour cc = has ? ui::green() : ui::amber();
    g.setColour (Colour (0xff0d0f18)); g.fillRoundedRectangle (chip, 7.f * k);
    g.setColour (cc.withAlpha (0.2f)); g.drawRoundedRectangle (chip.expanded (1.5f), 7.f * k, 4.f);
    g.setColour (cc); g.drawRoundedRectangle (chip, 7.f * k, 1.4f);
    g.setColour (cc.withAlpha (0.55f + 0.45f * std::sin (pulse))); g.fillEllipse (chip.getX() + 14.f * k, chip.getCentreY() - 5.f * k, 10.f * k, 10.f * k);
    g.setColour (Colours::white); g.setFont (laf.ui (14.f * k));
    const auto bank = SoundLibrary::bankOf (file);
    g.drawText (has ? (bank.isNotEmpty() ? bank.toUpperCase() + "  /  " : String()) + String (smp->name) : String ("NO SOUND LOADED  -  click SOUNDS"),
                chip.withTrimmedLeft (34.f * k).withTrimmedRight (10.f * k).toNearestInt(), Justification::centredLeft);

    // labels
    g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
    g.drawText ("ROOT NOTE  (the key that plays the sound at its original pitch)", R (1104, 208, 352, 20), Justification::centredLeft);
    g.drawText ("EXPORT TO WAV  (length of the held note)", R (1104, 536, 352, 20), Justification::centredLeft);
    g.setFont (laf.ui (10.5f * k, false));
    g.drawText ("24-bit stereo, at the sound's own sample rate", R (1104, 606, 352, 18), Justification::centredLeft);
    if (tab == 3)
    {
        g.setFont (laf.ui (11.5f * k));
        g.drawText ("DIST TYPE", R (1104, 382, 352, 20), Justification::centredLeft);
        g.drawText ("SUB LAYER OCTAVE", R (1104, 444, 352, 20), Justification::centredLeft);
    }

    // loaded sound details
    auto ip = R (24, 530, 360, 110).toFloat();
    panel (g, ip, k);
    g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
    g.drawText ("LOADED SOUND", Rectangle<float> (ip.getX() + 14.f * k, ip.getY() + 8.f * k, 200.f * k, 16.f * k).toNearestInt(), Justification::centredLeft);
    if (has)
    {
        g.setColour (Colours::white); g.setFont (laf.ui (17.f * k));
        g.drawText (String (smp->name), Rectangle<float> (ip.getX() + 14.f * k, ip.getY() + 28.f * k, ip.getWidth() - 28.f * k, 26.f * k).toNearestInt(), Justification::centredLeft);
        g.setColour (ui::violet()); g.setFont (laf.ui (13.f * k));
        g.drawText (bank.isNotEmpty() ? "Bank: " + bank : String ("Not from the library"), Rectangle<float> (ip.getX() + 14.f * k, ip.getY() + 56.f * k, ip.getWidth() - 28.f * k, 20.f * k).toNearestInt(), Justification::centredLeft);
        g.setColour (textDim); g.setFont (laf.ui (12.5f * k, false));
        g.drawText (String ((double) smp->length / smp->sr, 2) + " s   -   " + String (smp->sr / 1000.0, 1) + " kHz   -   " + (smp->channels > 1 ? "stereo" : "mono"),
                    Rectangle<float> (ip.getX() + 14.f * k, ip.getY() + 78.f * k, ip.getWidth() - 28.f * k, 20.f * k).toNearestInt(), Justification::centredLeft);
    }
    else
    {
        g.setColour (textDim); g.setFont (laf.ui (13.f * k, false));
        g.drawText ("Nothing yet. Open SOUNDS, then pick or import a file.", ip.reduced (14.f * k, 0.f).withTrimmedTop (24.f * k).toNearestInt(), Justification::centredLeft);
    }

    // knob captions and read-outs
    for (int i = 0; i < numKnobs; ++i)
    {
        g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
        g.drawText (knobDefs[i].label, R (knobCx (i) - 60, 646, 120, 18), Justification::centred);
        if (auto* prm = proc.apvts.getParameter (knobDefs[i].id))
        { g.setColour (Colours::white); g.setFont (laf.ui (13.5f * k)); g.drawText (prm->getCurrentValueAsText(), R (knobCx (i) - 60, 734, 120, 20), Justification::centred); }
    }
    for (int i = 0; i < numExtra; ++i)
    {
        const float cx = 404.f + 680.f * ((float) i + 0.5f) / (float) numExtra;
        g.setColour (textDim); g.setFont (laf.ui (11.5f * k));
        g.drawText (extraDefs[(size_t) i].label, R (cx - 60, 404, 120, 18), Justification::centred);
        if (auto* prm = proc.apvts.getParameter (extraDefs[(size_t) i].id))
        { g.setColour (Colours::white); g.setFont (laf.ui (13.5f * k)); g.drawText (prm->getCurrentValueAsText(), R (cx - 60, 492, 120, 20), Justification::centred); }
    }
}
