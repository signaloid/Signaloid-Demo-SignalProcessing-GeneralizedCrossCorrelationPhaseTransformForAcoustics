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

typedef enum
{
	kGccWeightBcc = 0,  /* Basic cross-correlation (no weighting) */
	kGccWeightPhat,     /* Phase transform: W = 1/|G12| */
	kGccWeightScot,     /* Smoothed coherence: W = 1/sqrt(G11*G22) */
} GccWeightType;

typedef struct
{
	double timeDelay;       /* Estimated tau in seconds */
} GccPhatResult;

/**
 *	@brief	Estimate time delay between two signals using GCC-PHAT.
 *
 *	@param	sig1		: First sensor signal.
 *	@param	sig2		: Second sensor signal.
 *	@param	numSamples	: Number of samples in each signal.
 *	@param	sampleRate	: Sampling rate in Hz.
 *	@param	freqLowHz	: Lower frequency bound for band-pass filter.
 *	@param	freqHighHz	: Upper frequency bound for band-pass filter.
 *	@param	weightType	: GCC weighting method to apply.
 *	@return	GccPhatResult	: Estimated time delay.
 */
GccPhatResult
gccPhatEstimateDelay(
	double *        sig1,
	double *        sig2,
	size_t          numSamples,
	double          sampleRate,
	double          freqLowHz,
	double          freqHighHz,
	GccWeightType   weightType);
