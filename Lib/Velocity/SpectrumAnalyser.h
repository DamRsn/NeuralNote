#ifndef SpectrumAnalyser_h
#define SpectrumAnalyser_h

#include <cstdint>
#include <span>
#include <vector>

#include <JuceHeader.h>

/** One-sided power spectrum, scaled so that a sinusoid of amplitude A sums to A² over its peak. */
struct PowerSpectrum {
    std::vector<float> bins;
    double binWidthHz = 0.0;

    /** Total power of the bins centred within [inLowHz, inHighHz]. */
    double sumBand(double inLowHz, double inHighHz) const;
};

/**
 * Hann-windowed power spectra of any part of a signal.
 *
 * Works with a few window lengths chosen up front. Each is kept exact in seconds and zero-padded to
 * a power of two, so the frequency resolution is the same at every sample rate. The most recent
 * spectra are remembered: notes struck together, or close by on the same time grid, read the same
 * ones.
 */
class SpectrumAnalyser
{
public:
    /**
     * @param inSamples Borrowed, must outlive this object. Non-finite samples count as zeros.
     * @param inSampleRate In Hz.
     * @param inWindowSeconds The window lengths getSpectrum() can use, in seconds.
     */
    SpectrumAnalyser(std::span<const float> inSamples, double inSampleRate, std::span<const double> inWindowSeconds);

    /**
     * @param inWindowIndex Position of the wanted length in the constructor's inWindowSeconds.
     * @param inStartSample First sample of the window. Anything outside the signal counts as zeros.
     * @return The spectrum, valid until the next call.
     */
    const PowerSpectrum& getSpectrum(size_t inWindowIndex, int64_t inStartSample);

private:
    /** Everything that depends only on the window length. */
    struct Plan {
        Plan(int inWindowSamples, int inFftOrder);

        juce::dsp::FFT fft;
        std::vector<float> window;
        double powerScale = 0.0;
    };

    struct CachedSpectrum {
        bool isValid = false;
        size_t windowIndex = 0;
        int64_t startSample = 0;
        PowerSpectrum spectrum;
    };

    static constexpr size_t CACHE_SIZE = 16;

    void _compute(const Plan& inPlan, int64_t inStartSample, PowerSpectrum& outSpectrum);

    std::span<const float> mSamples;
    double mSampleRate;

    std::vector<Plan> mPlans;
    std::vector<float> mFftBuffer;

    std::vector<CachedSpectrum> mCache;
    size_t mNextCacheSlot = 0;
};

#endif // SpectrumAnalyser_h
