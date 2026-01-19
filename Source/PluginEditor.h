/*
  ==============================================================================

    PluginEditor.h
    Diseño Visual: IMÁGENES PNG (Filmstrips & Assets)
    Coordenadas: CENTRADAS (Recalculadas)

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

// ==============================================================================
//  PURE TYPE LOOK AND FEEL
// ==============================================================================
class PureTypeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PureTypeLookAndFeel()
    {
        setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    }

    // --- 1. DIBUJO DE KNOBS (HEAT, FOCUS, AIR) ---
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
        const float rotaryStartAngle, const float rotaryEndAngle, juce::Slider& slider) override
    {
        juce::Image filmStrip;

        // Cargar imagen según el nombre del slider
        if (slider.getName() == "HEAT")
            filmStrip = juce::ImageCache::getFromMemory(BinaryData::HEAT_png, BinaryData::HEAT_pngSize);
        else if (slider.getName() == "FOCUS")
            filmStrip = juce::ImageCache::getFromMemory(BinaryData::FOCUS_png, BinaryData::FOCUS_pngSize);
        else if (slider.getName() == "AIR")
            filmStrip = juce::ImageCache::getFromMemory(BinaryData::AIR_png, BinaryData::AIR_pngSize);

        if (filmStrip.isValid())
        {
            const int numFrames = 128;
            
            // Calculamos el alto de cada cuadro dinámicamente (Alto total / 128)
            int frameHeight = filmStrip.getHeight() / numFrames; 
            int frameWidth = filmStrip.getWidth();

            int frameIndex = (int)(sliderPos * (numFrames - 1));
            frameIndex = juce::jlimit(0, numFrames - 1, frameIndex);

            int srcY = frameIndex * frameHeight;

            g.drawImage(filmStrip,
                0, 0, width, height,           // Destino
                0, srcY, frameWidth, frameHeight); // Origen
        }
    }

    // --- 2. DIBUJO DE FADER (CLEANER) ---
    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
        float sliderPos, float minSliderPos, float maxSliderPos,
        const juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        auto faderImg = juce::ImageCache::getFromMemory(BinaryData::FADER_png, BinaryData::FADER_pngSize);

        if (faderImg.isValid())
        {
            // Calculamos valor 0.0 a 1.0
            double min = slider.getMinimum();
            double max = slider.getMaximum();
            double range = max - min;

            float relVal = 0.0f;
            if (range > 0.0) relVal = (float)((slider.getValue() - min) / range);

            // LOGICA VERTICAL EXACTA:
            // Recorrido total = 70px (Desde Y=423 hasta Y=353)
            // Cuando relVal = 1.0 (Máximo), el offset Y debe ser 0.
            // Cuando relVal = 0.0 (Mínimo), el offset Y debe ser 70.

            float yPos = 70.0f * (1.0f - relVal);

            g.drawImageAt(faderImg, 0, (int)yPos);
        }
    }

    // --- 3. DIBUJO DE BOTONES (2 ESTADOS) ---
    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
        bool isMouseOverButton, bool isButtonDown) override
    {
        juce::Image btnImg;

        if (button.getName() == "LEARN")
            btnImg = juce::ImageCache::getFromMemory(BinaryData::BTN_REC_png, BinaryData::BTN_REC_pngSize);
        else if (button.getName() == "MODERN")
            btnImg = juce::ImageCache::getFromMemory(BinaryData::BTN_MODERN_png, BinaryData::BTN_MODERN_pngSize);
        else if (button.getName() == "VINTAGE")
            btnImg = juce::ImageCache::getFromMemory(BinaryData::BTN_VINTAGE_png, BinaryData::BTN_VINTAGE_pngSize);

        if (btnImg.isValid())
        {
            bool isOn = button.getToggleState();

            // La imagen contiene 2 estados verticales.
            // Altura total / 2 = Altura de un botón.
            int frameHeight = btnImg.getHeight() / 2;
            int frameWidth = btnImg.getWidth();

            // Estado OFF (Arriba) vs ON (Abajo)
            int srcY = isOn ? frameHeight : 0;

            g.drawImage(btnImg,
                0, 0, button.getWidth(), button.getHeight(),
                0, srcY, frameWidth, frameHeight);
        }
    }

    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {}
};

class PureTypeAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    PureTypeAudioProcessorEditor(PureTypeAudioProcessor&);
    ~PureTypeAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    PureTypeAudioProcessor& audioProcessor;

    juce::Slider heatSlider, focusSlider, airSlider;
    juce::Slider cleanerSlider;
    juce::TextButton learnButton;
    juce::TextButton modernButton, vintageButton;

    PureTypeLookAndFeel myLookAndFeel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> heatAttachment;
    std::unique_ptr<SliderAttachment> focusAttachment;
    std::unique_ptr<SliderAttachment> airAttachment;
    std::unique_ptr<SliderAttachment> cleanerAttachment;
    std::unique_ptr<ButtonAttachment> learnAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PureTypeAudioProcessorEditor)
};