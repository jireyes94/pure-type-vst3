#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PureTypeAudioProcessor::PureTypeAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    ),
    apvts(*this, nullptr, "Parameters", createParameterLayout())
#endif
{
    currentSampleRate = 44100.0f;
    samplesToLearn = (int)(currentSampleRate * 3.0);
}

PureTypeAudioProcessor::~PureTypeAudioProcessor()
{
}

juce::AudioProcessorValueTreeState::ParameterLayout PureTypeAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Perillas Principales
    layout.add(std::make_unique<juce::AudioParameterFloat>("HEAT", "Heat", 0.0f, 100.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("FOCUS", "Focus", 0.0f, 100.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>("AIR", "Air", 0.0f, 100.0f, 0.0f));

    // Módulos Extra
    layout.add(std::make_unique<juce::AudioParameterFloat>("CLEANER", "Cleaner", 0.0f, 100.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>("VINTAGE_MODE", "Vintage Mode", false));
    layout.add(std::make_unique<juce::AudioParameterBool>("LEARN", "Learn", false));

    // Selector HPF (Off, 80, 90, 100)
    layout.add(std::make_unique<juce::AudioParameterChoice>("HPF_CUT", "HPF Cut",
        juce::StringArray{ "OFF", "80Hz", "90Hz", "100Hz" }, 0));

    return layout;
}

const juce::String PureTypeAudioProcessor::getName() const { return JucePlugin_Name; }
bool PureTypeAudioProcessor::acceptsMidi() const { return false; }
bool PureTypeAudioProcessor::producesMidi() const { return false; }
bool PureTypeAudioProcessor::isMidiEffect() const { return false; }
double PureTypeAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int PureTypeAudioProcessor::getNumPrograms() { return 1; }
int PureTypeAudioProcessor::getCurrentProgram() { return 0; }
void PureTypeAudioProcessor::setCurrentProgram(int index) {}
const juce::String PureTypeAudioProcessor::getProgramName(int index) { return {}; }
void PureTypeAudioProcessor::changeProgramName(int index, const juce::String& newName) {}

//==============================================================================
void PureTypeAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    samplesToLearn = (int)(sampleRate * 3.0);

    // Resetear filtros
    for (int i = 0; i < 2; ++i)
    {
        globalHpf[i].reset();

        // Variables HEAT (Clásico)
        hpLastInput[i] = 0.0f;
        hpLastOutput[i] = 0.0f;
        peLastInput[i] = 0.0f;

        // Variables CLEANER (Nuevo)
        dynNoiseFilter[i].reset();
        cleanerEnvelope[i] = 0.0f;

        // Variables FOCUS (Nuevo)
        mudDetector[i].reset();
        harshDetector[i].reset();
        mudCutFilter[i].reset();
        harshCutFilter[i].reset();
        mudEnv[i] = 0.0f;
        harshEnv[i] = 0.0f;

        airFilter[i].reset();
    }
}

void PureTypeAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PureTypeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    return true;
}
#endif

//==============================================================================
void PureTypeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // 1. LECTURA DE PARÁMETROS
    float heatParam = *apvts.getRawParameterValue("HEAT");
    float focusParam = *apvts.getRawParameterValue("FOCUS");
    float airParam = *apvts.getRawParameterValue("AIR");
    float cleanerParam = *apvts.getRawParameterValue("CLEANER");
    bool isVintageMode = *apvts.getRawParameterValue("VINTAGE_MODE") > 0.5f;
    bool learnButtonState = *apvts.getRawParameterValue("LEARN") > 0.5f;
    int hpfIndex = (int)*apvts.getRawParameterValue("HPF_CUT");

    // --- LÓGICA LEARN (INTACTA) ---
    if (learnButtonState)
    {
        if (!isLearning) { isLearning = true; learningCounter = 0; noiseThreshold = 0.0f; }
        if (learningCounter < samplesToLearn) {
            float currentMagnitude = buffer.getMagnitude(0, buffer.getNumSamples());
            if (currentMagnitude > noiseThreshold) noiseThreshold = currentMagnitude * 2.0f;
            learningCounter += buffer.getNumSamples();
        }
        else {
            if (auto* param = apvts.getParameter("LEARN")) param->setValueNotifyingHost(0.0f);
        }
    }
    else {
        isLearning = false;
    }

    // --- PREPARACIÓN DE FILTROS ---

    // A. HPF GLOBAL
    if (hpfIndex > 0) {
        float hpfFreq = (hpfIndex == 1) ? 80.0f : (hpfIndex == 2) ? 90.0f : 100.0f;
        auto hpfCoeffs = juce::IIRCoefficients::makeHighPass(currentSampleRate, hpfFreq);
        for (int i = 0; i < 2; ++i) globalHpf[i].setCoefficients(hpfCoeffs);
    }

    // B. FOCUS DETECTORS (Para el sistema nuevo Dinámico)
    auto mudDetectCoeffs = juce::IIRCoefficients::makeBandPass(currentSampleRate, 350.0f, 1.0f);
    auto harshDetectCoeffs = juce::IIRCoefficients::makeBandPass(currentSampleRate, 3500.0f, 1.0f);
    for (int i = 0; i < 2; ++i) {
        mudDetector[i].setCoefficients(mudDetectCoeffs);
        harshDetector[i].setCoefficients(harshDetectCoeffs);
    }

    // C. AIR FILTER (Static High Shelf - Intacto)
    float airGainDB = (airParam / 100.0f) * 9.0f;
    auto airCoeffs = juce::IIRCoefficients::makeHighShelf(currentSampleRate, 12000.0f, 0.6f, juce::Decibels::decibelsToGain(airGainDB));
    for (int i = 0; i < 2; ++i) airFilter[i].setCoefficients(airCoeffs);


    // --- VARIABLES PARA HEAT (RESTORED CLASSIC LOGIC) ---
    float drive, bias, saturationMix;
    if (isVintageMode)
    {
        bias = 0.35f; // Asimétrico (Tubo/Vintage)
        drive = 1.0f + (heatParam / 100.0f * 1.0f);
        saturationMix = (heatParam / 100.0f) * 0.35f;
    }
    else
    {
        bias = 0.05f; // Casi simétrico (Moderno/Limpio)
        drive = 1.0f + (heatParam / 100.0f * 1.5f);
        saturationMix = (heatParam / 100.0f) * 0.40f;
    }

    // --- PROCESAMIENTO ---
    for (int channel = 0; channel < totalNumInputChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);

        // HPF Global
        if (hpfIndex > 0) globalHpf[channel].processSamples(channelData, buffer.getNumSamples());

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float in = channelData[sample];
            float out = in;

            // =================================================================
            // 1. SMART CLEANER (MANTENIDO NUEVO: Expander Inteligente)
            // =================================================================
            float envIn = std::abs(in);
            float attack = 0.005f; float release = 0.002f;

            if (envIn > cleanerEnvelope[channel]) cleanerEnvelope[channel] += attack * (envIn - cleanerEnvelope[channel]);
            else cleanerEnvelope[channel] += release * (envIn - cleanerEnvelope[channel]);

            float cleanerGain = 1.0f;
            float dynLpfFreq = 20000.0f;

            if (noiseThreshold > 0.00001f && cleanerParam > 0.0f)
            {
                float threshold = noiseThreshold;
                float ratio = 1.0f + (cleanerParam / 20.0f);

                if (cleanerEnvelope[channel] < threshold)
                {
                    float under = (threshold - cleanerEnvelope[channel]) / threshold;
                    cleanerGain = 1.0f - (under * (1.0f - (1.0f / ratio)));
                    if (cleanerGain < 0.0f) cleanerGain = 0.0f;
                    dynLpfFreq = 800.0f + (cleanerGain * 19000.0f);
                }
            }
            float dynCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * dynLpfFreq / currentSampleRate);
            static float lastDynOut[2] = { 0,0 }; // (Nota: en prod idealmente variables de clase, pero ok para prueba rápida)
            float filteredIn = in * dynCoeff + lastDynOut[channel] * (1.0f - dynCoeff);
            lastDynOut[channel] = filteredIn;

            // Salida Cleaner
            float cleanSignal = filteredIn * cleanerGain;


            // =================================================================
            // 2. HEAT (RESTAURADO A LA VERSIÓN CLÁSICA QUE TE GUSTABA)
            // =================================================================
            float wetSignal = cleanSignal;

            // HPF interno del Heat (Para limpiar graves antes de saturar)
            float filteredWet = 0.9f * (hpLastOutput[channel] + wetSignal - hpLastInput[channel]);
            hpLastInput[channel] = wetSignal;
            hpLastOutput[channel] = filteredWet;
            wetSignal = filteredWet;

            // Pre-Emphasis (SOLO VINTAGE) - Este es el filtro "cremoso"
            if (isVintageMode) {
                float preEmph = wetSignal - (0.4f * peLastInput[channel]);
                peLastInput[channel] = wetSignal;
                wetSignal = preEmph;
            }

            // Saturación Clásica (Tanh + Bias)
            float x = wetSignal * drive;
            float saturated = std::tanh(x + bias) - std::tanh(bias);
            saturated = saturated * 1.5f; // Compensación de ganancia

            // Mezcla
            float heatedSignal = cleanSignal + (saturated * saturationMix);
            out = heatedSignal;


            // =================================================================
            // 3. FOCUS (MANTENIDO NUEVO: EQ Dinámico Inteligente)
            // =================================================================
            if (focusParam > 0.0f)
            {
                float mudEnergy = std::abs(mudDetector[channel].processSingleSampleRaw(out));
                float harshEnergy = std::abs(harshDetector[channel].processSingleSampleRaw(out));

                mudEnv[channel] = mudEnv[channel] * 0.95f + mudEnergy * 0.05f;
                harshEnv[channel] = harshEnv[channel] * 0.9f + harshEnergy * 0.1f;

                float sensitivity = focusParam / 100.0f;
                float mudCutDB = 0.0f;
                float harshCutDB = 0.0f;

                if (mudEnv[channel] > 0.1f) mudCutDB = -1.0f * sensitivity * (mudEnv[channel] * 12.0f);
                if (harshEnv[channel] > 0.05f) harshCutDB = -1.0f * sensitivity * (harshEnv[channel] * 10.0f);

                auto mudCutC = juce::IIRCoefficients::makePeakFilter(currentSampleRate, 350.0f, 1.5f, juce::Decibels::decibelsToGain(mudCutDB));
                auto harshCutC = juce::IIRCoefficients::makePeakFilter(currentSampleRate, 3500.0f, 1.5f, juce::Decibels::decibelsToGain(harshCutDB));

                mudCutFilter[channel].setCoefficients(mudCutC);
                harshCutFilter[channel].setCoefficients(harshCutC);

                out = mudCutFilter[channel].processSingleSampleRaw(out);
                out = harshCutFilter[channel].processSingleSampleRaw(out);
            }


            // =================================================================
            // 4. AIR (Static Polish)
            // =================================================================
            if (airParam > 0.0f)
            {
                out = airFilter[channel].processSingleSampleRaw(out);
            }

            channelData[sample] = out;
        }
    }
}

//==============================================================================
bool PureTypeAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* PureTypeAudioProcessor::createEditor() { return new PureTypeAudioProcessorEditor(*this); }
void PureTypeAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}
void PureTypeAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PureTypeAudioProcessor(); }