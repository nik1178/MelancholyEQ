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

    std::vector<double> unifiedGraph(graphArea.getWidth(), 0.0);
    const double minFrequency = 20.0, maxFrequency = 20000.0;
    const float maxDb = 30.0f;
    auto area = graphArea.toFloat();

    const float spectrumTop = 0.0f;
    const float spectrumBottom = spectrumTop - 2.0f * maxDb;

    // Spectrum, behind the curves
    juce::Path spectrumPath;
    spectrumPath.startNewSubPath(area.getBottomLeft());

    {
        double width = graphArea.getWidth() - 1;
        for (int x = 0; x < graphArea.getWidth(); ++x)
        {
            double from = minFrequency * std::pow(maxFrequency / minFrequency, x / width);
            double to = minFrequency * std::pow(maxFrequency / minFrequency, (x + 1) / width);
            float db = juce::jlimit(spectrumBottom, spectrumTop, processorRef.spectrum.getDb(from, to, sampleRate));
            spectrumPath.lineTo(area.getX() + (float)x, juce::jmap(db, spectrumBottom, spectrumTop, area.getBottom(), area.getY()));
        }
    }

    spectrumPath.lineTo(area.getBottomRight());
    spectrumPath.closeSubPath();
    g.setColour(juce::Colours::slateblue.withAlpha(0.5f));
    g.fillPath(spectrumPath);

    for (int db = -24; db <= 24; db += 6)
    {
        float y = juce::jmap((float)db, -maxDb, maxDb, area.getBottom(), area.getY());

        g.setColour(juce::Colours::darkgrey.withAlpha(db == 0 ? 1.0f : 0.4f));
        g.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());

        g.setColour(juce::Colours::grey);
        g.setFont(10.0f);
        g.drawText((db > 0 ? "+" : "") + juce::String(db), (int)area.getX() + 2, (int)y - 12, 30, 12, juce::Justification::left);
    }

    bool soloExists = false;
    for (int i = 0; i < AudioPluginAudioProcessor::numBands; ++i) {
        if (processorRef.readSettings(i).solo) {
            soloExists = true;
            break;
        }
    }
    for (int i = 0; i < AudioPluginAudioProcessor::numBands; ++i) {

		Band::Settings settings = processorRef.readSettings(i);

        if (!settings.on) continue;
        auto colour = juce::Colour::fromHSV(std::fmod(i * 0.618f, 1.0f), 0.6f, 0.95f, 1.0f);

        bool solo = settings.solo;
        bool active = !(soloExists && !solo);
        float opacityMultiplier = active ? 1.0f : 0.3f;
        auto frequency = settings.frequency;
        auto gainDb = settings.gain;
		auto q = settings.q;
		bool matched = settings.matched;
        bool dynamic = settings.dynamic;

        if (dynamic) {
            auto coefficients = makeCoefficients(settings.shape, matched, sampleRate, frequency, q, gainDb + settings.range);

            double liveGain = gainDb + (dynamic ? processorRef.getDynamicDb(i) : 0.0);
            auto liveCoefficients = makeCoefficients(settings.shape, matched, sampleRate, frequency, q, liveGain);

            juce::Path curve;
            juce::Path dynamicDbArea;

            for (int x = graphArea.getWidth() - 1; x >= 0; --x) {
                double position = x / (double)(graphArea.getWidth() - 1);
                double f = minFrequency * std::pow(maxFrequency / minFrequency, position);
                double liveDb = toDb(std::abs(response(liveCoefficients, f, sampleRate)));
                if (active) {
                    unifiedGraph[x] += liveDb;
                }
                float liveY = juce::jmap((float)liveDb, -maxDb, maxDb, area.getBottom(), area.getY());

                if (x == graphArea.getWidth() - 1) {
                    dynamicDbArea.startNewSubPath(area.getX() + (float)x, liveY);
                }
                else {
                    dynamicDbArea.lineTo(area.getX() + (float)x, liveY);
                }
            }


            for (int x = 0; x < graphArea.getWidth(); ++x)
            {
                double position = x / (double)(graphArea.getWidth() - 1);
                double f = minFrequency * std::pow(maxFrequency / minFrequency, position);
                double db = toDb(std::abs(response(coefficients, f, sampleRate)));

                float y = juce::jmap((float)db, -maxDb, maxDb, area.getBottom(), area.getY());

                if (x == 0) {
                    curve.startNewSubPath(area.getX(), y);
                }
                else {
                    curve.lineTo(area.getX() + (float)x, y);
                }
                dynamicDbArea.lineTo(area.getX() + (float)x, y);
            }

            dynamicDbArea.closeSubPath();

            g.setColour(colour.withAlpha(0.5f * opacityMultiplier));
            g.strokePath(curve, juce::PathStrokeType(2.0f));

            g.setColour(colour.withAlpha(0.3f * opacityMultiplier));
            g.fillPath(dynamicDbArea);
        }

        auto coefficients = makeCoefficients(settings.shape, matched, sampleRate, frequency, q, gainDb);


        g.setColour(juce::Colours::darkgrey);
        g.drawHorizontalLine(graphArea.getCentreY(), area.getX(), area.getRight());

        juce::Path curve;

        for (int x = 0; x < graphArea.getWidth(); ++x)
        {
            double position = x / (double)(graphArea.getWidth() - 1);
            double f = minFrequency * std::pow(maxFrequency / minFrequency, position);
            double db = toDb(std::abs(response(coefficients, f, sampleRate)));

            if (!dynamic && active) {
                unifiedGraph[x] += db;
            }

            float y = juce::jmap((float)db, -maxDb, maxDb, area.getBottom(), area.getY());

            if (x == 0)
                curve.startNewSubPath(area.getX(), y);
            else
                curve.lineTo(area.getX() + (float)x, y);
        }

        g.setColour(colour.withAlpha(opacityMultiplier));
        g.strokePath(curve, juce::PathStrokeType(2.0f));
    }

    juce::Path curve;

    for (int x = 0; x < graphArea.getWidth(); ++x)
    {
        double position = x / (double)(graphArea.getWidth() - 1);
        double f = minFrequency * std::pow(maxFrequency / minFrequency, position);
		double db = unifiedGraph[x];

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
    sliders.setBounds(area.removeFromBottom(300));
    graphArea = area.reduced(10);
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    processorRef.spectrum.update();
    repaint();
}