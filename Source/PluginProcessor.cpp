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
    for (int i = 0; i < numBands; i++) {
        bands[i].initialize(i, parameters);
    }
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
        juce::ParameterID{ "glideMode", 1 }, "Glide mode",
        juce::StringArray{ "Fixed-speed", "Fixed-time" }, 1));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "glide", 1 }, "Glide (ms)",
        juce::NormalisableRange<float>(0.0f, 1500.0f, 1.0f), 30.0f));

    for (int i = 0; i < numBands; i++) {
        auto number = Band::getNumberString(i);

        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ "solo" + number, 1 }, "Solo" + number, false));

        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID{ "on" + number, 1 }, "On" + number, i == 0));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ "channel" + number, 1 }, "Channel" + number,
            juce::StringArray{ "Stereo", "Left", "Right", "Mid", "Side" }, 0));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "frequency" + number, 1 }, "Frequency" + number,
            juce::NormalisableRange<float>(20.0f, 20000.0f, 0.0f, 0.25f), 1000.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "gain" + number, 1 }, "Gain" + number,
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f, 1.0f), 0.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "q" + number, 1 }, "Q" + number,
            juce::NormalisableRange<float>(0.1f, 10.0f, 0.0f, 0.3f), 1.0f));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ "design" + number, 1 }, "Filter" + number + " design",
            juce::StringArray{ "Cookbook", "Matched" }, 0));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ "shape" + number, 1 }, "Filter" + number + " shape",
            juce::StringArray{ "Bell", "Band-pass", "Low shelf", "High shelf", "Low cut", "High cut", "Notch" }, 0));

        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID{ "type" + number, 1 }, "Filter" + number + " type",
            juce::StringArray{ "Static", "Dynamic" }, 0));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "threshold" + number, 1 }, "Threshold" + number,
            juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f, 1.0f), 0.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "ratio" + number, 1 }, "Ratio" + number,
            juce::NormalisableRange<float>(1.0f, 30.0f, 0.0f, 0.3f), 4.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "range" + number, 1 }, "Range" + number,
            juce::NormalisableRange<float>(-30.0f, 30.0f, 0.1f, 1.0f), -12.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "attack" + number, 1 }, "Attack" + number + " in ms",
            juce::NormalisableRange<float>(1.0, 500.0f, 0.0f, 0.3f), 10.0f));

        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{ "release" + number, 1 }, "Release" + number + " in ms",
            juce::NormalisableRange<float>(10.0, 500.0f, 0.0f, 0.3f), 100.0f));
    }

    return layout;
}

Band::Settings AudioPluginAudioProcessor::readSettings(int bandNumber) const
{
    return bands[bandNumber].readSettings();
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
void AudioPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    for (int i = 0; i < numBands; i++) {
        bands[i].prepare(sampleRate);
    }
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

    bool soloExists = false;
    for (int i = 0; i < numBands; i++) {
        if (bands[i].readSettings().solo) {
            soloExists = true;
            break;
        }
    }

    for (int i = 0; i < numBands; i++) {
        bands[i].process(buffer, totalNumInputChannels, soloExists && !bands[i].readSettings().solo);
    }
    spectrum.push(buffer, totalNumInputChannels);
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
