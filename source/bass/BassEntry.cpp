#include "bass/BassProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassProcessor(); }
