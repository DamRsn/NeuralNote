//
// Created by Damien Ronssin on 05.03.23.
//

#include "Resampler.h"

void Resampler::prepareToPlay(double inSourceSampleRate, int inMaxBlockSize, double inTargetSampleRate)
{
    mSourceSampleRate = inSourceSampleRate;
    mTargetSampleRate = inTargetSampleRate;
    mSpeedRatio = mSourceSampleRate / mTargetSampleRate;

    // Up to about two output samples' worth of input is left over from one block to the next.
    const int max_left_over = 2 * (static_cast<int>(std::ceil(mSpeedRatio)) + mInitPadding) + 1;
    mInternalBuffer.setSize(1, inMaxBlockSize + max_left_over);

    // Lowpass filter stuffs
    if (mTargetSampleRate < mSourceSampleRate) {
        auto filter_coeffs = juce::dsp::FilterDesign<float>::designIIRLowpassHighOrderButterworthMethod(
            static_cast<float>(mTargetSampleRate / 2.0), mSourceSampleRate, 4);

        mLowpassFilters.resize(static_cast<size_t>(filter_coeffs.size()));

        for (size_t i = 0; i < mLowpassFilters.size(); i++) {
            mLowpassFilters[i].coefficients = filter_coeffs[(int) i];
        }
    } else {
        // Remove elements from vector (set size to 0)
        mLowpassFilters.clear();
    }

    reset();
}

void Resampler::reset()
{
    mInternalBuffer.clear();
    mNumInputSamplesAvailable = mInitPadding;
    mInterpolator.reset();

    for (auto& lowpass_filter: mLowpassFilters)
        lowpass_filter.reset();
}

int Resampler::processBlock(const float* inBuffer, float* outBuffer, int inNumSamples)
{
    return processBlock(&inBuffer, 1, outBuffer, inNumSamples);
}

int Resampler::processBlock(const float* const* inChannels, int inNumChannels, float* outBuffer, int inNumSamples)
{
    jassert(mNumInputSamplesAvailable + inNumSamples <= mInternalBuffer.getNumSamples());
    jassert(inNumChannels >= 1);

    float* internal_buffer_ptr = mInternalBuffer.getWritePointer(0);

    // Averaged, not summed: a downmix that can exceed the input's peak would clip a hot master, and
    // the model is sensitive to level.
    const float scale = 1.0f / static_cast<float>(inNumChannels);

    for (int i = 0; i < inNumSamples; i++) {
        float sum = 0.0f;

        for (int ch = 0; ch < inNumChannels; ch++) {
            sum += inChannels[ch][i];
        }

        internal_buffer_ptr[mNumInputSamplesAvailable + i] = sum * scale;
    }

    // Lowpass filter if necessary
    if (mTargetSampleRate < mSourceSampleRate) {
        for (int i = 0; i < inNumSamples; i++) {
            for (auto& lowpass_filter: mLowpassFilters) {
                internal_buffer_ptr[mNumInputSamplesAvailable + i] =
                    lowpass_filter.processSample(internal_buffer_ptr[mNumInputSamplesAvailable + i]);
            }
        }
    }

    mNumInputSamplesAvailable += inNumSamples;

    int num_out_samples_to_produce = static_cast<int>(std::floor(mNumInputSamplesAvailable / mSpeedRatio));

    int num_input_samples_used =
        mInterpolator.process(mSpeedRatio, mInternalBuffer.getReadPointer(0), outBuffer, num_out_samples_to_produce);

    jassert(num_input_samples_used <= mNumInputSamplesAvailable);

    mNumInputSamplesAvailable -= num_input_samples_used;

    for (int i = 0; i < mNumInputSamplesAvailable; i++) {
        mInternalBuffer.setSample(0, i, mInternalBuffer.getSample(0, i + num_input_samples_used));
    }

    return num_out_samples_to_produce;
}

int Resampler::getNumOutSamplesOnNextProcessBlock(int inNumSamples) const
{
    return static_cast<int>(std::floor((mNumInputSamplesAvailable + inNumSamples) / mSpeedRatio));
}
