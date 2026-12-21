#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

// Records the double (never your main voice) to a WAV file while the song plays.
// The finished file starts at the very beginning of the song, so it lines up when you
// drop it at bar 1 of a new track.
namespace msg::doubler
{
class Capture : private juce::Timer
{
public:
    enum class State { idle, waiting, recording, finishing, ready, failed };

    Capture() { thread.startThread(); }
    ~Capture() override
    {
        stopTimer();
        closeWriter();
        thread.stopThread (2000);
        if (finisher.joinable()) finisher.join();
    }

    // Folder the finished doubles go in.
    static juce::File folder()
    {
        return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("MSG Doubles");
    }

    //---------------------------------------------------------------- message thread
    bool start (double sampleRate, int latencySamples)
    {
        if (state.load() == State::recording || state.load() == State::finishing) return false;
        closeWriter();
        sr = sampleRate;
        latency = latencySamples;
        temp = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getNonexistentChildFile ("msg-double-take", ".wav", false);
        std::unique_ptr<juce::OutputStream> os (temp.createOutputStream());
        if (os == nullptr) { state = State::failed; return false; }
        juce::WavAudioFormat wav;
        auto options = juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
        auto writer = wav.createWriterFor (os, options);
        if (writer == nullptr) { state = State::failed; return false; }
        {
            const juce::SpinLock::ScopedLockType lock (writerLock);
            threaded = std::make_unique<juce::AudioFormatWriter::ThreadedWriter> (writer.release(), thread, 1 << 17);
        }
        startPosition = -1;
        recordedSamples = 0;
        state = State::waiting;
        startTimerHz (10);
        return true;
    }

    // Stops recording now (also happens by itself when the song stops).
    void stop()
    {
        if (state.load() == State::waiting) { closeWriter(); temp.deleteFile(); state = State::idle; return; }
        if (state.load() == State::recording) finish();
    }

    State getState() const { return state.load(); }
    double secondsRecorded() const { return (double) recordedSamples.load() / sr; }
    juce::File getResult() const { const juce::SpinLock::ScopedLockType l (resultLock); return result; }

    // For tests: wait until the file is ready.
    bool waitUntilDone (int timeoutMs)
    {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
        while (juce::Time::getMillisecondCounter() < end)
        {
            if (state.load() == State::recording && stopRequested.load()) finish();
            if (state.load() == State::ready || state.load() == State::failed) return state.load() == State::ready;
            juce::Thread::sleep (10);
        }
        return false;
    }

    //---------------------------------------------------------------- audio thread
    void process (const float* const* channels, int numSamples, bool playing, juce::int64 timelineSample, bool hasTimeline)
    {
        const auto s = state.load();
        if (s == State::waiting && playing)
        {
            startPosition = hasTimeline ? timelineSample : 0;
            state = State::recording;
        }
        else if (s == State::recording && ! playing)
        {
            stopRequested = true;
            return;
        }
        if (state.load() != State::recording || stopRequested.load()) return;

        const juce::SpinLock::ScopedTryLockType lock (writerLock);
        if (lock.isLocked() && threaded != nullptr)
        {
            threaded->write (channels, numSamples);
            recordedSamples += numSamples;
        }
    }

private:
    void timerCallback() override
    {
        if (state.load() == State::recording && stopRequested.load()) finish();
        if (state.load() == State::idle || state.load() == State::ready || state.load() == State::failed) stopTimer();
    }

    void closeWriter()
    {
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> old;
        {
            const juce::SpinLock::ScopedLockType lock (writerLock);
            old = std::move (threaded);
        }
        old.reset(); // flushes and closes the file
    }

    void finish()
    {
        state = State::finishing;
        stopRequested = false;
        closeWriter();
        if (finisher.joinable()) finisher.join();
        const auto pad = startPosition - (juce::int64) latency;
        finisher = std::thread ([this, pad]
        {
            const bool ok = makeFinalFile (pad);
            state = ok ? State::ready : State::failed;
        });
    }

    // Copies the take into the final file, with silence in front so it starts at the song start.
    bool makeFinalFile (juce::int64 pad)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (temp));
        if (reader == nullptr) return false;

        folder().createDirectory();
        const auto out = folder().getNonexistentChildFile (
            "Double " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav", false);
        std::unique_ptr<juce::OutputStream> os (out.createOutputStream());
        if (os == nullptr) return false;
        juce::WavAudioFormat wav;
        auto options = juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24);
        auto writer = wav.createWriterFor (os, options);
        if (writer == nullptr) return false;

        const int chunk = 8192;
        juce::AudioBuffer<float> buf (2, chunk);
        if (pad > 0)
        {
            buf.clear();
            for (juce::int64 done = 0; done < pad; done += chunk)
                writer->writeFromAudioSampleBuffer (buf, 0, (int) std::min<juce::int64> (chunk, pad - done));
        }
        const juce::int64 skip = pad < 0 ? -pad : 0;
        for (juce::int64 pos = skip; pos < reader->lengthInSamples; pos += chunk)
        {
            const int n = (int) std::min<juce::int64> (chunk, reader->lengthInSamples - pos);
            reader->read (&buf, 0, n, pos, true, true);
            writer->writeFromAudioSampleBuffer (buf, 0, n);
        }
        writer.reset();
        reader.reset();
        temp.deleteFile();
        const juce::SpinLock::ScopedLockType l (resultLock);
        result = out;
        return true;
    }

    juce::TimeSliceThread thread { "MSG double writer" };
    juce::SpinLock writerLock, resultLock;
    std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> threaded;
    std::atomic<State> state { State::idle };
    std::atomic<bool> stopRequested { false };
    std::atomic<juce::int64> recordedSamples { 0 };
    juce::int64 startPosition = -1;
    int latency = 0;
    double sr = 44100.0;
    juce::File temp, result;
    std::thread finisher;
};
} // namespace msg::doubler
