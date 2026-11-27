#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

//==============================================================================
// Identificadores de parametros (compartidos por procesador, editor y presets)
//==============================================================================
namespace VelvetInflatorParams
{
    inline constexpr const char* drive  = "drive";
    inline constexpr const char* effect = "effect";
    inline constexpr const char* curve  = "curve";
    inline constexpr const char* mix    = "mix";
    inline constexpr const char* output = "output";
    inline constexpr const char* clip   = "clip";
    inline constexpr const char* bypass = "bypass";

    // Propiedad del ValueTree de estado donde se guarda el preset elegido
    inline constexpr const char* presetIndexProperty = "presetIndex";
}

//==============================================================================
// Presets de fabrica
//==============================================================================
namespace VelvetInflatorPresets
{
    struct Preset
    {
        const char* name;
        float drive;    // dB   (-12 .. +24)
        float effect;   // %    (0 .. 100)
        float curve;    // -100 .. +100
        float mix;      // %    (0 .. 100)
        float output;   // dB   (-12 .. +12)
        bool  clip;
    };

    inline const std::array<Preset, 4>& getAll()
    {
        static const std::array<Preset, 4> presets {{
            { "Default (Clean)",    0.0f, 25.0f, -50.0f, 100.0f,  0.0f, false },
            { "Subtle Warmth",      1.5f, 35.0f,  10.0f,  70.0f, -0.5f, false },
            { "Broadcast Density",  3.0f, 65.0f,  25.0f, 100.0f, -3.0f, true  },
            { "Master Punch",       2.0f, 50.0f,  55.0f,  85.0f, -2.0f, true  }
        }};
        return presets;
    }

    inline int getNumPresets() { return (int) getAll().size(); }

    inline void setParameter (juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }

    // Aplica los valores del preset (no toca el boton Bypass)
    inline void apply (juce::AudioProcessorValueTreeState& apvts, int index)
    {
        index = juce::jlimit (0, getNumPresets() - 1, index);
        const auto& p = getAll()[(size_t) index];

        setParameter (apvts, VelvetInflatorParams::drive,  p.drive);
        setParameter (apvts, VelvetInflatorParams::effect, p.effect);
        setParameter (apvts, VelvetInflatorParams::curve,  p.curve);
        setParameter (apvts, VelvetInflatorParams::mix,    p.mix);
        setParameter (apvts, VelvetInflatorParams::output, p.output);
        setParameter (apvts, VelvetInflatorParams::clip,   p.clip ? 1.0f : 0.0f);
    }
}
