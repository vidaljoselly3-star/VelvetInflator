#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

#include "VelvetInflatorPresets.h"

//==============================================================================
class VelvetInflatorAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetInflatorAudioProcessor();
    ~VelvetInflatorAudioProcessor() override = default;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==========================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Presets: el indice elegido se guarda dentro del estado del proyecto
    void loadPreset (int index);
    int  getCurrentPresetIndex() const;

    juce::AudioProcessorValueTreeState apvts;

    // Picos (lineales) leidos y puestos a cero por la GUI
    std::atomic<float> inputPeak  { 0.0f };
    std::atomic<float> outputPeak { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void processChunk (juce::dsp::AudioBlock<float> chunk);

    static float softClip (float x) noexcept;
    static void  updatePeak (std::atomic<float>& target, float value) noexcept;

    //==========================================================================
    juce::dsp::Oversampling<float> oversampling;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 1024 };
    juce::AudioBuffer<float> dryBuffer;

    // Suavizados en la frecuencia sobremuestreada (x2)
    juce::SmoothedValue<float> driveSmooth, effectSmooth, curveSmooth;
    // Suavizados en la frecuencia normal
    juce::SmoothedValue<float> mixSmooth, outputSmooth, bypassSmooth;

    std::atomic<float>* driveParam  = nullptr;
    std::atomic<float>* effectParam = nullptr;
    std::atomic<float>* curveParam  = nullptr;
    std::atomic<float>* mixParam    = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* clipParam   = nullptr;
    std::atomic<float>* bypassParam = nullptr;

    bool clipOn = false;

    float dcX[2] { 0.0f, 0.0f };
    float dcY[2] { 0.0f, 0.0f };
    float dcR = 0.999f;

    int latencySamples = 0;
    int maxBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetInflatorAudioProcessor)
};
