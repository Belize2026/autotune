#include "doubler/DoublerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DoublerProcessor(); }
