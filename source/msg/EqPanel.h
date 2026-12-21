#pragma once
#include "msg/EQ.h"
#include "msg/Theme.h"

// The EQ picture with draggable dots, and the card with knobs for the chosen band.
// Shared by MSG and the Master Enhancer.
namespace msg::eq
{
//==============================================================================
class EqGraph : public juce::Component, private juce::Timer
{
public:
    EqGraph (juce::AudioProcessorValueTreeState& s, SpectrumTap& tap, std::function<double()> sampleRateFn)
        : state (s), spectrum (tap), getSr (std::move (sampleRateFn))
    {
        window.resize (fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);
        smoothed.assign (fftSize / 2, -100.0f);
        startTimerHz (30);
        setRepaintsOnMouseActivity (true);
    }

    // An extra dashed line, for example what Tone match is adding.
    std::function<float (double hz)> overlay;
    juce::String overlayName;
    std::function<void (int)> onSelect;

    void select (int band) { selected = band; repaint(); }
    int getSelected() const { return selected; }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText ("EQ", 16, 12, 60, 24, juce::Justification::left);
        g.setColour (colours::mute);
        g.setFont (font (13.5f));
        g.drawText ("Drag a dot to move it. Scroll on a dot to make it wider or narrower. Double-click a dot to reset it.",
                    64, 14, getWidth() - 80, 20, juce::Justification::left);

        const auto plot = plotArea();
        g.setColour (colours::soft);
        g.fillRoundedRectangle (plot, 8.0f);

        // grid
        g.setColour (colours::ink.withAlpha (0.12f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            g.drawVerticalLine ((int) xOf (hz), plot.getY(), plot.getBottom());
        for (float db : { -12.0f, -6.0f, 6.0f, 12.0f })
            g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
        g.setColour (colours::ink.withAlpha (0.35f));
        g.drawHorizontalLine ((int) yOf (0.0f), plot.getX(), plot.getRight());

        g.setColour (colours::mute);
        g.setFont (font (12.5f));
        const std::pair<float, const char*> labels[] = { { 50.0f, "50" }, { 100.0f, "100" }, { 200.0f, "200" }, { 500.0f, "500" },
                                                         { 1000.0f, "1k" }, { 2000.0f, "2k" }, { 5000.0f, "5k" }, { 10000.0f, "10k Hz" } };
        for (auto& [hz, text] : labels)
            g.drawText (text, (int) xOf (hz) - 30, (int) plot.getBottom() + 3, 60, 16, juce::Justification::centred);
        for (float db : { -12.0f, 12.0f })
            g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) plot.getX() + 4, (int) yOf (db) - 8, 30, 16, juce::Justification::left);

        // live spectrum
        {
            juce::Path p;
            const double sr = std::max (8000.0, getSr());
            bool started = false;
            for (float px = 0.0f; px <= plot.getWidth(); px += 2.0f)
            {
                const double hz = 20.0 * std::pow (1000.0, px / plot.getWidth());
                const int bin = juce::jlimit (1, fftSize / 2 - 1, (int) std::round (hz * fftSize / sr));
                const float db = smoothed[(size_t) bin];
                const float y = plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f);
                if (! started) { p.startNewSubPath (plot.getX() + px, plot.getBottom()); started = true; }
                p.lineTo (plot.getX() + px, y);
            }
            p.lineTo (plot.getRight(), plot.getBottom());
            p.closeSubPath();
            g.setColour (colours::teal.withAlpha (0.35f));
            g.fillPath (p);
        }

        const auto set = Settings::read (state);
        const double sr = std::max (8000.0, getSr());

        if (overlay)
        {
            juce::Path p;
            for (float px = 0.0f; px <= plot.getWidth(); px += 3.0f)
            {
                const double hz = 20.0 * std::pow (1000.0, px / plot.getWidth());
                const float y = yOf (overlay (hz));
                if (px < 0.5f) p.startNewSubPath (plot.getX() + px, y); else p.lineTo (plot.getX() + px, y);
            }
            juce::Path d;
            const float dash[] = { 7.0f, 5.0f };
            juce::PathStrokeType (2.5f).createDashedStroke (d, p, dash, 2);
            g.setColour (colours::teal.darker (0.4f));
            g.fillPath (d);
        }

        // the EQ curve
        {
            juce::Path p;
            for (float px = 0.0f; px <= plot.getWidth(); px += 2.0f)
            {
                const double hz = 20.0 * std::pow (1000.0, px / plot.getWidth());
                const float y = yOf (set.responseDb (hz, sr));
                if (px < 0.5f) p.startNewSubPath (plot.getX() + px, y); else p.lineTo (plot.getX() + px, y);
            }
            g.setColour (colours::pink);
            g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // the dots
        for (int b = 0; b < kNumEqBands; ++b)
        {
            const auto c = nodePos (set, b);
            const float r = b == selected ? 12.0f : 10.0f;
            g.setColour (colours::ink);
            g.fillEllipse (c.x - r + 2.0f, c.y - r + 2.0f, r * 2.0f, r * 2.0f);
            g.setColour (b == selected ? colours::yellow : set.bandActive (b) ? colours::paper : colours::soft);
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
            g.setColour (colours::ink);
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 2.0f);
            g.setFont (font (12.0f, true));
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (c.x - r, c.y - r, r * 2.0f, r * 2.0f), juce::Justification::centred);
        }

        // label for the chosen band
        {
            const auto& info = kBands[(size_t) selected];
            juce::String text = juce::String (info.name) + "  " + hzText (set.freq[(size_t) selected]);
            if (info.gainId != nullptr) text << "  " << (set.gain[(size_t) selected] > 0.05f ? "+" : "") << juce::String (set.gain[(size_t) selected], 1) << " dB";
            g.setFont (font (13.5f, true));
            g.setColour (colours::ink);
            g.drawText (text, (int) plot.getRight() - 290, (int) plot.getY() + 6, 280, 18, juce::Justification::right);
            if (overlay && overlayName.isNotEmpty())
            {
                g.setColour (colours::teal.darker (0.5f));
                g.drawText ("dashed: " + overlayName, (int) plot.getX() + 40, (int) plot.getY() + 6, 260, 18, juce::Justification::left);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto set = Settings::read (state);
        const int hit = nodeAt (set, e.position);
        if (hit < 0) return;
        selected = hit;
        if (onSelect) onSelect (hit);
        dragging = hit;
        if (auto* p = state.getParameter (kBands[(size_t) hit].freqId)) p->beginChangeGesture();
        if (kBands[(size_t) hit].gainId != nullptr)
            if (auto* p = state.getParameter (kBands[(size_t) hit].gainId)) p->beginChangeGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        const auto& info = kBands[(size_t) dragging];
        const auto plot = plotArea();
        const float hz = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - plot.getX()) / plot.getWidth()));
        if (auto* p = state.getParameter (info.freqId))
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (info.fMin, info.fMax, hz)));
        if (info.gainId != nullptr)
            if (auto* p = state.getParameter (info.gainId))
                p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-kMaxGain, kMaxGain, dbAt (e.position.y))));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging < 0) return;
        if (auto* p = state.getParameter (kBands[(size_t) dragging].freqId)) p->endChangeGesture();
        if (kBands[(size_t) dragging].gainId != nullptr)
            if (auto* p = state.getParameter (kBands[(size_t) dragging].gainId)) p->endChangeGesture();
        dragging = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int hit = nodeAt (Settings::read (state), e.position);
        if (hit < 0) return;
        const auto& info = kBands[(size_t) hit];
        for (const char* id : { info.freqId, info.gainId, info.qId })
            if (id != nullptr)
                if (auto* p = state.getParameter (id))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->getDefaultValue());
                    p->endChangeGesture();
                }
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        int band = nodeAt (Settings::read (state), e.position);
        if (band < 0) band = selected;
        const char* qId = kBands[(size_t) band].qId;
        if (qId == nullptr) return;
        if (auto* p = state.getParameter (qId))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + w.deltaY * 0.15f));
            p->endChangeGesture();
        }
        repaint();
    }

private:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder;

    void timerCallback() override
    {
        std::array<float, fftSize * 2> data {};
        spectrum.copyLatest (data.data(), fftSize);
        for (int i = 0; i < fftSize; ++i) data[(size_t) i] *= window[(size_t) i];
        fft.performFrequencyOnlyForwardTransform (data.data(), true);
        const float norm = 2.0f / (float) fftSize * 2.0f;
        for (int k = 0; k < fftSize / 2; ++k)
        {
            const float db = juce::Decibels::gainToDecibels (data[(size_t) k] * norm, -100.0f);
            auto& s = smoothed[(size_t) k];
            s = db > s ? db : s - 1.5f;
        }
        repaint (plotArea().toNearestInt());
    }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().reduced (18.0f, 0.0f).withTrimmedTop (44.0f).withTrimmedBottom (26.0f).withTrimmedRight (4.0f);
    }
    float xOf (float hz) const { const auto p = plotArea(); return p.getX() + p.getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); }
    float yOf (float db) const { const auto p = plotArea(); return p.getCentreY() - p.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / 20.0f); }
    float dbAt (float y) const { const auto p = plotArea(); return (p.getCentreY() - y) / (p.getHeight() * 0.5f) * 20.0f; }

    juce::Point<float> nodePos (const Settings& s, int b) const
    {
        const float x = xOf (s.freq[(size_t) b]);
        const float y = kBands[(size_t) b].gainId != nullptr ? yOf (s.gain[(size_t) b]) : yOf (0.0f);
        return { x, y };
    }

    int nodeAt (const Settings& s, juce::Point<float> pos) const
    {
        int best = -1;
        float bestD = 18.0f;
        for (int b = 0; b < kNumEqBands; ++b)
        {
            const float d = nodePos (s, b).getDistanceFrom (pos);
            if (d < bestD) { bestD = d; best = b; }
        }
        return best;
    }

    juce::AudioProcessorValueTreeState& state;
    SpectrumTap& spectrum;
    std::function<double()> getSr;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, smoothed;
    int selected = 2, dragging = -1;
};

//==============================================================================
// Knobs for the chosen band, plus a button to make the whole EQ flat again.
class EqBandCard : public juce::Component
{
public:
    explicit EqBandCard (juce::AudioProcessorValueTreeState& s) : state (s)
    {
        for (int b = 0; b < kNumEqBands; ++b) picker.addItem (juce::String (b + 1) + "  " + kBands[(size_t) b].name, b + 1);
        picker.setTooltip ("Pick a band to change. You can also click its dot on the picture.");
        picker.onChange = [this] { select (picker.getSelectedId() - 1); if (onSelect) onSelect (selected); };
        addAndMakeVisible (picker);

        flat.setTooltip ("Puts every band back to the middle, so the EQ does nothing.");
        flat.onClick = [this]
        {
            for (auto& b : kBands)
                for (const char* id : { b.freqId, b.gainId, b.qId })
                    if (id != nullptr)
                        if (auto* p = state.getParameter (id))
                        {
                            p->beginChangeGesture();
                            p->setValueNotifyingHost (p->getDefaultValue());
                            p->endChangeGesture();
                        }
        };
        addAndMakeVisible (flat);

        for (int b = 0; b < kNumEqBands; ++b)
        {
            const auto& info = kBands[(size_t) b];
            const char* ids[3] = { info.freqId, info.gainId, info.qId };
            for (int k = 0; k < 3; ++k)
            {
                auto* sl = knobs[k].add (new juce::Slider());
                if (ids[k] == nullptr) { attachments[k].add (nullptr); continue; }
                sl->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                sl->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
                sl->onValueChange = [this] { repaint(); };
                addChildComponent (sl);
                attachments[k].add (new juce::AudioProcessorValueTreeState::SliderAttachment (state, ids[k], *sl));
                if (auto* p = state.getParameter (ids[k]))
                    sl->setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            }
        }
        select (2);
    }

    std::function<void (int)> onSelect;

    void select (int band)
    {
        selected = juce::jlimit (0, kNumEqBands - 1, band);
        picker.setSelectedId (selected + 1, juce::dontSendNotification);
        for (int b = 0; b < kNumEqBands; ++b)
            for (int k = 0; k < 3; ++k)
                knobs[k][b]->setVisible (b == selected && attachments[k][b] != nullptr);
        resized();
        repaint();
    }

    void resized() override
    {
        picker.setBounds (16, 42, std::min (220, getWidth() - 130), 34);
        flat.setBounds (getWidth() - 20 - 90, 42, 90, 34);
        int x = 16;
        const int step = (getWidth() - 24) / 3;
        for (int k = 0; k < 3; ++k)
        {
            if (attachments[k][selected] == nullptr) continue;
            knobs[k][selected]->setBounds (x, 88, 52, 52);
            x += step;
        }
    }

    void paint (juce::Graphics& g) override
    {
        drawCard (g, getLocalBounds().toFloat());
        g.setColour (colours::ink);
        g.setFont (font (18.0f, true));
        g.drawText ("Band", 16, 12, 200, 24, juce::Justification::left);

        static const char* names[3] = { "Freq", "Gain", "Width" };
        for (int k = 0; k < 3; ++k)
        {
            if (attachments[k][selected] == nullptr) continue;
            auto& sl = *knobs[k][selected];
            const int tx = sl.getRight() + 4;
            g.setColour (colours::ink);
            g.setFont (font (13.5f, true));
            const int tw = std::min (110, (getWidth() - 24) / 3 - 58);
            g.drawFittedText (names[k], tx, 96, tw, 18, juce::Justification::left, 1, 0.8f);
            g.setColour (colours::pink.darker (0.4f));
            g.setFont (font (15.0f, true));
            g.drawFittedText (sl.getTextFromValue (sl.getValue()), tx, 114, tw, 20, juce::Justification::left, 1, 0.8f);
        }
        g.setColour (colours::mute);
        g.setFont (font (13.5f));
        g.drawFittedText (kBands[(size_t) selected].description, 16, 152, getWidth() - 36, getHeight() - 160,
                          juce::Justification::topLeft, 4, 1.0f);
    }

private:
    juce::AudioProcessorValueTreeState& state;
    juce::ComboBox picker;
    juce::TextButton flat { "Flat" };
    juce::OwnedArray<juce::Slider> knobs[3];
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[3];
    int selected = 2;
};
} // namespace msg::eq
