#pragma once
#include <cmath>
#include <complex>
#include <algorithm>

struct Coefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

const double pi = 3.14159265358979323846;
inline Coefficients makeBell(double sampleRate, double frequency, double q, double gainDb)
{

    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * pi * frequency / sampleRate;
    double alpha = std::sin(w0) / (2.0 * q);
    double cosw0 = std::cos(w0);

    double b0 = 1.0 + alpha * A;
    double b1 = -2.0 * cosw0;
    double b2 = 1.0 - alpha * A;
    double a0 = 1.0 + alpha / A;
    double a1 = -2.0 * cosw0;
    double a2 = 1.0 - alpha / A;

    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline Coefficients makeMatchedBell(double sampleRate, double frequency, double q, double gainDb)
{

    // A cut is the matched boost turned upside down
    if (gainDb < 0.0)
    {
        Coefficients boost = makeMatchedBell(sampleRate, frequency, q, -gainDb);
        return { 1.0 / boost.b0, boost.a1 / boost.b0, boost.a2 / boost.b0,
                 boost.b1 / boost.b0, boost.b2 / boost.b0 };
    }

    double G = std::pow(10.0, gainDb / 20.0);
    double w0 = 2.0 * pi * frequency / sampleRate;
    double damping = 1.0 / (2.0 * std::sqrt(G) * q);

    // Poles, Vicanek eq. 12
    double a1 = damping <= 1.0
        ? -2.0 * std::exp(-damping * w0) * std::cos(std::sqrt(1.0 - damping * damping) * w0)
        : -2.0 * std::exp(-damping * w0) * std::cosh(std::sqrt(damping * damping - 1.0) * w0);
    double a2 = std::exp(-2.0 * damping * w0);

    // eq. 26 and 27
    double phi1 = std::sin(w0 / 2.0) * std::sin(w0 / 2.0);
    double phi0 = 1.0 - phi1;
    double phi2 = 4.0 * phi0 * phi1;

    double den0 = (1.0 + a1 + a2) * (1.0 + a1 + a2);
    double den1 = (1.0 - a1 + a2) * (1.0 - a1 + a2);
    double den2 = -4.0 * a2;

    // eq. 44 and 45
    double r1 = (den0 * phi0 + den1 * phi1 + den2 * phi2) * G * G;
    double r2 = (-den0 + den1 + 4.0 * (phi0 - phi1) * den2) * G * G;

    double num0 = den0;
    double num2 = (r1 - r2 * phi1 - num0) / (4.0 * phi1 * phi1);
    double num1 = r2 + num0 + 4.0 * (phi1 - phi0) * num2;

    // eq. 29
    double W = 0.5 * (std::sqrt(num0) + std::sqrt(num1));
    double b0 = 0.5 * (W + std::sqrt(W * W + num2));
    double b1 = 0.5 * (std::sqrt(num0) - std::sqrt(num1));
    double b2 = -num2 / (4.0 * b0);

    return { b0, b1, b2, a1, a2 };
}

inline Coefficients makeBandPass(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double alpha = std::sin(w0) / (2.0 * q);
    double a0 = 1.0 + alpha;

    return { alpha / a0, 0.0, -alpha / a0, -2.0 * std::cos(w0) / a0, (1.0 - alpha) / a0 };
}

inline Coefficients makeMatchedBandPass(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double damping = 1.0 / (2.0 * q);

    // Poles, same as in the matched bell
    double a1 = damping <= 1.0
        ? -2.0 * std::exp(-damping * w0) * std::cos(std::sqrt(1.0 - damping * damping) * w0)
        : -2.0 * std::exp(-damping * w0) * std::cosh(std::sqrt(damping * damping - 1.0) * w0);
    double a2 = std::exp(-2.0 * damping * w0);

    double phi1 = std::sin(w0 / 2.0) * std::sin(w0 / 2.0);
    double phi0 = 1.0 - phi1;
    double phi2 = 4.0 * phi0 * phi1;

    double den0 = (1.0 + a1 + a2) * (1.0 + a1 + a2);
    double den1 = (1.0 - a1 + a2) * (1.0 - a1 + a2);
    double den2 = -4.0 * a2;

    // Gain 1 with the peak at the centre, and silence at 0 Hz (Vicanek, section 4.3)
    double r1 = den0 * phi0 + den1 * phi1 + den2 * phi2;
    double r2 = -den0 + den1 + 4.0 * (phi0 - phi1) * den2;

    double num2 = (r1 - r2 * phi1) / (4.0 * phi1 * phi1);
    double num1 = r2 + 4.0 * (phi1 - phi0) * num2;

    double b1 = -0.5 * std::sqrt(num1);
    double b0 = 0.5 * (std::sqrt(num2 + b1 * b1) - b1);
    double b2 = -b0 - b1;

    return { b0, b1, b2, a1, a2 };
}

inline Coefficients makeLowShelf(double sampleRate, double frequency, double q, double gainDb)
{
    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * pi * frequency / sampleRate;
    double cosw0 = std::cos(w0);
    double side = 2.0 * std::sqrt(A) * std::sin(w0) / (2.0 * q);

    double b0 = A * ((A + 1.0) - (A - 1.0) * cosw0 + side);
    double b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosw0);
    double b2 = A * ((A + 1.0) - (A - 1.0) * cosw0 - side);
    double a0 = (A + 1.0) + (A - 1.0) * cosw0 + side;
    double a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosw0);
    double a2 = (A + 1.0) + (A - 1.0) * cosw0 - side;

    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline Coefficients makeHighShelf(double sampleRate, double frequency, double q, double gainDb)
{
    double A = std::pow(10.0, gainDb / 40.0);
    double w0 = 2.0 * pi * frequency / sampleRate;
    double cosw0 = std::cos(w0);
    double side = 2.0 * std::sqrt(A) * std::sin(w0) / (2.0 * q);

    double b0 = A * ((A + 1.0) + (A - 1.0) * cosw0 + side);
    double b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0);
    double b2 = A * ((A + 1.0) + (A - 1.0) * cosw0 - side);
    double a0 = (A + 1.0) - (A - 1.0) * cosw0 + side;
    double a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosw0);
    double a2 = (A + 1.0) - (A - 1.0) * cosw0 - side;

    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

// Low cut = high-pass, 12 dB per octave
inline Coefficients makeLowCut(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double cosw0 = std::cos(w0);
    double alpha = std::sin(w0) / (2.0 * q);
    double a0 = 1.0 + alpha;
    double b = (1.0 + cosw0) / 2.0;

    return { b / a0, -2.0 * b / a0, b / a0, -2.0 * cosw0 / a0, (1.0 - alpha) / a0 };
}
inline Coefficients makeMatchedLowCut(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double damping = 1.0 / (2.0 * q);

    double a1 = damping <= 1.0
        ? -2.0 * std::exp(-damping * w0) * std::cos(std::sqrt(1.0 - damping * damping) * w0)
        : -2.0 * std::exp(-damping * w0) * std::cosh(std::sqrt(damping * damping - 1.0) * w0);
    double a2 = std::exp(-2.0 * damping * w0);

    double phi1 = std::sin(w0 / 2.0) * std::sin(w0 / 2.0);
    double phi0 = 1.0 - phi1;
    double phi2 = 4.0 * phi0 * phi1;

    double den0 = (1.0 + a1 + a2) * (1.0 + a1 + a2);
    double den1 = (1.0 - a1 + a2) * (1.0 - a1 + a2);
    double den2 = -4.0 * a2;

    // Same level as the analog filter at the cutoff
    double b0 = q * std::sqrt(den0 * phi0 + den1 * phi1 + den2 * phi2) / (4.0 * phi1);

    return { b0, -2.0 * b0, b0, a1, a2 };
}

// High cut = low-pass, 12 dB per octave
inline Coefficients makeHighCut(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double cosw0 = std::cos(w0);
    double alpha = std::sin(w0) / (2.0 * q);
    double a0 = 1.0 + alpha;
    double b = (1.0 - cosw0) / 2.0;

    return { b / a0, 2.0 * b / a0, b / a0, -2.0 * cosw0 / a0, (1.0 - alpha) / a0 };
}
inline Coefficients makeMatchedHighCut(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double damping = 1.0 / (2.0 * q);

    double a1 = damping <= 1.0
        ? -2.0 * std::exp(-damping * w0) * std::cos(std::sqrt(1.0 - damping * damping) * w0)
        : -2.0 * std::exp(-damping * w0) * std::cosh(std::sqrt(damping * damping - 1.0) * w0);
    double a2 = std::exp(-2.0 * damping * w0);

    double phi1 = std::sin(w0 / 2.0) * std::sin(w0 / 2.0);
    double phi0 = 1.0 - phi1;
    double phi2 = 4.0 * phi0 * phi1;

    double den0 = (1.0 + a1 + a2) * (1.0 + a1 + a2);
    double den1 = (1.0 - a1 + a2) * (1.0 - a1 + a2);
    double den2 = -4.0 * a2;

    // Gain 1 at 0 Hz, same level as the analog filter at the cutoff
    double r1 = (den0 * phi0 + den1 * phi1 + den2 * phi2) * q * q;
    double num1 = std::max(0.0, (r1 - den0 * phi0) / phi1);

    double b0 = 0.5 * (std::sqrt(den0) + std::sqrt(num1));
    double b1 = std::sqrt(den0) - b0;

    return { b0, b1, 0.0, a1, a2 };
}

inline Coefficients makeNotch(double sampleRate, double frequency, double q)
{
    double w0 = 2.0 * pi * frequency / sampleRate;
    double cosw0 = std::cos(w0);
    double alpha = std::sin(w0) / (2.0 * q);
    double a0 = 1.0 + alpha;

    return { 1.0 / a0, -2.0 * cosw0 / a0, 1.0 / a0, -2.0 * cosw0 / a0, (1.0 - alpha) / a0 };
}

enum class Shape { bell, bandPass, lowShelf, highShelf, lowCut, highCut, notch };

inline Coefficients makeCoefficients(Shape shape, bool matched, double sampleRate,
    double frequency, double q, double gainDb)
{
    frequency = std::min(frequency, 0.49 * sampleRate);
    switch (shape)
    {
    case Shape::lowShelf:  return makeLowShelf(sampleRate, frequency, q, gainDb);
    case Shape::highShelf: return makeHighShelf(sampleRate, frequency, q, gainDb);
    case Shape::notch:     return makeNotch(sampleRate, frequency, q);
    case Shape::lowCut:
        return matched ? makeMatchedLowCut(sampleRate, frequency, q)
            : makeLowCut(sampleRate, frequency, q);
    case Shape::highCut:
        return matched ? makeMatchedHighCut(sampleRate, frequency, q)
            : makeHighCut(sampleRate, frequency, q);
    case Shape::bandPass:
        return matched ? makeMatchedBandPass(sampleRate, frequency, q)
            : makeBandPass(sampleRate, frequency, q);
    case Shape::bell:
    default:
        return matched ? makeMatchedBell(sampleRate, frequency, q, gainDb)
            : makeBell(sampleRate, frequency, q, gainDb);
    }
}

inline std::complex<double> response(const Coefficients& c, double frequency, double sampleRate)
{
    double w = 2.0 * pi * frequency / sampleRate;

    std::complex<double> z1 = std::polar(1.0, -w);
    std::complex<double> z2 = std::polar(1.0, -2.0 * w);

    return (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
}

inline double toDb(double magnitude)
{
    return 20.0 * std::log10(magnitude);
}

inline double moveTowards(double current, double target, double maxStep)
{
    if (current < target)
        return std::min(current + maxStep, target);

    return std::max(current - maxStep, target);
}

class Biquad
{
public:
    void setCoefficients(const Coefficients& newCoefficients) { c = newCoefficients; }

    void reset() { x1 = x2 = y1 = y2 = s1 = s2 = 0.0; }

    float processSample(float input)
    {
        double x0 = input;
        double y0 = c.b0 * x0 + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2;

        x2 = x1;
        x1 = x0;
        y2 = y1;
        y1 = y0;

        return (float)y0;
    }

    float processSampleTransposed(float input)
    {
        double x0 = input;
        double y0 = c.b0 * x0 + s1;

        s1 = c.b1 * x0 - c.a1 * y0 + s2;
        s2 = c.b2 * x0 - c.a2 * y0;

        return (float)y0;
    }

private:
    Coefficients c;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;

    // For transposed
    double s1 = 0.0, s2 = 0.0;
};