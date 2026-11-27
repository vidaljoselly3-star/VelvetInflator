#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

#include "PluginProcessor.h"

//==============================================================================
// Paleta y utilidades "Velvet"
//==============================================================================
namespace VelvetUI
{
    inline const juce::Colour bgTop      { 0xfff7f1e3 };
    inline const juce::Colour bgBottom   { 0xffb8b4ab };
    inline const juce::Colour cardTop    { 0xfffffbf2 };
    inline const juce::Colour cardBottom { 0xffe9e2d2 };
    inline const juce::Colour outline    { 0xff9a9386 };
    inline const juce::Colour textDark   { 0xff3b362f };
    inline const juce::Colour textMuted  { 0xff7d766a };
    inline const juce::Colour orange     { 0xfff28c28 };
    inline const juce::Colour orangeDark { 0xffc9701a };
    inline const juce::Colour groove     { 0xffcfc8b8 };

    inline juce::Font makeFont (float height, bool bold = false)
    {
        return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
    }
}

//==============================================================================
class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VelvetLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           const juce::Slider::SliderStyle, juce::Slider&) override;

    int getSliderThumbRadius (juce::Slider&) override { return 9; }

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

//==============================================================================
// Medidor vertical simple
//==============================================================================
class MeterBar : public juce::Component
{
public:
    void setLevelDb (float db);
    void paint (juce::Graphics&) override;

private:
    float levelDb = -60.0f;
};

//==============================================================================
// Tarjeta central: barras de parametros + medidores + valores editables (doble clic)
//==============================================================================
class InfoCard : public juce::Component
{
public:
    explicit InfoCard (VelvetInflatorAudioProcessor& p);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshValues();
    void setLevels (float inDb, float outDb);

    static constexpr int numRows = 5;

private:
    void commitText (int row);

    VelvetInflatorAudioProcessor& audioProcessor;
    std::array<juce::Label, numRows> valueLabels;

    float inLevelDb  = -80.0f;
    float outLevelDb = -80.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InfoCard)
};

//==============================================================================
class VelvetInflatorAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit VelvetInflatorAudioProcessorEditor (VelvetInflatorAudioProcessor&);
    ~VelvetInflatorAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider&);
    void setupFader (juce::Slider&);
    void setupCaption (juce::Label&, const juce::String& text);

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    VelvetInflatorAudioProcessor& audioProcessor;
    VelvetLookAndFeel laf;

    InfoCard card;

    juce::Slider driveSlider, effectSlider, curveSlider;
    juce::Slider mixSlider, outputSlider;
    juce::ToggleButton clipButton, bypassButton;
    juce::ComboBox presetBox;

    MeterBar meterIn, meterOut;

    std::array<juce::Label, 7> captions;   // Drive, Effect, Curve, Mix, Output, IN, OUT
    juce::Label footerLabel;

    std::unique_ptr<SliderAttachment> driveAttachment, effectAttachment, curveAttachment,
                                      mixAttachment, outputAttachment;
    std::unique_ptr<ButtonAttachment> clipAttachment, bypassAttachment;

    float inLevel  = 0.0f;
    float outLevel = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetInflatorAudioProcessorEditor)
};
