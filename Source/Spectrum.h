#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Keeps the last 4096 samples and turns them into loudness per frequency
class Spectrum
{
public:
    Spectrum() { level.fill(-120.0f); }   // start silent

    // Audio thread: only stores the samples
    void push(const juce::AudioBuffer<float>& buffer, int numChannels)
    {
        int position = writePosition.load();

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float sum = 0.0f;
            for (int channel = 0; channel < numChannels; ++channel)
                sum += buffer.getSample(channel, i);

            samples[position] = sum / (float)std::max(1, numChannels);
            position = (position + 1) % size;
        }

        writePosition = position;
    }

    // Window thread: does the FFT
    void update()
    {
        int position = writePosition.load();

        for (int i = 0; i < size; ++i)
            fftData[i] = samples[(position + i) % size];   // oldest first
        std::fill(fftData.begin() + size, fftData.end(), 0.0f);

        window.multiplyWithWindowingTable(fftData.data(), size);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        for (int bin = 0; bin <= size / 2; ++bin)
        {
            float magnitude = fftData[bin] * 2.0f / (float)size;   // a full-scale sine gives 1
            float db = juce::Decibels::gainToDecibels(magnitude, -120.0f);
            level[bin] = std::max(db, level[bin] - 1.5f);          // jumps up, sinks slowly
        }
    }

    // The loudest value between two frequencies
    float getDb(double fromFrequency, double toFrequency, double sampleRate) const
    {
        double from = juce::jlimit(0.0, size / 2.0, fromFrequency * size / sampleRate);
        double to = juce::jlimit(0.0, size / 2.0, toFrequency * size / sampleRate);

        float db = std::max(between(from), between(to));
        for (int bin = (int)std::ceil(from); bin <= (int)to; ++bin)
            db = std::max(db, level[bin]);

        return db;
    }

private:
    static constexpr int order = 12, size = 1 << order;   // 2^12 = 4096

    // Value between two bins, so the low end isn't drawn as steps
    float between(double position) const
    {
        int bin = std::min((int)position, size / 2 - 1);
        float part = (float)(position - bin);
        return level[bin] + part * (level[bin + 1] - level[bin]);
    }

    std::array<std::atomic<float>, size> samples{};
    std::atomic<int> writePosition{ 0 };

    juce::dsp::FFT fft{ order };
    juce::dsp::WindowingFunction<float> window{ (size_t)size, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, size * 2> fftData{};
    std::array<float, size / 2 + 1> level{};
};