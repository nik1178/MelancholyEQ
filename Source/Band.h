#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Biquad.h"

class Band
{
public:
    // What the sliders say right now
    struct Settings
    {
        double frequency = 1000.0, gain = 0.0, q = 1.0, glideMs = 30.0;
        bool fixedTime = true, matched = false, transposed = false;
    };

    void prepare(double newSampleRate);
    void process(juce::AudioBuffer<float>& buffer, int numChannels, const Settings& newSettings);

private:
    void updateSettings(const Settings& newSettings);
    void processAudio(juce::AudioBuffer<float>& buffer, int numChannels);

    double currentSampleRate = 44100.0;
    Biquad filters[2];
    Settings settings;

    // Where the glide is going, and where it is now
    double targetLogFrequency = 0.0, targetGain = 0.0, targetLogQ = 0.0;
    double smoothLogFrequency = 0.0, smoothGain = 0.0, smoothLogQ = 0.0;
    bool matchedInUse = false;
    bool needsSetup = true;

    juce::SmoothedValue<double> rampLogFrequency, rampGain, rampLogQ;
    bool fixedTimeInUse = false;
    double glideInUse = -1.0;
};