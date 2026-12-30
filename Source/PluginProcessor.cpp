#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
AudioPluginAudioProcessor::AudioPluginAudioProcessor()
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
    , parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor()
{
}

// Custom additions
juce::AudioProcessorValueTreeState::ParameterLayout AudioPluginAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "form", 1 }, "Filter form",
        juce::StringArray{ "Direct form I", "Transposed direct form II" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "design", 1 }, "Filter design",
        juce::StringArray{ "Cookbook", "Matched" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ "glideMode", 1 }, "Glide mode",
        juce::StringArray{ "Fixed-speed", "Fixed-time" }, 0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "glide", 1 }, "Glide (ms)",
        juce::NormalisableRange<float>(0.0f, 1500.0f, 1.0f), 50.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "frequency", 1 }, "Frequency",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 0.0f, 0.25f), 1000.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "gain", 1 }, "Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f, 1.0f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "q", 1 }, "Q",
        juce::NormalisableRange<float>(0.1f, 10.0f, 0.0f, 0.3f), 1.0f));

    return layout;
}

//==============================================================================
const juce::String AudioPluginAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool AudioPluginAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool AudioPluginAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool AudioPluginAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double AudioPluginAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int AudioPluginAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int AudioPluginAudioProcessor::getCurrentProgram()
{
    return 0;
}

void AudioPluginAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String AudioPluginAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void AudioPluginAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

//==============================================================================
void AudioPluginAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate;

    needsSetup = true;

    for (auto& filter : filters)
        filter.reset();
}

void AudioPluginAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

bool AudioPluginAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    // Some plugin hosts, such as certain GarageBand versions, will only
    // load plugins that support stereo bus layouts.
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}

void AudioPluginAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // In case we have more outputs than inputs, this code clears any output
    // channels that didn't contain input data, (because these aren't
    // guaranteed to be empty - they may contain garbage).
    // This is here to avoid people getting screaming feedback
    // when they first compile a plugin, but obviously you don't need to keep
    // this code if your algorithm always overwrites all the output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // This is the place where you'd normally do the guts of your plugin's
    // audio processing...
    // Make sure to reset the state if your inner loop is processing
    // the samples and the outer loop is handling the channels.
    // Alternatively, you can process the samples with the channels
    // interleaved by keeping the same state.

    bool transposed = parameters.getRawParameterValue("form")->load() > 0.5f;
    bool matched = parameters.getRawParameterValue("design")->load() > 0.5f;

    // Targets: where the sliders are now.
    double targetLogFrequency = std::log2((double)parameters.getRawParameterValue("frequency")->load());
    double targetGain = parameters.getRawParameterValue("gain")->load();
    double targetLogQ = std::log2((double)parameters.getRawParameterValue("q")->load());
    double glideMs = parameters.getRawParameterValue("glide")->load();

    // Size of each slider's full range: about 10 octaves, 48 dB, about 6.6 octaves.
    const double frequencyRange = std::log2(20000.0 / 20.0);
    const double gainRange = 48.0;
    const double qRange = std::log2(10.0 / 0.1);

    bool fixedTime = parameters.getRawParameterValue("glideMode")->load() > 0.5f;
    // Part of the full range a setting may travel per sample. 1 means all of it at once.
    double step = glideMs > 0.0 ? 1.0 / (glideMs * 0.001 * currentSampleRate) : 1.0;

    if (needsSetup)
    {
        smoothLogFrequency = targetLogFrequency;
        smoothGain = targetGain;
        smoothLogQ = targetLogQ;
    }
    if (needsSetup || fixedTime != fixedTimeInUse || glideMs != glideInUse)
    {
        int rampSamples = juce::roundToInt(glideMs * 0.001 * currentSampleRate);

        rampLogFrequency.reset(rampSamples);
        rampGain.reset(rampSamples);
        rampLogQ.reset(rampSamples);

        rampLogFrequency.setCurrentAndTargetValue(smoothLogFrequency);
        rampGain.setCurrentAndTargetValue(smoothGain);
        rampLogQ.setCurrentAndTargetValue(smoothLogQ);

        fixedTimeInUse = fixedTime;
        glideInUse = glideMs;
    }

    rampLogFrequency.setTargetValue(targetLogFrequency);
    rampGain.setTargetValue(targetGain);
    rampLogQ.setTargetValue(targetLogQ);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        bool moving = smoothLogFrequency != targetLogFrequency
            || smoothGain != targetGain
            || smoothLogQ != targetLogQ;

        if (moving || needsSetup || matched != matchedInUse)
        {
            if (fixedTime)
            {
                smoothLogFrequency = rampLogFrequency.getNextValue();
                smoothGain = rampGain.getNextValue();
                smoothLogQ = rampLogQ.getNextValue();
            }
            else
            {
                smoothLogFrequency = moveTowards(smoothLogFrequency, targetLogFrequency, step * frequencyRange);
                smoothGain = moveTowards(smoothGain, targetGain, step * gainRange);
                smoothLogQ = moveTowards(smoothLogQ, targetLogQ, step * qRange);
            }

            double frequency = std::exp2(smoothLogFrequency);
            double q = std::exp2(smoothLogQ);

            auto coefficients = matched ? makeMatchedBell(currentSampleRate, frequency, q, smoothGain)
                : makeBell(currentSampleRate, frequency, q, smoothGain);

            for (auto& filter : filters)
                filter.setCoefficients(coefficients);

            matchedInUse = matched;
            needsSetup = false;
        }

        for (int channel = 0; channel < totalNumInputChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            channelData[i] = transposed ? filters[channel].processSampleTransposed(channelData[i])
                : filters[channel].processSample(channelData[i]);
        }
    }
}

//==============================================================================
bool AudioPluginAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* AudioPluginAudioProcessor::createEditor()
{
    return new AudioPluginAudioProcessorEditor(*this);
}

//==============================================================================
void AudioPluginAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // You should use this method to store your parameters in the memory block.
    // You could do that either as raw data, or use the XML or ValueTree classes
    // as intermediaries to make it easy to save and load complex data.
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("version", 1);
    copyXmlToBinary(*xml, destData);
}

void AudioPluginAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // You should use this method to restore your parameters from this memory block,
    // whose contents will have been created by the getStateInformation() call.
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AudioPluginAudioProcessor();
}
