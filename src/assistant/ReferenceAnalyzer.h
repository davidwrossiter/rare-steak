#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include "TargetProfile.h"

//==============================================================================
/** Derives a TargetProfile from an audio file the user owns — the answer to
    "I have no reference library". We extract numbers (a tonal-balance curve,
    loudness, width, crest), never the audio itself, so analysing a track you own
    is perfectly clean. The Assistant then matches your mix to that profile. */
namespace reference
{
    /** Analyses `file` into `out`. Returns false if the file can't be read. */
    bool analyzeFile (const juce::File& file, TargetProfile& out);
}
