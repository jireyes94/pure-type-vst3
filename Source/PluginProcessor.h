#pragma once

#include <JuceHeader.h>

class PureTypeAudioProcessor : public juce::AudioProcessor
{
public:
    //==============================================================================
    PureTypeAudioProcessor();
    ~PureTypeAudioProcessor() override;

    //==============================================================================
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    float currentSampleRate = 44100.0f;

    // --- 1. MÓDULO HPF (High Pass Filter Global) ---
    juce::IIRFilter globalHpf[2];

    // --- 2. MÓDULO CLEANER (Smart Expander + Dynamic Filter) ---
    std::atomic<bool> isLearning{ false };
    std::atomic<float> noiseThreshold{ 0.0f };
    int learningCounter = 0;
    int samplesToLearn = 0;

    // Variables para el Cleaner Nuevo
    float cleanerEnvelope[2] = { 0.0f, 0.0f };
    juce::IIRFilter dynNoiseFilter[2];

    // --- 3. MÓDULO HEAT (Analog Modeling - CLÁSICO RESTAURADO) ---
    // Estas son las 3 variables que te faltaban:
    float hpLastInput[2] = { 0.0f, 0.0f };
    float hpLastOutput[2] = { 0.0f, 0.0f };
    float peLastInput[2] = { 0.0f, 0.0f };

    // --- 4. MÓDULO FOCUS (Dynamic Resonance Suppressor - NUEVO) ---
    // Filtros detectores
    juce::IIRFilter mudDetector[2];
    juce::IIRFilter harshDetector[2];
    // Filtros correctores
    juce::IIRFilter mudCutFilter[2];
    juce::IIRFilter harshCutFilter[2];
    // Envolventes
    float mudEnv[2] = { 0.0f, 0.0f };
    float harshEnv[2] = { 0.0f, 0.0f };

    // --- 5. MÓDULO AIR (Static Shelf) ---
    juce::IIRFilter airFilter[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PureTypeAudioProcessor)
};