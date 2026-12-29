#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p), sliders(p)
{
    addAndMakeVisible(sliders);
    setSize(700, 500);
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
}

//==============================================================================
void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);

    auto sampleRate = processorRef.getSampleRate();
    if (sampleRate <= 0.0)
        sampleRate = 44100.0;

    auto frequency = processorRef.parameters.getRawParameterValue("frequency")->load();
    auto gainDb = processorRef.parameters.getRawParameterValue("gain")->load();
    auto q = processorRef.parameters.getRawParameterValue("q")->load();
    bool matched = processorRef.parameters.getRawParameterValue("design")->load() > 0.5f;

    auto coefficients = matched ? makeMatchedBell(sampleRate, frequency, q, gainDb)
        : makeBell(sampleRate, frequency, q, gainDb);

    const double minFrequency = 20.0, maxFrequency = 20000.0;
    const float maxDb = 30.0f;
    auto area = graphArea.toFloat();

    g.setColour(juce::Colours::darkgrey);
    g.drawHorizontalLine(graphArea.getCentreY(), area.getX(), area.getRight());

    juce::Path curve;

    for (int x = -100; x < graphArea.getWidth()+100; ++x)
    {
        double position = x / (double)(graphArea.getWidth() - 1);
        double f = minFrequency * std::pow(maxFrequency / minFrequency, position);
        double db = toDb(std::abs(response(coefficients, f, sampleRate)));

        float y = juce::jmap((float)db, -maxDb, maxDb, area.getBottom(), area.getY());

        if (x == 0)
            curve.startNewSubPath(area.getX(), y);
        else
            curve.lineTo(area.getX() + (float)x, y);
    }

    g.setColour(juce::Colours::white);
    g.strokePath(curve, juce::PathStrokeType(2.0f));
}

void AudioPluginAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    sliders.setBounds(area.removeFromBottom(260));
    graphArea = area.reduced(10);
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    repaint();
}