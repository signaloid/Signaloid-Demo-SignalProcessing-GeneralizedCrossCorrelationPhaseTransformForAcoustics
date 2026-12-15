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

/*
 *	Output table, input distributions, model evaluation and kernel entry
 *	points. The mode-specific kernels are in gcc-phat-uxhw.c and
 *	gcc-phat-monte-carlo.c.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <uxhw.h>
#include "kernel.h"
#include "gcc-phat.h"
#include "gcc-phat-uxhw.h"
#include "gcc-phat-monte-carlo.h"
#include "pipe-leakLocalization.h"
#include "synthetic-signals.h"
#include "common.h"

const GccOutput kGccOutputs[kOutputDistributionIndexMax] = {
	[kOutputDistributionIndexTimeDelay] =    {
		.quantity   = kGccQuantityTimeDelay,
	},
	[kOutputDistributionIndexLeakPosition] = {
		.quantity   = kGccQuantityLeakPosition,
	},
};

/**
 *	@brief	Arguments of the `UxHwDoublePropagateFunction()` callback.
 */
typedef struct
{
	const KernelParameters *    parameters;
	const SyntheticNoise *      noise;
} TimeDelayCallbackArguments;

/**
 *	@brief	Run the whole estimator for one value of the true delay: synthesize the two
 *		sensor signals and estimate their delay with GCC-PHAT. Every quantity here
 *		is a plain value, so the peak search in `gccPhatEstimateDelay()` is exact.
 *
 *	@param	parameters		: The kernel parameters.
 *	@param	noise			: The fixed noise realization.
 *	@param	trueDelaySeconds	: True arrival time at sensor 2 minus arrival time at sensor 1 (seconds).
 *	@return	double			: Estimated time delay in seconds.
 */
static double
estimateTimeDelayForTrueDelay(
	const KernelParameters *    parameters,
	const SyntheticNoise *      noise,
	double                      trueDelaySeconds)
{
	size_t      numSamples  = parameters->numSamples;
	double *    sig1        = (double *) checkedCalloc(numSamples, sizeof(double), __FILE__, __LINE__);
	double *    sig2        = (double *) checkedCalloc(numSamples, sizeof(double), __FILE__, __LINE__);

	/*
	 *	The 1/distance attenuations use the nominal geometry. A gain on one channel
	 *	does not move the cross-correlation peak, so only the delay carries the
	 *	uncertainty of the pipe into the estimate.
	 */
	generateSyntheticLeakSignals(
		sig1,
		sig2,
		noise,
		parameters->sampleRate,
		trueDelaySeconds,
		parameters->leakDistanceM,
		parameters->sensorSeparationM - parameters->leakDistanceM,
		parameters->snrDb
	);

	GccPhatResult result = gccPhatEstimateDelay(
		sig1,
		sig2,
		numSamples,
		parameters->sampleRate,
		parameters->freqLowHz,
		parameters->freqHighHz,
		parameters->weightType
	);

	free(sig1);
	free(sig2);

	return result.timeDelay;
}

/**
 *	@brief	`UxHwDoublePropagateFunction()` callback: estimated delay as a function of the true delay.
 *
 *	@param	args		: Pointer to a `TimeDelayCallbackArguments`.
 *	@param	input		: One value: the true delay in seconds.
 *	@param	sizeOfInput	: Number of inputs (1).
 *	@param	output		: One value: the estimated delay in seconds.
 *	@param	sizeOfOutput	: Number of outputs (1).
 */
static void
estimateTimeDelayCallback(
	void *      args,
	double *    input,
	size_t      sizeOfInput,
	double *    output,
	size_t      sizeOfOutput)
{
	const TimeDelayCallbackArguments * arguments = (const TimeDelayCallbackArguments *) args;

	(void) sizeOfInput;
	(void) sizeOfOutput;

	output[0] = estimateTimeDelayForTrueDelay(arguments->parameters, arguments->noise, input[0]);

	return;
}

/**
 *	@brief	Calculate the time delay estimate using GCC-PHAT on synthetic signals.
 *
 *		The true sensor separation and wave speed are uncertain, and they reach the
 *		signals only through the true delay (L - 2 d) / v, with d the leak distance
 *		from sensor 1. The estimator, from signal synthesis to the peak search, is
 *		propagated over that one uncertain value with `UxHwDoublePropagateFunction()`,
 *		which runs it once per support point of the true delay, so the peak search
 *		compares plain values.
 *
 *	@param	parameters		: The kernel parameters.
 *	@param	noise			: The fixed noise realization.
 *	@param	sensorSeparation	: True distance between the sensors (meters).
 *	@param	waveSpeed		: True speed of sound in the pipe (m/s).
 *	@return	double			: Estimated time delay in seconds.
 */
static double
calculateTimeDelay(
	const KernelParameters *    parameters,
	const SyntheticNoise *      noise,
	double                      sensorSeparation,
	double                      waveSpeed)
{
	TimeDelayCallbackArguments  callbackArguments   = { .parameters = parameters, .noise = noise };
	double                      trueDelaySeconds    = (sensorSeparation - 2.0 * parameters->leakDistanceM) / waveSpeed;
	double                      estimatedDelay      = 0.0;

	UxHwDoublePropagateFunction(
		estimateTimeDelayCallback,
		&callbackArguments,
		&trueDelaySeconds,
		1,
		&estimatedDelay,
		1
	);

	return estimatedDelay;
}

/**
 *	@brief	Draw the recorded leak noise and sensor noise: one realization, drawn
 *		once per run and shared by every evaluation of the model.
 *
 *	@param	parameters	: The kernel parameters.
 *	@param	noise		: The realization to fill. Release it with `freeSyntheticNoise()`.
 */
static void
generateNoiseRealization(
	const KernelParameters *    parameters,
	SyntheticNoise *            noise)
{
	generateSyntheticNoise(
		noise,
		parameters->numSamples,
		parameters->sampleRate,
		parameters->freqLowHz,
		parameters->freqHighHz,
		parameters->seed
	);

	return;
}

void
gccSetInputVariables(
	const KernelParameters *    parameters,
	double *                    inputVariables)
{
	/*
	 *	Inputs read from the input file replace all the inputs.
	 */
	if (parameters->isInputFromFileEnabled)
	{
		for (size_t ii = 0; ii < kInputDistributionIndexMax; ++ii)
		{
			inputVariables[ii] = parameters->inputVariables[ii];
		}

		return;
	}

	/*
	 *	True sensor separation: Gauss(L, 0.5), with L the surveyed value. The survey
	 *	error has a standard deviation of 0.5 m.
	 */
	if (parameters->isInputVariableSet[kInputDistributionIndexSensorSeparation])
	{
		inputVariables[kInputDistributionIndexSensorSeparation] = parameters->inputVariables[kInputDistributionIndexSensorSeparation];
	}
	else
	{
		inputVariables[kInputDistributionIndexSensorSeparation] = UxHwDoubleGaussDist(
			parameters->sensorSeparationM,
			0.5
		);
	}

	/*
	 *	True wave speed: Gauss(v, 20), with v the assumed value. The pipe material, wall
	 *	thickness and soil coupling are not known exactly.
	 */
	if (parameters->isInputVariableSet[kInputDistributionIndexWaveSpeed])
	{
		inputVariables[kInputDistributionIndexWaveSpeed] = parameters->inputVariables[kInputDistributionIndexWaveSpeed];
	}
	else
	{
		inputVariables[kInputDistributionIndexWaveSpeed] = UxHwDoubleGaussDist(
			parameters->waveSpeedMPerS,
			20.0
		);
	}

	return;
}

GccModelResult
gccEvaluateModel(
	const KernelParameters *    parameters,
	const SyntheticNoise *      noise,
	const double *              inputVariables)
{
	GccModelResult result;

	result.timeDelay = calculateTimeDelay(
		parameters,
		noise,
		inputVariables[kInputDistributionIndexSensorSeparation],
		inputVariables[kInputDistributionIndexWaveSpeed]
	);

	/*
	 *	The leak position is computed the way an operator would compute it, from the
	 *	measured delay and the surveyed separation and assumed wave speed. Its spread
	 *	is the localization error that the survey and wave speed errors cause.
	 */
	result.leakPosition = computeLeakPosition(
		parameters->sensorSeparationM,
		parameters->waveSpeedMPerS,
		result.timeDelay
	);

	return result;
}

double
gccOutputValue(GccModelResult result, size_t outputIndex)
{
	switch (kGccOutputs[outputIndex].quantity)
	{
		case kGccQuantityLeakPosition:
			return result.leakPosition;

		case kGccQuantityTimeDelay:
		default:
			return result.timeDelay;
	}
}

void
calculateOutputUxHw(
	const KernelParameters *    parameters,
	size_t                      outputSelect,
	double *                    outputVariables)
{
	SyntheticNoise noise;

	if (outputSelect > (size_t) kOutputDistributionIndexMax)
	{
		return;
	}

	generateNoiseRealization(parameters, &noise);
	gccCalculateOutputUxHw(parameters, &noise, outputSelect, outputVariables);
	freeSyntheticNoise(&noise);

	return;
}

void
calculateOutputMonteCarlo(
	const KernelParameters *    parameters,
	size_t                      outputSelect,
	size_t                      numberOfMonteCarloIterations,
	double *                    outputVariables,
	double *                    monteCarloOutputSamples)
{
	SyntheticNoise noise;

	/*
	 *	The argument parser rejects the all-outputs index together with -M,
	 *	so exactly one output is selected here.
	 */
	if ((outputSelect >= (size_t) kOutputDistributionIndexMax) || (numberOfMonteCarloIterations == 0))
	{
		return;
	}

	generateNoiseRealization(parameters, &noise);
	gccCalculateOutputMonteCarlo(
		parameters,
		&noise,
		outputSelect,
		numberOfMonteCarloIterations,
		monteCarloOutputSamples
	);
	freeSyntheticNoise(&noise);

	outputVariables[outputSelect] = monteCarloOutputSamples[numberOfMonteCarloIterations - 1];

	return;
}
