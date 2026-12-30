#include "Band.h"

void Band::prepare(double newSampleRate)
{
    currentSampleRate = newSampleRate;
    needsSetup = true;

    for (auto& filter : filters)
        filter.reset();
}

void Band::process(juce::AudioBuffer<float>& buffer, int numChannels, const Settings& newSettings)
{
    updateSettings(newSettings);
    processAudio(buffer, numChannels);
}

void Band::updateSettings(const Settings& newSettings)
{
    settings = newSettings;

    // Targets: where the sliders are now.
    targetLogFrequency = std::log2(settings.frequency);
    targetGain = settings.gain;
    targetLogQ = std::log2(settings.q);

    if (needsSetup)
    {
        smoothLogFrequency = targetLogFrequency;
        smoothGain = targetGain;
        smoothLogQ = targetLogQ;
    }

    if (needsSetup || settings.fixedTime != fixedTimeInUse || settings.glideMs != glideInUse)
    {
        int rampSamples = juce::roundToInt(settings.glideMs * 0.001 * currentSampleRate);

        rampLogFrequency.reset(rampSamples);
        rampGain.reset(rampSamples);
        rampLogQ.reset(rampSamples);

        rampLogFrequency.setCurrentAndTargetValue(smoothLogFrequency);
        rampGain.setCurrentAndTargetValue(smoothGain);
        rampLogQ.setCurrentAndTargetValue(smoothLogQ);

        fixedTimeInUse = settings.fixedTime;
        glideInUse = settings.glideMs;
    }

    rampLogFrequency.setTargetValue(targetLogFrequency);
    rampGain.setTargetValue(targetGain);
    rampLogQ.setTargetValue(targetLogQ);
}

void Band::processAudio(juce::AudioBuffer<float>& buffer, int numChannels)
{
    // Size of each slider's full range: about 10 octaves, 48 dB, about 6.6 octaves.
    const double frequencyRange = std::log2(20000.0 / 20.0);
    const double gainRange = 48.0;
    const double qRange = std::log2(10.0 / 0.1);

    // Part of the full range a setting may travel per sample. 1 means all of it at once.
    double step = settings.glideMs > 0.0 ? 1.0 / (settings.glideMs * 0.001 * currentSampleRate) : 1.0;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        bool moving = smoothLogFrequency != targetLogFrequency
            || smoothGain != targetGain
            || smoothLogQ != targetLogQ;

        if (moving || needsSetup || settings.matched != matchedInUse)
        {
            if (settings.fixedTime)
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

            auto coefficients = settings.matched ? makeMatchedBell(currentSampleRate, frequency, q, smoothGain)
                : makeBell(currentSampleRate, frequency, q, smoothGain);

            for (auto& filter : filters)
                filter.setCoefficients(coefficients);

            matchedInUse = settings.matched;
            needsSetup = false;
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            channelData[i] = settings.transposed ? filters[channel].processSampleTransposed(channelData[i])
                : filters[channel].processSample(channelData[i]);
        }
    }
}