/*
 *	Copyright (c) 2026, Signaloid.
 *
 *	Permission is hereby granted, free of charge, to any person obtaining a copy
 *	of this software and associated documentation files (the "Software"), to deal
 *	in the Software without restriction, including without limitation the rights
 *	to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *	copies of the Software, and to permit persons to whom the Software is
 *	furnished to do so, subject to the following conditions:
 *
 *	The above copyright notice and this permission notice shall be included in all
 *	copies or substantial portions of the Software.
 *
 *	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *	IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *	FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *	AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *	LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *	OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *	SOFTWARE.
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "synthetic-signals.h"
#include "common.h"

#define kiss_fft_scalar double
#include "kiss_fft.h"

#ifndef M_PI
 #define M_PI 3.14159265358979323846
#endif

/*
 *	Constants of the SplitMix64 generator that draws the noise realization.
 */
static const uint64_t   kSplitMixIncrement      = 0x9E3779B97F4A7C15ull;
static const uint64_t   kSplitMixMultiplier1    = 0xBF58476D1CE4E5B9ull;
static const uint64_t   kSplitMixMultiplier2    = 0x94D049BB133111EBull;
static const double     kTwoToMinus53           = 1.0 / 9007199254740992.0;

/**
 *	@brief	Find the smallest power of 2 greater than or equal to n.
 *
 *	@param	n	: Input value.
 *	@return	size_t	: Next power of 2.
 */
static size_t
nextPow2(size_t n)
{
	size_t power = 1;

	while (power < n)
	{
		power <<= 1;
	}

	return power;
}

/**
 *	@brief	Draw a uniform variate in the open interval (0, 1) from a SplitMix64 generator.
 *
 *	@param	state	: Generator state, advanced by one step.
 *	@return	double	: The uniform variate.
 */
static double
nextUniform(uint64_t * state)
{
	uint64_t z = (*state += kSplitMixIncrement);

	z   = (z ^ (z >> 30)) * kSplitMixMultiplier1;
	z   = (z ^ (z >> 27)) * kSplitMixMultiplier2;
	z   = z ^ (z >> 31);

	return ((double) (z >> 11) + 0.5) * kTwoToMinus53;
}

/**
 *	@brief	Draw a standard Gaussian variate (Box-Muller).
 *
 *	@param	state	: Generator state, advanced by two steps.
 *	@return	double	: The Gaussian variate.
 */
static double
nextGaussian(uint64_t * state)
{
	const double    uniform1    = nextUniform(state);
	const double    uniform2    = nextUniform(state);

	return sqrt(-2.0 * log(uniform1)) * cos(2.0 * M_PI * uniform2);
}

void
generateSyntheticNoise(
	SyntheticNoise *    noise,
	size_t              numSamples,
	double              sampleRate,
	double              freqLowHz,
	double              freqHighHz,
	unsigned int        seed)
{
	uint64_t    randomState     = (uint64_t) seed;
	size_t      fftSize         = nextPow2(numSamples);
	double      freqResolution  = sampleRate / (double) fftSize;

	noise->fftSize          = fftSize;
	noise->numSamples       = numSamples;
	noise->leakSpectrumReal = (double *) checkedCalloc(fftSize, sizeof(double), __FILE__, __LINE__);
	noise->leakSpectrumImag = (double *) checkedCalloc(fftSize, sizeof(double), __FILE__, __LINE__);
	noise->sensorNoise1     = (double *) checkedCalloc(numSamples, sizeof(double), __FILE__, __LINE__);
	noise->sensorNoise2     = (double *) checkedCalloc(numSamples, sizeof(double), __FILE__, __LINE__);

	/*
	 *	Random complex spectrum of the leak noise, band-limited to the passband.
	 */
	for (size_t kk = 0; kk < fftSize; kk++)
	{
		double freq = (kk <= fftSize / 2)
		        ? (double) kk * freqResolution
		        : (double) (fftSize - kk) * freqResolution;

		if ((freq >= freqLowHz) && (freq <= freqHighHz))
		{
			double  magnitude   = nextGaussian(&randomState);
			double  phase       = 2.0 * M_PI * nextUniform(&randomState);

			noise->leakSpectrumReal[kk] = magnitude * cos(phase);
			noise->leakSpectrumImag[kk] = magnitude * sin(phase);
		}
	}

	/*
	 *	Unit-variance sensor noise, scaled to the SNR when the signals are made.
	 */
	for (size_t ii = 0; ii < numSamples; ii++)
	{
		noise->sensorNoise1[ii] = nextGaussian(&randomState);
		noise->sensorNoise2[ii] = nextGaussian(&randomState);
	}

	return;
}

void
freeSyntheticNoise(SyntheticNoise * noise)
{
	free(noise->leakSpectrumReal);
	free(noise->leakSpectrumImag);
	free(noise->sensorNoise1);
	free(noise->sensorNoise2);

	return;
}

void
generateSyntheticLeakSignals(
	double *                sig1,
	double *                sig2,
	const SyntheticNoise *  noise,
	double                  sampleRate,
	double                  differentialDelaySeconds,
	double                  distanceToSensor1M,
	double                  distanceToSensor2M,
	double                  snrDb)
{
	size_t  fftSize     = noise->fftSize;
	size_t  numSamples  = noise->numSamples;

	/*
	 *	Delay in samples between sensor 1 and sensor 2. With d1 the distance from the
	 *	leak to sensor 1 and d2 = L - d1, the delay is (d2 - d1) / v = (L - 2*d1) / v.
	 *	Positive delay means sig2 arrives later.
	 */
	double delaySamples = differentialDelaySeconds * sampleRate;

	/*
	 *	Attenuation factors (simple 1/distance model).
	 */
	double  attenuation1    = (distanceToSensor1M > 0.01) ? 1.0 / distanceToSensor1M : 100.0;
	double  attenuation2    = (distanceToSensor2M > 0.01) ? 1.0 / distanceToSensor2M : 100.0;

	kiss_fft_cpx *  sig1Freq    = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  sig2Freq    = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  sig1Time    = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  sig2Time    = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);

	/*
	 *	Create sig1 and sig2 in frequency domain by applying delay via phase shift.
	 *	sig1 receives the signal with no additional delay (direct path attenuation only).
	 *	sig2 receives the signal delayed by delaySamples.
	 */
	for (size_t kk = 0; kk < fftSize; kk++)
	{
		/*
		 *	Phase shift for delay: exp(-j * 2*pi * k * delay / N), with k the signed
		 *	frequency index (k - N above N/2). The delay is not a whole number of
		 *	samples in general, and only the signed index gives both halves of the
		 *	spectrum the same delay.
		 */
		double  signedIndex = (kk <= fftSize / 2) ? (double) kk : (double) kk - (double) fftSize;
		double  phaseShift  = -2.0 * M_PI * signedIndex * delaySamples / (double) fftSize;
		double  cosPhase    = cos(phaseShift);
		double  sinPhase    = sin(phaseShift);
		double  noiseReal   = noise->leakSpectrumReal[kk];
		double  noiseImag   = noise->leakSpectrumImag[kk];

		/*
		 *	sig1 = attenuation1 * noise (no delay).
		 */
		sig1Freq[kk].r  = attenuation1 * noiseReal;
		sig1Freq[kk].i  = attenuation1 * noiseImag;

		/*
		 *	sig2 = attenuation2 * noise * exp(-j*2*pi*k*delay/N).
		 */
		sig2Freq[kk].r  = attenuation2 * (noiseReal * cosPhase - noiseImag * sinPhase);
		sig2Freq[kk].i  = attenuation2 * (noiseReal * sinPhase + noiseImag * cosPhase);
	}

	/*
	 *	Inverse FFT to get time-domain signals.
	 */
	kiss_fft_cfg fftInverse = kiss_fft_alloc((int) fftSize, 1, NULL, NULL);

	kiss_fft(fftInverse, sig1Freq, sig1Time);
	kiss_fft(fftInverse, sig2Freq, sig2Time);

	/*
	 *	Normalize and copy to output buffers.
	 */
	double  invN        = 1.0 / (double) fftSize;
	double  signalPower = 0.0;

	for (size_t ii = 0; ii < numSamples; ii++)
	{
		sig1[ii]    = sig1Time[ii].r * invN;
		sig2[ii]    = sig2Time[ii].r * invN;
		signalPower += sig1[ii] * sig1[ii] + sig2[ii] * sig2[ii];
	}

	signalPower /= (2.0 * (double) numSamples);

	/*
	 *	Add Gaussian noise at specified SNR.
	 */
	double  snrLinear   = pow(10.0, snrDb / 10.0);
	double  noiseStdDev = sqrt(signalPower / snrLinear);

	for (size_t ii = 0; ii < numSamples; ii++)
	{
		sig1[ii]    += noiseStdDev * noise->sensorNoise1[ii];
		sig2[ii]    += noiseStdDev * noise->sensorNoise2[ii];
	}

	/*
	 *	Free allocations.
	 */
	free(fftInverse);
	free(sig1Freq);
	free(sig2Freq);
	free(sig1Time);
	free(sig2Time);

	return;
}
