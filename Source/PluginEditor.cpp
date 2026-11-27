#include "PluginEditor.h"

using namespace VelvetUI;

namespace
{
    const char* const rowIds[InfoCard::numRows] =
    {
        VelvetInflatorParams::drive,
        VelvetInflatorParams::effect,
        VelvetInflatorParams::curve,
        VelvetInflatorParams::mix,
        VelvetInflatorParams::output
    };

    const char* const rowNames[InfoCard::numRows] = { "DRIVE", "EFFECT", "CURVE", "MIX", "OUTPUT" };
    const bool rowBipolar[InfoCard::numRows]      = { false, false, true, false, true };

    constexpr int cardRowTop = 42;
    constexpr int cardRowH   = 22;
    constexpr int cardBarX   = 92;
    constexpr int cardValueW = 98;
    constexpr int cardMargin = 18;

    float dbToProportion (float db)
    {
        return juce::jlimit (0.0f, 1.0f, juce::jmap (db, -60.0f, 0.0f, 0.0f, 1.0f));
    }

    juce::String levelText (float db)
    {
        return db <= -59.9f ? juce::String ("-inf dB") : juce::String (db, 1) + " dB";
    }
}

//==============================================================================
// Look and feel
//==============================================================================
VelvetLookAndFeel::VelvetLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, cardTop);
    setColour (juce::ComboBox::textColourId, textDark);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::arrowColourId, orange);

    setColour (juce::PopupMenu::backgroundColourId, cardTop);
    setColour (juce::PopupMenu::textColourId, textDark);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, orange);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void VelvetLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                          float sliderPos, float startAngle, float endAngle,
                                          juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Pista y arco de valor
    {
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (groove);
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
        const float zeroProp = bipolar ? (float) slider.valueToProportionOfLength (0.0) : 0.0f;
        const float a0 = startAngle + zeroProp * (endAngle - startAngle);
        const float from = juce::jmin (a0, angle);
        const float to   = juce::jmax (a0, angle);

        if (to - from > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, from, to, true);
            g.setColour (orange);
            g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Cuerpo de la perilla
    const float bodyR = radius - 10.0f;

    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR + 3.0f, bodyR * 2.0f, bodyR * 2.0f);

    juce::ColourGradient body (juce::Colour (0xfffffdf7), centre.x - bodyR * 0.4f, centre.y - bodyR * 0.6f,
                               juce::Colour (0xffcfc7b5), centre.x + bodyR * 0.5f, centre.y + bodyR, true);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    g.setColour (outline);
    g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.2f);

    // Indicador
    juce::Path pointer;
    pointer.addRoundedRectangle (-2.0f, -bodyR + 4.0f, 4.0f, bodyR * 0.42f, 2.0f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (orange);
    g.fillPath (pointer);
}

void VelvetLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                          float sliderPos, float minSliderPos, float maxSliderPos,
                                          const juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const float cx = (float) x + (float) width * 0.5f;
    const float top = (float) y + 9.0f;
    const float bottom = (float) (y + height) - 9.0f;
    const float thumbY = juce::jlimit (top, bottom, sliderPos);

    // Ranura
    const juce::Rectangle<float> grooveRect (cx - 3.0f, top, 6.0f, bottom - top);
    g.setColour (groove);
    g.fillRoundedRectangle (grooveRect, 3.0f);
    g.setColour (outline.withAlpha (0.6f));
    g.drawRoundedRectangle (grooveRect, 3.0f, 1.0f);

    // Relleno naranja (desde el centro si es bipolar, desde abajo si no)
    const bool bipolar = slider.getMinimum() < 0.0 && slider.getMaximum() > 0.0;
    const float startY = bipolar ? (top + bottom) * 0.5f : bottom;
    const float fillTop = juce::jmin (startY, thumbY);
    const float fillBottom = juce::jmax (startY, thumbY);

    if (fillBottom - fillTop > 0.5f)
    {
        g.setColour (orange);
        g.fillRoundedRectangle (cx - 3.0f, fillTop, 6.0f, fillBottom - fillTop, 3.0f);
    }

    // Marcas
    g.setColour (textMuted.withAlpha (0.5f));
    for (int i = 0; i <= 4; ++i)
    {
        const float ty = top + (bottom - top) * (float) i / 4.0f;
        g.drawHorizontalLine ((int) ty, cx - (float) width * 0.5f + 2.0f, cx - 8.0f);
    }

    // Tirador
    const juce::Rectangle<float> thumb (cx - 17.0f, thumbY - 8.0f, 34.0f, 16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRoundedRectangle (thumb.translated (0.0f, 2.0f), 5.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffffdf7), 0.0f, thumb.getY(),
                                             juce::Colour (0xffd8d0bf), 0.0f, thumb.getBottom(), false));
    g.fillRoundedRectangle (thumb, 5.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (thumb, 5.0f, 1.2f);

    g.setColour (orange);
    g.fillRoundedRectangle (thumb.getX() + 5.0f, thumb.getCentreY() - 1.0f, thumb.getWidth() - 10.0f, 2.0f, 1.0f);
}

void VelvetLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                          bool highlighted, bool down)
{
    const auto r = button.getLocalBounds().toFloat().reduced (1.0f);
    const float cr = r.getHeight() * 0.5f;
    const bool on = button.getToggleState();

    if (on)
    {
        g.setGradientFill (juce::ColourGradient (orange.brighter (highlighted ? 0.25f : 0.1f), 0.0f, r.getY(),
                                                 orangeDark, 0.0f, r.getBottom(), false));
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffffdf7).darker (down ? 0.1f : 0.0f), 0.0f, r.getY(),
                                                 juce::Colour (0xffd8d0bf), 0.0f, r.getBottom(), false));
    }

    g.fillRoundedRectangle (r, cr);

    g.setColour (on ? orangeDark : outline);
    g.drawRoundedRectangle (r, cr, 1.2f);

    g.setColour (on ? juce::Colours::white : textDark);
    g.setFont (makeFont (12.0f, true));
    g.drawText (button.getButtonText(), r.toNearestInt(), juce::Justification::centred, false);
}

//==============================================================================
// MeterBar
//==============================================================================
void MeterBar::setLevelDb (float db)
{
    db = juce::jlimit (-60.0f, 6.0f, db);

    if (! juce::approximatelyEqual (db, levelDb))
    {
        levelDb = db;
        repaint();
    }
}

void MeterBar::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setColour (groove);
    g.fillRoundedRectangle (b, 3.0f);

    const float prop = dbToProportion (levelDb);
    const float h = (b.getHeight() - 2.0f) * prop;

    if (h > 0.5f)
    {
        const juce::Rectangle<float> fill (b.getX() + 1.0f, b.getBottom() - 1.0f - h, b.getWidth() - 2.0f, h);
        g.setGradientFill (juce::ColourGradient (orange, 0.0f, b.getBottom(),
                                                 levelDb > -0.5f ? juce::Colour (0xffd63a2a) : orangeDark,
                                                 0.0f, b.getY(), false));
        g.fillRoundedRectangle (fill, 2.0f);
    }

    g.setColour (outline.withAlpha (0.35f));
    for (int i = 1; i < 10; ++i)
        g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) i / 10.0f), b.getX() + 1.0f, b.getRight() - 1.0f);

    g.setColour (outline.withAlpha (0.7f));
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
}

//==============================================================================
// InfoCard
//==============================================================================
InfoCard::InfoCard (VelvetInflatorAudioProcessor& p)
    : audioProcessor (p)
{
    for (int i = 0; i < numRows; ++i)
    {
        auto& l = valueLabels[(size_t) i];

        l.setEditable (false, true, false);   // doble clic para escribir
        l.setJustificationType (juce::Justification::centredRight);
        l.setFont (makeFont (14.0f, true));
        l.setBorderSize (juce::BorderSize<int> (0, 4, 0, 4));
        l.setMinimumHorizontalScale (1.0f);
        l.setColour (juce::Label::textColourId, textDark);
        l.setColour (juce::Label::outlineColourId, outline.withAlpha (0.35f));
        l.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::white);
        l.setColour (juce::Label::textWhenEditingColourId, textDark);
        l.setColour (juce::Label::outlineWhenEditingColourId, orange);
        l.onTextChange = [this, i] { commitText (i); };

        addAndMakeVisible (l);
    }

    refreshValues();
}

void InfoCard::commitText (int row)
{
    if (auto* p = audioProcessor.apvts.getParameter (rowIds[row]))
    {
        const float norm = juce::jlimit (0.0f, 1.0f, p->getValueForText (valueLabels[(size_t) row].getText()));

        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }

    refreshValues();
}

void InfoCard::refreshValues()
{
    for (int i = 0; i < numRows; ++i)
    {
        auto& l = valueLabels[(size_t) i];

        if (l.isBeingEdited())
            continue;

        if (auto* p = audioProcessor.apvts.getParameter (rowIds[i]))
            l.setText (p->getCurrentValueAsText(), juce::dontSendNotification);
    }
}

void InfoCard::setLevels (float inDb, float outDb)
{
    inLevelDb = inDb;
    outLevelDb = outDb;
}

void InfoCard::resized()
{
    for (int i = 0; i < numRows; ++i)
        valueLabels[(size_t) i].setBounds (getWidth() - cardMargin - cardValueW,
                                           cardRowTop + i * cardRowH + 1,
                                           cardValueW, cardRowH - 2);
}

void InfoCard::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);

    g.setGradientFill (juce::ColourGradient (cardTop, 0.0f, b.getY(), cardBottom, 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 14.0f);
    g.setColour (outline.withAlpha (0.8f));
    g.drawRoundedRectangle (b, 14.0f, 1.2f);

    // Cabecera
    g.setColour (textDark);
    g.setFont (makeFont (13.0f, true));
    g.drawText ("VELVET INFLATOR", cardMargin, 10, 220, 18, juce::Justification::centredLeft, false);

    g.setColour (textMuted);
    g.setFont (makeFont (11.0f));
    g.drawText ("double-click a value to type it", getWidth() - cardMargin - 230, 10, 230, 18,
                juce::Justification::centredRight, false);

    const int barW = getWidth() - cardBarX - cardValueW - cardMargin - 10;

    // Filas de parametros
    for (int i = 0; i < numRows; ++i)
    {
        const int rowY = cardRowTop + i * cardRowH;

        g.setColour (textMuted);
        g.setFont (makeFont (11.5f, true));
        g.drawText (rowNames[i], cardMargin, rowY, 70, cardRowH, juce::Justification::centredLeft, false);

        const juce::Rectangle<float> bar ((float) cardBarX, (float) rowY + (float) (cardRowH - 8) * 0.5f, (float) barW, 8.0f);
        g.setColour (groove);
        g.fillRoundedRectangle (bar, 4.0f);

        float norm = 0.0f;
        if (auto* p = audioProcessor.apvts.getParameter (rowIds[i]))
            norm = p->getValue();

        const float x0 = rowBipolar[i] ? bar.getCentreX() : bar.getX();
        const float x1 = bar.getX() + bar.getWidth() * norm;
        const float fx = juce::jmin (x0, x1);
        const float fw = std::abs (x1 - x0);

        if (fw > 0.5f)
        {
            g.setColour (orange);
            g.fillRoundedRectangle (fx, bar.getY(), fw, bar.getHeight(), 4.0f);
        }

        if (rowBipolar[i])
        {
            g.setColour (textMuted.withAlpha (0.6f));
            g.drawVerticalLine ((int) bar.getCentreX(), bar.getY() - 2.0f, bar.getBottom() + 2.0f);
        }
    }

    // Separador
    const int sepY = cardRowTop + numRows * cardRowH + 5;
    g.setColour (outline.withAlpha (0.4f));
    g.drawHorizontalLine (sepY, (float) cardMargin, (float) (getWidth() - cardMargin));

    // Medidores de nivel
    const int meterTop = sepY + 6;
    const float levels[2] = { inLevelDb, outLevelDb };
    const char* names[2] = { "IN", "OUT" };

    for (int i = 0; i < 2; ++i)
    {
        const int rowY = meterTop + i * cardRowH;

        g.setColour (textMuted);
        g.setFont (makeFont (11.5f, true));
        g.drawText (names[i], cardMargin, rowY, 70, cardRowH, juce::Justification::centredLeft, false);

        const juce::Rectangle<float> bar ((float) cardBarX, (float) rowY + (float) (cardRowH - 10) * 0.5f, (float) barW, 10.0f);
        g.setColour (groove);
        g.fillRoundedRectangle (bar, 5.0f);

        const float prop = dbToProportion (levels[i]);
        if (prop > 0.002f)
        {
            g.setGradientFill (juce::ColourGradient (orangeDark, bar.getX(), 0.0f,
                                                     levels[i] > -0.5f ? juce::Colour (0xffd63a2a) : orange,
                                                     bar.getRight(), 0.0f, false));
            g.fillRoundedRectangle (bar.getX(), bar.getY(), bar.getWidth() * prop, bar.getHeight(), 5.0f);
        }

        g.setColour (textDark);
        g.setFont (makeFont (13.0f, true));
        g.drawText (levelText (levels[i]), getWidth() - cardMargin - cardValueW, rowY, cardValueW, cardRowH,
                    juce::Justification::centredRight, false);
    }
}

//==============================================================================
// Editor
//==============================================================================
VelvetInflatorAudioProcessorEditor::VelvetInflatorAudioProcessorEditor (VelvetInflatorAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p), card (p)
{
    setLookAndFeel (&laf);
    setResizable (false, false);
    setSize (760, 500);

    addAndMakeVisible (card);

    setupKnob (driveSlider);
    setupKnob (effectSlider);
    setupKnob (curveSlider);
    setupFader (mixSlider);
    setupFader (outputSlider);

    auto& apvts = audioProcessor.apvts;
    driveAttachment  = std::make_unique<SliderAttachment> (apvts, VelvetInflatorParams::drive,  driveSlider);
    effectAttachment = std::make_unique<SliderAttachment> (apvts, VelvetInflatorParams::effect, effectSlider);
    curveAttachment  = std::make_unique<SliderAttachment> (apvts, VelvetInflatorParams::curve,  curveSlider);
    mixAttachment    = std::make_unique<SliderAttachment> (apvts, VelvetInflatorParams::mix,    mixSlider);
    outputAttachment = std::make_unique<SliderAttachment> (apvts, VelvetInflatorParams::output, outputSlider);

    clipButton.setButtonText ("CLIP");
    bypassButton.setButtonText ("BYPASS");
    addAndMakeVisible (clipButton);
    addAndMakeVisible (bypassButton);
    clipAttachment   = std::make_unique<ButtonAttachment> (apvts, VelvetInflatorParams::clip,   clipButton);
    bypassAttachment = std::make_unique<ButtonAttachment> (apvts, VelvetInflatorParams::bypass, bypassButton);

    addAndMakeVisible (meterIn);
    addAndMakeVisible (meterOut);

    // Presets
    for (int i = 0; i < VelvetInflatorPresets::getNumPresets(); ++i)
        presetBox.addItem (VelvetInflatorPresets::getAll()[(size_t) i].name, i + 1);

    presetBox.setSelectedId (audioProcessor.getCurrentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index >= 0)
            audioProcessor.loadPreset (index);
    };
    addAndMakeVisible (presetBox);

    // Textos
    setupCaption (captions[0], "DRIVE");
    setupCaption (captions[1], "EFFECT");
    setupCaption (captions[2], "CURVE");
    setupCaption (captions[3], "MIX");
    setupCaption (captions[4], "OUTPUT");
    setupCaption (captions[5], "IN");
    setupCaption (captions[6], "OUT");

    footerLabel.setJustificationType (juce::Justification::centredLeft);
    footerLabel.setFont (makeFont (11.0f));
    footerLabel.setColour (juce::Label::textColourId, textMuted);
    footerLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (footerLabel);

    startTimerHz (30);
}

VelvetInflatorAudioProcessorEditor::~VelvetInflatorAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetInflatorAudioProcessorEditor::setupKnob (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                           juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (s);
}

void VelvetInflatorAudioProcessorEditor::setupFader (juce::Slider& s)
{
    s.setSliderStyle (juce::Slider::LinearVertical);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (s);
}

void VelvetInflatorAudioProcessorEditor::setupCaption (juce::Label& l, const juce::String& text)
{
    l.setText (text, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (makeFont (12.0f, true));
    l.setColour (juce::Label::textColourId, textDark);
    l.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (l);
}

//==============================================================================
void VelvetInflatorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (textDark);
    g.setFont (makeFont (30.0f, true));
    g.drawText ("VelvetInflator", 24, 10, 320, 36, juce::Justification::centredLeft, false);

    g.setColour (orangeDark);
    g.setFont (makeFont (12.0f, true));
    g.drawText ("VELVET SUITE  |  by Vidal", 26, 45, 320, 18, juce::Justification::centredLeft, false);
}

void VelvetInflatorAudioProcessorEditor::resized()
{
    presetBox.setBounds (getWidth() - 24 - 230, 22, 230, 28);
    card.setBounds (24, 72, 540, 224);

    // Perillas
    juce::Slider* knobs[3] = { &driveSlider, &effectSlider, &curveSlider };
    for (int i = 0; i < 3; ++i)
    {
        const int x = 24 + i * 180;
        knobs[i]->setBounds (x + 20, 308, 140, 120);
        captions[(size_t) i].setBounds (x, 430, 180, 20);
    }

    // Faders con medidor
    mixSlider.setBounds (590, 96, 44, 296);
    meterIn.setBounds (638, 105, 12, 278);
    outputSlider.setBounds (676, 96, 44, 296);
    meterOut.setBounds (724, 105, 12, 278);

    captions[5].setBounds (628, 76, 32, 18);   // IN
    captions[6].setBounds (714, 76, 32, 18);   // OUT
    captions[3].setBounds (590, 398, 62, 18);  // MIX
    captions[4].setBounds (676, 398, 62, 18);  // OUTPUT

    // Botones pastilla
    clipButton.setBounds (590, 436, 62, 26);
    bypassButton.setBounds (668, 436, 68, 26);

    footerLabel.setBounds (24, 468, 500, 20);
}

//==============================================================================
void VelvetInflatorAudioProcessorEditor::timerCallback()
{
    const float inPk  = audioProcessor.inputPeak.exchange (0.0f);
    const float outPk = audioProcessor.outputPeak.exchange (0.0f);

    inLevel  = juce::jmax (inPk,  inLevel  * 0.82f);
    outLevel = juce::jmax (outPk, outLevel * 0.82f);

    const float inDb  = juce::Decibels::gainToDecibels (inLevel,  -80.0f);
    const float outDb = juce::Decibels::gainToDecibels (outLevel, -80.0f);

    meterIn.setLevelDb (inDb);
    meterOut.setLevelDb (outDb);

    card.setLevels (inDb, outDb);
    card.refreshValues();
    card.repaint();

    // Sincroniza el preset mostrado (p. ej. tras cargar un proyecto)
    const int presetId = audioProcessor.getCurrentPresetIndex() + 1;
    if (presetBox.getSelectedId() != presetId)
        presetBox.setSelectedId (presetId, juce::dontSendNotification);

    footerLabel.setText ("Oversampling x2  |  Latency " + juce::String (audioProcessor.getLatencySamples())
                           + " samples  |  Stereo",
                         juce::dontSendNotification);
}
