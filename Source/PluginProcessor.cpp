#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
namespace
{
    float parseNumber (const juce::String& text)
    {
        return text.retainCharacters ("0123456789.-+").getFloatValue();
    }

    juce::String signedText (float v, int decimals, const juce::String& suffix)
    {
        if (std::abs (v) < 0.05f)
            v = 0.0f;

        return (v > 0.0f ? juce::String ("+") : juce::String()) + juce::String (v, decimals) + suffix;
    }

    juce::String dbText (float v)      { return signedText (v, 1, " dB"); }
    juce::String percentText (float v) { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String curveText (float v)   { return signedText (v, 0, {}); }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VelvetInflatorAudioProcessor::createParameterLayout()
{
    using APF  = juce::AudioParameterFloat;
    using Attr = juce::AudioParameterFloatAttributes;
    using juce::ParameterID;
    using juce::NormalisableRange;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APF> (
        ParameterID { VelvetInflatorParams::drive, 1 }, "Input / Drive",
        NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f,
        Attr().withLabel ("dB")
              .withStringFromValueFunction ([] (float v, int) { return dbText (v); })
              .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (-12.0f, 24.0f, parseNumber (t)); })));

    layout.add (std::make_unique<APF> (
        ParameterID { VelvetInflatorParams::effect, 1 }, "Effect / Inflate",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 25.0f,
        Attr().withLabel ("%")
              .withStringFromValueFunction ([] (float v, int) { return percentText (v); })
              .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (0.0f, 100.0f, parseNumber (t)); })));

    layout.add (std::make_unique<APF> (
        ParameterID { VelvetInflatorParams::curve, 1 }, "Curve / Character",
        NormalisableRange<float> (-100.0f, 100.0f, 1.0f), -50.0f,
        Attr().withStringFromValueFunction ([] (float v, int) { return curveText (v); })
              .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (-100.0f, 100.0f, parseNumber (t)); })));

    layout.add (std::make_unique<APF> (
        ParameterID { VelvetInflatorParams::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        Attr().withLabel ("%")
              .withStringFromValueFunction ([] (float v, int) { return percentText (v); })
              .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (0.0f, 100.0f, parseNumber (t)); })));

    layout.add (std::make_unique<APF> (
        ParameterID { VelvetInflatorParams::output, 1 }, "Output Trim",
        NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f,
        Attr().withLabel ("dB")
              .withStringFromValueFunction ([] (float v, int) { return dbText (v); })
              .withValueFromStringFunction ([] (const juce::String& t) { return juce::jlimit (-12.0f, 12.0f, parseNumber (t)); })));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        ParameterID { VelvetInflatorParams::clip, 1 }, "Clip", false));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        ParameterID { VelvetInflatorParams::bypass, 1 }, "Bypass", false));

    return layout;
}

//==============================================================================
VelvetInflatorAudioProcessor::VelvetInflatorAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VelvetInflatorState", createParameterLayout()),
      oversampling (2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true)
{
    driveParam  = apvts.getRawParameterValue (VelvetInflatorParams::drive);
    effectParam = apvts.getRawParameterValue (VelvetInflatorParams::effect);
    curveParam  = apvts.getRawParameterValue (VelvetInflatorParams::curve);
    mixParam    = apvts.getRawParameterValue (VelvetInflatorParams::mix);
    outputParam = apvts.getRawParameterValue (VelvetInflatorParams::output);
    clipParam   = apvts.getRawParameterValue (VelvetInflatorParams::clip);
    bypassParam = apvts.getRawParameterValue (VelvetInflatorParams::bypass);
}

//==============================================================================
bool VelvetInflatorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void VelvetInflatorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlockSize = juce::jmax (1, samplesPerBlock);

    // Sobremuestreo x2 y latencia exacta (entera) reportada al host
    oversampling.initProcessing ((size_t) maxBlockSize);
    oversampling.reset();

    latencySamples = juce::roundToInt (std::ceil (oversampling.getLatencyInSamples()));
    setLatencySamples (latencySamples);

    // Retardo de la senal seca para compensar la latencia del sobremuestreo
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, 2 };
    dryDelay.prepare (spec);
    dryDelay.reset();
    dryDelay.setDelay ((float) latencySamples);

    dryBuffer.setSize (2, maxBlockSize, false, true, false);

    const double osRate = sampleRate * 2.0;
    const double rampSeconds = 0.03;

    driveSmooth.reset  (osRate, rampSeconds);
    effectSmooth.reset (osRate, rampSeconds);
    curveSmooth.reset  (osRate, rampSeconds);
    mixSmooth.reset    (sampleRate, rampSeconds);
    outputSmooth.reset (sampleRate, rampSeconds);
    bypassSmooth.reset (sampleRate, 0.02);

    driveSmooth.setCurrentAndTargetValue  (juce::Decibels::decibelsToGain (driveParam->load()));
    effectSmooth.setCurrentAndTargetValue (effectParam->load() * 0.01f);
    curveSmooth.setCurrentAndTargetValue  (curveParam->load() * 0.01f);
    mixSmooth.setCurrentAndTargetValue    (mixParam->load() * 0.01f);
    outputSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassSmooth.setCurrentAndTargetValue (bypassParam->load() > 0.5f ? 1.0f : 0.0f);

    // Bloqueador de continua (5 Hz) para el camino saturado
    dcR = 1.0f - (juce::MathConstants<float>::twoPi * 5.0f / (float) osRate);
    for (int ch = 0; ch < 2; ++ch)
    {
        dcX[ch] = 0.0f;
        dcY[ch] = 0.0f;
    }

    inputPeak.store (0.0f);
    outputPeak.store (0.0f);
}

void VelvetInflatorAudioProcessor::releaseResources()
{
}

//==============================================================================
float VelvetInflatorAudioProcessor::softClip (float x) noexcept
{
    constexpr float threshold = 0.8f;
    const float a = std::abs (x);

    if (a <= threshold)
        return x;

    const float knee = 1.0f - threshold;
    const float y = threshold + knee * std::tanh ((a - threshold) / knee);
    return x < 0.0f ? -y : y;
}

void VelvetInflatorAudioProcessor::updatePeak (std::atomic<float>& target, float value) noexcept
{
    if (value > target.load())
        target.store (value);
}

//==============================================================================
void VelvetInflatorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    if (buffer.getNumChannels() < 2 || numSamples <= 0)
        return;

    driveSmooth.setTargetValue  (juce::Decibels::decibelsToGain (driveParam->load()));
    effectSmooth.setTargetValue (effectParam->load() * 0.01f);
    curveSmooth.setTargetValue  (curveParam->load() * 0.01f);
    mixSmooth.setTargetValue    (mixParam->load() * 0.01f);
    outputSmooth.setTargetValue (juce::Decibels::decibelsToGain (outputParam->load()));
    bypassSmooth.setTargetValue (bypassParam->load() > 0.5f ? 1.0f : 0.0f);
    clipOn = clipParam->load() > 0.5f;

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 2, (size_t) numSamples);

    int pos = 0;
    while (pos < numSamples)
    {
        const int n = juce::jmin (maxBlockSize, numSamples - pos);
        processChunk (block.getSubBlock ((size_t) pos, (size_t) n));
        pos += n;
    }
}

void VelvetInflatorAudioProcessor::processChunk (juce::dsp::AudioBlock<float> chunk)
{
    const int n = (int) chunk.getNumSamples();

    float* data[2] = { chunk.getChannelPointer (0), chunk.getChannelPointer (1) };
    float* dry[2]  = { dryBuffer.getWritePointer (0), dryBuffer.getWritePointer (1) };

    // Medidor de entrada + copia de la senal seca con la latencia compensada
    float inPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = data[ch][i];
            inPeak = juce::jmax (inPeak, std::abs (x));

            dryDelay.pushSample (ch, x);
            dry[ch][i] = dryDelay.popSample (ch);
        }
    }
    updatePeak (inputPeak, inPeak);

    // ---- Saturacion / inflado con sobremuestreo x2 ---------------------------
    juce::dsp::ProcessContextReplacing<float> context (chunk);
    auto& up = oversampling.processSamplesUp (context.getInputBlock());

    const int nUp = (int) up.getNumSamples();
    float* upData[2] = { up.getChannelPointer (0), up.getChannelPointer (1) };

    for (int i = 0; i < nUp; ++i)
    {
        const float g = driveSmooth.getNextValue();     // ganancia lineal de entrada
        const float e = effectSmooth.getNextValue();    // 0..1
        const float c = curveSmooth.getNextValue();     // -1..1

        // Curve: de redondeada/limpia (k bajo) a agresiva/caliente (k alto + sesgo asimetrico)
        const float t    = 0.5f * (c + 1.0f);
        const float k    = 1.0f + 1.8f * t;
        const float bias = 0.12f * juce::jmax (0.0f, c);
        const float t0   = std::tanh (k * bias);
        const float norm = 1.0f / juce::jmax (1.0e-4f, std::tanh (k * (1.0f + bias)) - t0);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = upData[ch][i] * g;

            // Waveshaper normalizado: sube el nivel bajo/medio (densidad) y mantiene el pico en ~0 dBFS
            const float shaped = (std::tanh (k * (x + bias)) - t0) * norm;

            const float dc = shaped - dcX[ch] + dcR * dcY[ch];
            dcX[ch] = shaped;
            dcY[ch] = dc;

            float y = x * (1.0f - e) + dc * e;   // Effect: procesado en paralelo

            if (clipOn)
                y = softClip (y);

            upData[ch][i] = y;
        }
    }

    oversampling.processSamplesDown (context.getOutputBlock());

    // ---- Mezcla paralela, Output Trim, Bypass y medidor de salida ------------
    float outPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float m  = mixSmooth.getNextValue();
        const float og = outputSmooth.getNextValue();
        const float bp = bypassSmooth.getNextValue();

        for (int ch = 0; ch < 2; ++ch)
        {
            const float d = dry[ch][i];
            const float w = data[ch][i];

            float o = (d * (1.0f - m) + w * m) * og;
            o = o * (1.0f - bp) + d * bp;

            data[ch][i] = o;
            outPeak = juce::jmax (outPeak, std::abs (o));
        }
    }
    updatePeak (outputPeak, outPeak);
}

//==============================================================================
void VelvetInflatorAudioProcessor::loadPreset (int index)
{
    index = juce::jlimit (0, VelvetInflatorPresets::getNumPresets() - 1, index);

    VelvetInflatorPresets::apply (apvts, index);
    apvts.state.setProperty (VelvetInflatorParams::presetIndexProperty, index, nullptr);
}

int VelvetInflatorAudioProcessor::getCurrentPresetIndex() const
{
    const int index = (int) apvts.state.getProperty (VelvetInflatorParams::presetIndexProperty, 0);
    return juce::jlimit (0, VelvetInflatorPresets::getNumPresets() - 1, index);
}

//==============================================================================
void VelvetInflatorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetInflatorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessorEditor* VelvetInflatorAudioProcessor::createEditor()
{
    return new VelvetInflatorAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetInflatorAudioProcessor();
}
