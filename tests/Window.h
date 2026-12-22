#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Opens and closes a plugin window the same way a DAW does: the plugin is told when its window closes.
struct CloseWindow
{
    void operator() (juce::AudioProcessorEditor* editor) const
    {
        editor->processor.editorBeingDeleted (editor);
        delete editor;
    }
};
using Window = std::unique_ptr<juce::AudioProcessorEditor, CloseWindow>;

inline Window openWindow (juce::AudioProcessor& p) { return Window (p.createEditorAndMakeActive()); }
