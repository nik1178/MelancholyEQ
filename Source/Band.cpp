#include "Band.h"

void Band::initialize(int bandNum, juce::AudioProcessorValueTreeState& params)
{
	auto number = getNumberString(bandNum);
    solo = params.getRawParameterValue("solo" + number);
    on = params.getRawParameterValue("on" + number);
    channel = params.getRawParameterValue("channel" + number);
    frequency = params.getRawParameterValue("frequency" + number);
    gain = params.getRawParameterValue("gain" + number);
    q = params.getRawParameterValue("q" + number);
    design = params.getRawParameterValue("design" + number);
	shape = params.getRawParameterValue("shape" + number);
    glide = params.getRawParameterValue("glide");
    glideMode = params.getRawParameterValue("glideMode");
    form = params.getRawParameterValue("form");
    type = params.getRawParameterValue("type" + number);
	threshold = params.getRawParameterValue("threshold" + number);
	ratio = params.getRawParameterValue("ratio" + number);
    range = params.getRawParameterValue("range" + number);
    attack = params.getRawParameterValue("attack" + number);
    release = params.getRawParameterValue("release" + number);
}

juce::String Band::getNumberString(int bandNum) {
    return " " + juce::String(bandNum);
}

void Band::prepare(double newSampleRate)
{
    currentSampleRate = newSampleRate;
    needsSetup = true;

    for (auto& filter : filters)
        filter.reset();
    for (auto& detector : detectors)
        detector.reset();


    rampMix.reset(currentSampleRate, 0.03);       // 30 ms
    auto start = readSettings();
    shapeInUse = start.shape;
    dynamicInUse = start.dynamic;
    channelsInUse = start.channel;
    envelope.prepare(currentSampleRate, start.attack, start.release);
    rampMix.setCurrentAndTargetValue(start.on ? start.mix : 0.0);
}

void Band::process(juce::AudioBuffer<float>& buffer, int numChannels, bool beQuiet)
{
    Settings newSettings = readSettings();
    if (beQuiet) newSettings.on = false;
    updateSettings(newSettings);
    processAudio(buffer, numChannels);
}

Band::Settings Band::readSettings() const
{
    Band::Settings settings;
    settings.on = on->load() > 0.5f;
    settings.solo = solo->load() > 0.5f;
    settings.channel = static_cast<Channels>((int)channel->load());
	settings.frequency = frequency->load();
	settings.gain = gain->load();
	settings.q = q->load();
	settings.glideMs = glide->load();
	settings.fixedTime = glideMode->load() > 0.5f;
	settings.matched = design->load() > 0.5f;
	settings.transposed = form->load() > 0.5f;
    settings.shape = static_cast<Shape>((int)shape->load());
	settings.dynamic = type->load() > 0.5f;
	settings.threshold = threshold->load();
    settings.ratio = ratio->load();
    settings.range = range->load();
    settings.attack = attack->load();
    settings.release = release->load();
    return settings;
}

void Band::updateSettings(const Settings& newSettings)
{

    if (rampMix.getCurrentValue() <= 0.0)
    {
        shapeInUse = newSettings.shape;
        dynamicInUse = newSettings.dynamic;
        channelsInUse = newSettings.channel;

        if (newSettings.on)
            needsSetup = true;
    }

    settings = newSettings;
    // Fade out if the band is off or waiting to switch
    bool switching = settings.shape != shapeInUse || settings.dynamic != dynamicInUse || settings.channel != channelsInUse;
    rampMix.setTargetValue(settings.on && !switching ? settings.mix : 0.0);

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

    envelope.setAttackRelease(settings.attack, settings.release);
}

void Band::processAudio(juce::AudioBuffer<float>& buffer, int numChannels)
{
    // Size of each slider's full range: about 10 octaves, 48 dB, about 6.6 octaves.
    const double frequencyRange = std::log2(20000.0 / 20.0);
    const double gainRange = 48.0;
    const double qRange = std::log2(10.0 / 0.1);

    // Part of the full range a setting may travel per sample. 1 means all of it at once.
    double step = settings.glideMs > 0.0 ? 1.0 / (settings.glideMs * 0.001 * currentSampleRate) : 1.0;

    bool midSide = numChannels == 2 && (channelsInUse == Channels::mid || channelsInUse == Channels::side);
    int first = 0, last = numChannels;
    if (numChannels == 2)
    {
        if (channelsInUse == Channels::left || channelsInUse == Channels::mid)   last = 1;
        if (channelsInUse == Channels::right || channelsInUse == Channels::side) first = 1;
    }

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        double currentMix = rampMix.getNextValue();
        if (currentMix <= 0.0f) {
            for (auto& filter : filters)
                filter.reset();
            for (auto& detector : detectors)
				detector.reset();
            envelope.reset();
            dynamicDb = 0.0f;
            return;
        }

        if (midSide)
        {
            float left = buffer.getSample(0, i), right = buffer.getSample(1, i);
            buffer.setSample(0, i, (left + right) * 0.5f);
            buffer.setSample(1, i, (left - right) * 0.5f);
        }

        double over = 0.0;     // how many dB too loud
        if (dynamicInUse) {
            float level = 0.0f;
            for (int channel = first; channel < last; ++channel)
                level = std::max(level, std::abs(detectors[channel].processSample(buffer.getSample(channel, i))));

            double needle = envelope.process(level);
            double needleDb = toDb(std::max(needle, 1e-6));
            over = std::max(0.0, needleDb - settings.threshold);
        }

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
        }
        if (moving || needsSetup || settings.matched != matchedInUse || dynamicInUse) {
            double frequency = std::exp2(smoothLogFrequency);
            double q = std::exp2(smoothLogQ);
            
            // When dynamic is off, over is 0
            double change = std::min(over * (1.0 - 1.0 / settings.ratio), std::abs(settings.range));
            if (settings.range < 0.0)
                change = -change;

            double gainDb = smoothGain + change;
            dynamicDb.store((float)change, std::memory_order_relaxed);

			auto coefficients = makeCoefficients(shapeInUse, settings.matched, currentSampleRate, frequency, q, gainDb);

            for (auto& filter : filters)
                filter.setCoefficients(coefficients);

            auto detectorCoefficients = makeCoefficients(Shape::bandPass, settings.matched, currentSampleRate, frequency, q, 0);
            for (auto& detector : detectors) {
                detector.setCoefficients(detectorCoefficients);
            }

            matchedInUse = settings.matched;
            needsSetup = false;
        }

        for (int channel = first; channel < last; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            channelData[i] = (1.0 - currentMix) * channelData[i] + currentMix * (settings.transposed ? filters[channel].processSampleTransposed(channelData[i])
                    : filters[channel].processSample(channelData[i]));
        }

        if (midSide)
        {
            float mid = buffer.getSample(0, i), side = buffer.getSample(1, i);
            buffer.setSample(0, i, mid + side);
            buffer.setSample(1, i, mid - side);
        }


    }   
}