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

#pragma once

#include <stdlib.h>

/**
 *	@brief	One fixed realization of the leak noise and of the sensor noise.
 *
 *		The realization is drawn once, from a pseudo-random generator seeded
 *		with the kernel's seed, and reused for every delay the kernel tries.
 *		The two sensor signals are then a deterministic function of the
 *		delay, which lets the caller propagate an uncertain delay through
 *		the whole estimator with `UxHwDoublePropagateFunction()`.
 */
typedef struct
{
	size_t      fftSize;            /* Spectrum length: the next power of 2 from `numSamples` */
	size_t      numSamples;         /* Samples per sensor signal */
	double *    leakSpectrumReal;   /* Leak noise spectrum, real part (band-limited) */
	double *    leakSpectrumImag;   /* Leak noise spectrum, imaginary part (band-limited) */
	double *    sensorNoise1;       /* Unit-variance noise of sensor 1 */
	double *    sensorNoise2;       /* Unit-variance noise of sensor 2 */
} SyntheticNoise;

/**
 *	@brief	Draw the noise realization.
 *
 *	@param	noise		: The realization to fill. Release it with `freeSyntheticNoise()`.
 *	@param	numSamples	: Number of samples per sensor signal.
 *	@param	sampleRate	: Sampling rate in Hz.
 *	@param	freqLowHz	: Lower frequency bound of leak noise (Hz).
 *	@param	freqHighHz	: Upper frequency bound of leak noise (Hz).
 *	@param	seed		: Seed of the realization.
 */
void
generateSyntheticNoise(
	SyntheticNoise *    noise,
	size_t              numSamples,
	double              sampleRate,
	double              freqLowHz,
	double              freqHighHz,
	unsigned int        seed);

/**
 *	@brief	Release the buffers of a noise realization.
 *
 *	@param	noise	: The realization.
 */
void
freeSyntheticNoise(SyntheticNoise * noise);

/**
 *	@brief	Generate synthetic leak signals for two sensors from a fixed noise realization.
 *
 *	@param	sig1				: Output buffer for sensor 1 signal (`noise->numSamples` values, pre-allocated).
 *	@param	sig2				: Output buffer for sensor 2 signal (`noise->numSamples` values, pre-allocated).
 *	@param	noise				: The noise realization.
 *	@param	sampleRate			: Sampling rate in Hz.
 *	@param	differentialDelaySeconds	: Arrival time at sensor 2 minus arrival time at sensor 1 (seconds).
 *	@param	distanceToSensor1M		: Distance from the leak to sensor 1, for the 1/distance attenuation (meters).
 *	@param	distanceToSensor2M		: Distance from the leak to sensor 2, for the 1/distance attenuation (meters).
 *	@param	snrDb				: Signal-to-noise ratio in dB.
 */
void
generateSyntheticLeakSignals(
	double *                sig1,
	double *                sig2,
	const SyntheticNoise *  noise,
	double                  sampleRate,
	double                  differentialDelaySeconds,
	double                  distanceToSensor1M,
	double                  distanceToSensor2M,
	double                  snrDb);
