#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace msg
{
// After loading a project, make every parameter match the saved value exactly.
// JUCE skips a switch or list that is part way between two steps (like 0.4 on an on/off
// switch) because it already rounds to the saved value. This puts it right on the step.
inline void snapParametersToState (juce::AudioProcessorValueTreeState& apvts)
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (auto* raw = apvts.getRawParameterValue (rp->getParameterID()))
            {
                const float want = rp->convertTo0to1 (raw->load());
                if (std::abs (rp->getValue() - want) > 1.0e-6f)
                    rp->setValueNotifyingHost (want);
            }
}
} // namespace msg
