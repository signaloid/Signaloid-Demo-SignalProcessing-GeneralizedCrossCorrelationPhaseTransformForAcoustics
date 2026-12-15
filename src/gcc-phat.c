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
#include <stdlib.h>
#include <string.h>
#include "gcc-phat.h"
#include "common.h"

#define kiss_fft_scalar double
#include "kiss_fft.h"

/**
 *	@brief	Find the smallest power of 2 greater than or equal to n.
 *
 *	@param	n	: Input value.
 *	@return	size_t	: Next power of 2.
 */
static size_t
nextPowerOf2(size_t n)
{
	size_t power = 1;

	while (power < n)
	{
		power <<= 1;
	}

	return power;
}

GccPhatResult
gccPhatEstimateDelay(
	double *        sig1,
	double *        sig2,
	size_t          numSamples,
	double          sampleRate,
	double          freqLowHz,
	double          freqHighHz,
	GccWeightType   weightType)
{
	GccPhatResult   result          = { .timeDelay = 0.0 };
	size_t          fftSize         = nextPowerOf2(2 * numSamples);
	double          freqResolution  = sampleRate / (double) fftSize;

	/*
	 *	Allocate time-domain buffers (zero-padded).
	 */
	kiss_fft_cpx *  timeDomain1     = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  freqDomain1     = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  crossSpectrum   = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);
	kiss_fft_cpx *  corrTimeDomain  = (kiss_fft_cpx *) checkedCalloc(fftSize, sizeof(kiss_fft_cpx), __FILE__, __LINE__);

	/*
	 *	Copy signals into complex time-domain buffers.
	 */
	for (size_t ii = 0; ii < numSamples; ii++)
	{
		/*
		 *	Pack the two real signals into one complex buffer (sig1 + i * sig2),
		 *	so that one forward FFT gives both spectra.
		 */
		timeDomain1[ii].r   = sig1[ii];
		timeDomain1[ii].i   = sig2[ii];
	}

	/*
	 *	Compute forward FFTs.
	 */
	kiss_fft_cfg    fftForward  = kiss_fft_alloc((int) fftSize, 0, NULL, NULL);
	kiss_fft_cfg    fftInverse  = kiss_fft_alloc((int) fftSize, 1, NULL, NULL);

	kiss_fft(fftForward, timeDomain1, freqDomain1);

	/*
	 *	Compute cross-power spectrum with band-pass filtering and weighting.
	 *	G12[k] = FFT1[k] * conj(FFT2[k])
	 */
	for (size_t kk = 0; kk < fftSize; kk++)
	{
		double freq = (kk <= fftSize / 2)
		        ? (double) kk * freqResolution
		        : (double) (fftSize - kk) * freqResolution;

		/*
		 *	Band-pass filter: zero out bins outside the passband.
		 */
		if ((freq < freqLowHz) || (freq > freqHighHz))
		{
			crossSpectrum[kk].r = 0.0;
			crossSpectrum[kk].i = 0.0;
			continue;
		}

		/*
		 *	Separate the two real-signal spectra from the packed FFT Z:
		 *	FFT1[k] = (Z[k] + conj(Z[N-k])) / 2, FFT2[k] = (Z[k] - conj(Z[N-k])) / (2i).
		 */
		size_t          mirror  = (kk == 0) ? 0 : (fftSize - kk);
		double          zr      = freqDomain1[kk].r;
		double          zi      = freqDomain1[kk].i;
		double          wr      = freqDomain1[mirror].r;
		double          wi      = freqDomain1[mirror].i;
		kiss_fft_cpx    f1      = { .r = 0.5 * (zr + wr), .i = 0.5 * (zi - wi) };
		kiss_fft_cpx    f2      = { .r = 0.5 * (zi + wi), .i = 0.5 * (wr - zr) };

		/*
		 *	Cross-power spectrum: G12 = FFT1 * conj(FFT2).
		 */
		double  realPart    = f1.r * f2.r + f1.i * f2.i;
		double  imagPart    = f1.i * f2.r - f1.r * f2.i;

		/*
		 *	Apply weighting.
		 */
		double weight = 1.0;

		if (weightType == kGccWeightPhat)
		{
			double magnitude = sqrt(realPart * realPart + imagPart * imagPart);

			if (magnitude > 1e-20)
			{
				weight = 1.0 / magnitude;
			}
		}
		else if (weightType == kGccWeightScot)
		{
			double  power1      = f1.r * f1.r + f1.i * f1.i;
			double  power2      = f2.r * f2.r + f2.i * f2.i;
			double  denominator = sqrt(power1 * power2);

			if (denominator > 1e-20)
			{
				weight = 1.0 / denominator;
			}
		}

		crossSpectrum[kk].r = realPart * weight;
		crossSpectrum[kk].i = imagPart * weight;
	}

	/*
	 *	Inverse FFT to get cross-correlation.
	 */
	kiss_fft(fftInverse, crossSpectrum, corrTimeDomain);

	/*
	 *	Find peak in cross-correlation.
	 *	Handle wrap-around: if peak index > N/2, the delay is negative.
	 *	The kernel calls this function inside `UxHwDoublePropagateFunction()`, once
	 *	per support point of the true delay, so the comparison is between plain values.
	 */
	size_t  peakIndex   = 0;
	double  peakValue   = -1e30;

	for (size_t ii = 0; ii < fftSize; ii++)
	{
		double val = corrTimeDomain[ii].r;

		if (val > peakValue)
		{
			peakValue   = val;
			peakIndex   = ii;
		}
	}

	/*
	 *	Convert peak index to time delay (seconds).
	 *	Positive index < N/2 means sig2 leads sig1 (positive delay).
	 *	Index > N/2 wraps around to negative delay.
	 */
	double delay;

	if (peakIndex <= fftSize / 2)
	{
		delay = (double) peakIndex / sampleRate;
	}
	else
	{
		delay = ((double) peakIndex - (double) fftSize) / sampleRate;
	}

	result.timeDelay = delay;

	/*
	 *	Free allocations.
	 */
	free(fftForward);
	free(fftInverse);
	free(timeDomain1);
	free(freqDomain1);
	free(crossSpectrum);
	free(corrTimeDomain);

	return result;
}
