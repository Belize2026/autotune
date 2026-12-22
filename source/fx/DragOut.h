#pragma once
#include "fx/Fx.h"
#include "msg/Theme.h"

namespace msg::fx
{
// A button you drag into your DAW. A plain click saves the file instead.
class DragButton : public juce::TextButton
{
public:
    DragButton (const juce::String& name, const juce::String& help, std::function<juce::File()> make) : TextButton (name), makeFile (std::move (make))
    {
        setTooltip (help + " Drag it into your song, or click to save it.");
        onClick = [this] { if (! dragging) saveAs(); };
    }
    void mouseDown (const juce::MouseEvent& e) override { dragging = false; TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 8) return;
        dragging = true;
        const auto f = makeFile();
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
private:
    void saveAs()
    {
        const auto f = makeFile();
        if (! f.existsAsFile()) return;
        chooser = std::make_unique<juce::FileChooser> ("Save", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (f.getFileName()), "*" + f.getFileExtension());
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [f] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) f.copyFileTo (c.getResult()); });
    }
    std::function<juce::File()> makeFile;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragging = false;
};

// Files made for dragging live in the temp folder, one folder per plugin.
inline juce::File dragFile (const juce::String& name)
{
    auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MSG");
    folder.createDirectory();
    return folder.getChildFile (juce::File::createLegalFileName (name));
}

inline juce::File writeWavFile (const juce::AudioBuffer<float>& b, double rate, const juce::File& f)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os = f.createOutputStream();
    if (os == nullptr) return {};
    auto w = juce::WavAudioFormat().createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (b.getNumChannels()).withBitsPerSample (24));
    if (w == nullptr || ! w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples())) return {};
    return f;
}

inline juce::File writeMidiFile (juce::MidiFile& m, const juce::File& f)
{
    f.deleteFile();
    auto os = f.createOutputStream();
    if (os == nullptr || ! m.writeTo (*os)) return {};
    return f;
}

// Plays an engine into a buffer, for dragging audio out. The tail is kept short so it loops well.
inline juce::AudioBuffer<float> renderEngine (Engine& e, const std::vector<float>& values, double bpm, double beats, double rate = 48000.0)
{
    e.sr = rate;
    e.prepare (rate);
    const int lat = e.latency(), n = (int) std::round (beats * 60.0 / bpm * rate);
    juce::AudioBuffer<float> all (2, n + lat + Engine::kChunk);
    all.clear();
    Transport t;
    t.bpm = bpm; t.beatsPerSample = bpm / (60.0 * rate); t.playing = true;
    for (int s = 0; s < n + lat; s += Engine::kChunk)
    {
        e.process (all.getWritePointer (0, s), all.getWritePointer (1, s), Engine::kChunk, values.data(), t);
        t.ppq += t.beatsPerSample * Engine::kChunk;
    }
    juce::AudioBuffer<float> out (2, n);
    for (int c = 0; c < 2; ++c) out.copyFrom (c, 0, all, c, lat, n);
    return out;
}

inline std::vector<float> valuesOf (FxProcessor& p)
{
    std::vector<float> v;
    for (auto& q : p.info.params) v.push_back (p.apvts.getRawParameterValue (q.id)->load());
    return v;
}
} // namespace msg::fx
