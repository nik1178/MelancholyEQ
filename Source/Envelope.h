#pragma once
#include <cmath>

class Envelope
{
public:
    void prepare(double newSampleRate, double attackMs, double releaseMs)
    {
        sampleRate = newSampleRate;
        setAttackRelease(attackMs, releaseMs);
        reset();
    }

    void reset() { value = 0.0; }

    double process(double level)
    {
        double keep = level > value ? attackKeep : releaseKeep;
        value = keep * value + (1.0 - keep) * level;
        return value;
    }

    void setAttackRelease(double attackMs, double releaseMs) {
        setAttack(attackMs);
        setRelease(releaseMs);
    }

    void setAttack(double attackMs) {
        attackKeep = std::exp(-1.0 / (attackMs * 0.001 * sampleRate));
    }
    void setRelease(double releaseMs) {
        releaseKeep = std::exp(-1.0 / (releaseMs * 0.001 * sampleRate));
    }

private:
    double attackKeep = 0.0, releaseKeep = 0.0, value = 0.0, sampleRate = 44100.0;
};