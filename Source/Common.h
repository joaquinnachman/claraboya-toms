#pragma once
#include <juce_core/juce_core.h>

namespace toms
{
    /** Textos con tildes/ñ: siempre pasan por acá (JUCE trata los literales como ASCII). */
    inline juce::String TR (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}
