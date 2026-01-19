/*
  ==============================================================================

    PluginEditor.cpp
    Implementación: Coordenadas recalculadas desde el centro.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

PureTypeAudioProcessorEditor::PureTypeAudioProcessorEditor(PureTypeAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    // Tamaño de ventana 600x600 (Tu background)
    setSize(600, 600);

    setLookAndFeel(&myLookAndFeel);

    // --- 1. KNOBS ---
    auto setupOrb = [this](juce::Slider& s, juce::String name) {
        s.setName(name);
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f,
            juce::MathConstants<float>::pi * 2.8f, true);
        s.setSliderSnapsToMousePosition(false); // <--- ESTO ES CLAVE
        s.setMouseDragSensitivity(400);
        addAndMakeVisible(s);
        };

    setupOrb(heatSlider, "HEAT");
    setupOrb(focusSlider, "FOCUS");
    setupOrb(airSlider, "AIR");

    // --- 2. FADER ---
    cleanerSlider.setSliderStyle(juce::Slider::LinearVertical);
    cleanerSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    cleanerSlider.setSliderSnapsToMousePosition(false); // <--- AGREGAR ESTO
    cleanerSlider.setMouseDragSensitivity(400);
    addAndMakeVisible(cleanerSlider);

    // --- 3. BOTONES ---
    learnButton.setName("LEARN");
    learnButton.setClickingTogglesState(true);
    addAndMakeVisible(learnButton);

    modernButton.setName("MODERN");
    modernButton.setClickingTogglesState(true);
    addAndMakeVisible(modernButton);

    vintageButton.setName("VINTAGE");
    vintageButton.setClickingTogglesState(true);
    addAndMakeVisible(vintageButton);

    // --- CONEXIONES ---
    heatAttachment = std::make_unique<SliderAttachment>(audioProcessor.apvts, "HEAT", heatSlider);
    focusAttachment = std::make_unique<SliderAttachment>(audioProcessor.apvts, "FOCUS", focusSlider);
    airAttachment = std::make_unique<SliderAttachment>(audioProcessor.apvts, "AIR", airSlider);
    cleanerAttachment = std::make_unique<SliderAttachment>(audioProcessor.apvts, "CLEANER", cleanerSlider);
    learnAttachment = std::make_unique<ButtonAttachment>(audioProcessor.apvts, "LEARN", learnButton);

    // Lógica Exclusiva (Vintage vs Modern)
    bool isVintage = *audioProcessor.apvts.getRawParameterValue("VINTAGE_MODE") > 0.5f;
    if (isVintage) {
        vintageButton.setToggleState(true, juce::dontSendNotification);
        modernButton.setToggleState(false, juce::dontSendNotification);
    }
    else {
        vintageButton.setToggleState(false, juce::dontSendNotification);
        modernButton.setToggleState(true, juce::dontSendNotification);
    }

    modernButton.onClick = [this]() {
        modernButton.setToggleState(true, juce::dontSendNotification);
        vintageButton.setToggleState(false, juce::dontSendNotification);
        auto* param = audioProcessor.apvts.getParameter("VINTAGE_MODE");
        param->setValueNotifyingHost(0.0f);
        };

    vintageButton.onClick = [this]() {
        vintageButton.setToggleState(true, juce::dontSendNotification);
        modernButton.setToggleState(false, juce::dontSendNotification);
        auto* param = audioProcessor.apvts.getParameter("VINTAGE_MODE");
        param->setValueNotifyingHost(1.0f);
        };
}

PureTypeAudioProcessorEditor::~PureTypeAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void PureTypeAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bg = juce::ImageCache::getFromMemory(BinaryData::BACKGROUND_png, BinaryData::BACKGROUND_pngSize);
    if (bg.isValid())
        g.drawImage(bg, getLocalBounds().toFloat());
    else
        g.fillAll(juce::Colours::black);
}

void PureTypeAudioProcessorEditor::resized()
{
    // ======================================================
    //     POSICIONAMIENTO MATEMÁTICO (Centro -> TopLeft)
    // ======================================================
    // Tamaño nuevo: 140x140. Offset: 70px.

    // 1. HEAT KNOB (Centro 131, 183)
    heatSlider.setBounds(61, 113, 140, 140);

    // 2. FOCUS KNOB (Centro 300, 183)
    focusSlider.setBounds(230, 113, 140, 140);

    // 3. AIR KNOB (Centro 469, 183)
    airSlider.setBounds(399, 113, 140, 140);

    // --- EL RESTO SE MANTIENE IGUAL ---

    // 4. CLEANER FADER (X centro 130 - 19.5 offset = 110.5 -> 111)
    cleanerSlider.setBounds(111, 303, 39, 170);

    // 5. BOTÓN MIC / LEARN (Centro 209, 446 - 32.5 offset = 176.5 -> 177)
    learnButton.setBounds(177, 414, 65, 65);

    // 6. BOTÓN MODERN (Centro 366, 437 - 44 offset = 322)
    modernButton.setBounds(322, 393, 88, 89);

    // 7. BOTÓN VINTAGE (Centro 467, 437 - 44 offset = 423)
    vintageButton.setBounds(423, 393, 88, 89);
}