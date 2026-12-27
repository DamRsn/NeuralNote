#include "SpectrumAnalyser.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace
{
constexpr int MIN_WINDOW_SAMPLES = 16;
} // namespace

double PowerSpectrum::sumBand(double inLowHz, double inHighHz) const
{
    const auto num_bins = static_cast<int64_t>(bins.size());
    const auto first = std::max<int64_t>(0, static_cast<int64_t>(std::ceil(inLowHz / binWidthHz)));
    const auto last = std::min(num_bins - 1, static_cast<int64_t>(std::floor(inHighHz / binWidthHz)));

    double sum = 0.0;

    for (int64_t bin = first; bin <= last; ++bin) {
        sum += static_cast<double>(bins[static_cast<size_t>(bin)]);
    }

    return sum;
}

SpectrumAnalyser::Plan::Plan(int inWindowSamples, int inFftOrder)
    : fft(inFftOrder)
    , window(static_cast<size_t>(inWindowSamples))
{
    juce::dsp::WindowingFunction<float>::fillWindowingTables(
        window.data(), window.size(), juce::dsp::WindowingFunction<float>::hann, false);

    const double window_energy = std::transform_reduce(
        window.begin(), window.end(), 0.0, std::plus<>(), [](float inValue) { return std::pow(inValue, 2.0); });

    // Parseval: a sinusoid of amplitude A puts A² / 4 * fftSize * windowEnergy in its positive peak.
    powerScale = 4.0 / (window_energy * fft.getSize());
}

SpectrumAnalyser::SpectrumAnalyser(std::span<const float> inSamples,
                                   double inSampleRate,
                                   std::span<const double> inWindowSeconds)
    : mSamples(inSamples)
    , mSampleRate(inSampleRate)
    , mCache(CACHE_SIZE)
{
    int max_fft_size = 0;

    for (double seconds: inWindowSeconds) {
        const int window_samples = std::max(MIN_WINDOW_SAMPLES, juce::roundToInt(seconds * inSampleRate));
        const int fft_order = juce::findHighestSetBit(static_cast<uint32_t>(juce::nextPowerOfTwo(window_samples)));

        const auto& plan = mPlans.emplace_back(window_samples, fft_order);
        max_fft_size = std::max(max_fft_size, plan.fft.getSize());
    }

    // juce::dsp::FFT works in place on twice its size.
    mFftBuffer.resize(2 * static_cast<size_t>(max_fft_size));
}

const PowerSpectrum& SpectrumAnalyser::getSpectrum(size_t inWindowIndex, int64_t inStartSample)
{
    for (const auto& cached: mCache) {
        if (cached.isValid && cached.windowIndex == inWindowIndex && cached.startSample == inStartSample) {
            return cached.spectrum;
        }
    }

    auto& slot = mCache[mNextCacheSlot];
    mNextCacheSlot = (mNextCacheSlot + 1) % mCache.size();

    _compute(mPlans[inWindowIndex], inStartSample, slot.spectrum);
    slot.isValid = true;
    slot.windowIndex = inWindowIndex;
    slot.startSample = inStartSample;

    return slot.spectrum;
}

void SpectrumAnalyser::_compute(const Plan& inPlan, int64_t inStartSample, PowerSpectrum& outSpectrum)
{
    const auto num_samples = static_cast<int64_t>(mSamples.size());
    const auto window_size = static_cast<int64_t>(inPlan.window.size());

    std::fill(mFftBuffer.begin(), mFftBuffer.end(), 0.0f);

    const int64_t first = std::max<int64_t>(0, -inStartSample);
    const int64_t end = std::min(window_size, num_samples - inStartSample);

    for (int64_t i = first; i < end; ++i) {
        const float sample = mSamples[static_cast<size_t>(inStartSample + i)];

        if (std::isfinite(sample)) {
            mFftBuffer[static_cast<size_t>(i)] = sample * inPlan.window[static_cast<size_t>(i)];
        }
    }

    // Leaves the real and imaginary parts of each bin side by side.
    inPlan.fft.performRealOnlyForwardTransform(mFftBuffer.data(), true);

    outSpectrum.binWidthHz = mSampleRate / inPlan.fft.getSize();
    outSpectrum.bins.resize(static_cast<size_t>(inPlan.fft.getSize() / 2 + 1));

    for (size_t bin = 0; bin < outSpectrum.bins.size(); ++bin) {
        const float real = mFftBuffer[2 * bin];
        const float imag = mFftBuffer[2 * bin + 1];
        outSpectrum.bins[bin] = static_cast<float>(static_cast<double>(real * real + imag * imag) * inPlan.powerScale);
    }
}
