#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Biquad.h"
#include "Envelope.h"

enum class Channels { stereo, left, right, mid, side };

class Band
{
public:
    // What the sliders say right now
    struct Settings
    {
        double frequency = 1000.0, gain = 0.0, q = 1.0, glideMs = 30.0, mix = 1.0, threshold = 0.0, ratio = 1.0, range = 0.0, attack = 10.0, release = 100.0;
        bool on = false, fixedTime = true, matched = false, transposed = false, dynamic = false, solo = false;
        Shape shape = Shape::bell;
        Channels channel = Channels::stereo;
    };
    std::atomic<float> dynamicDb = 0.0;

    void initialize(int bandNum, juce::AudioProcessorValueTreeState& params);
    static juce::String getNumberString(int bandNum);
    void prepare(double newSampleRate);
    void process(juce::AudioBuffer<float>& buffer, int numChannels, bool beQuiet);
    Settings readSettings() const;

private:
    void updateSettings(const Settings& newSettings);
    void processAudio(juce::AudioBuffer<float>& buffer, int numChannels);

    double currentSampleRate = 44100.0;
    Biquad filters[2];
    Biquad detectors[2];   // band-pass, only for measuring
    Settings settings;
    std::atomic<float>* on = nullptr, * solo = nullptr, * channel = nullptr, * frequency = nullptr, * gain = nullptr, * q = nullptr,
        * design = nullptr, * glide = nullptr, * glideMode = nullptr, * form = nullptr, * shape = nullptr,
        * type = nullptr, * threshold = nullptr, * ratio = nullptr, * range = nullptr, * attack = nullptr, * release = nullptr;

    // Where the glide is going, and where it is now
    double targetLogFrequency = 0.0, targetGain = 0.0, targetLogQ = 0.0;
    double smoothLogFrequency = 0.0, smoothGain = 0.0, smoothLogQ = 0.0;
    bool matchedInUse = false;
    bool needsSetup = true;
    Channels channelsInUse = Channels::stereo;
    Shape shapeInUse = Shape::bell;
    bool dynamicInUse = false;


    juce::SmoothedValue<double> rampLogFrequency, rampGain, rampLogQ, rampMix;
    bool fixedTimeInUse = false;
    double glideInUse = -1.0;

    Envelope envelope;
};