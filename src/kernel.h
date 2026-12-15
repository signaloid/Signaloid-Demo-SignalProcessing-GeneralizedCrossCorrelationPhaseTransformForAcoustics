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
 *	Kernel interface: the output table, the kernel parameters, the shared
 *	model evaluation, and one entry point per execution mode.
 */

#pragma once

#include <stdlib.h>
#include <stdbool.h>
#include "gcc-phat.h"
#include "synthetic-signals.h"

typedef enum
{
	kInputDistributionIndexSensorSeparation = 0,
	kInputDistributionIndexWaveSpeed,
	kInputDistributionIndexMax,
} InputDistributionIndex;

/*
 *	The -S indices. Keep this in step with kGccOutputs in kernel.c.
 */
typedef enum
{
	kOutputDistributionIndexTimeDelay = 0,
	kOutputDistributionIndexLeakPosition,
	kOutputDistributionIndexMax,
} OutputDistributionIndex;

/*
 *	The quantities that one evaluation of the model produces.
 */
typedef enum
{
	kGccQuantityTimeDelay = 0,
	kGccQuantityLeakPosition,
} GccQuantity;

/*
 *	One output: the model quantity that the -S index reports.
 */
typedef struct
{
	GccQuantity quantity;
} GccOutput;

/*
 *	The outputs, in -S order.
 */
extern const GccOutput kGccOutputs[kOutputDistributionIndexMax];

/*
 *	The result of one evaluation of the model.
 */
typedef struct
{
	/*
	 *	Time delay between the two sensor signals, in seconds.
	 */
	double timeDelay;

	/*
	 *	Distance from sensor 1 to the leak, in meters.
	 */
	double leakPosition;
} GccModelResult;

/**
 *	@brief	Kernel parameters. The caller populates them, so the kernels do
 *		not depend on the demo's command-line arguments.
 *
 *		`sensorSeparationM` and `waveSpeedMPerS` are the surveyed sensor
 *		separation and the assumed wave speed: the means of the default
 *		input distributions of the true values, and the values that the
 *		leak position formula uses. `seed` selects the fixed noise
 *		realization (the recording). For each input variable, if
 *		`isInputVariableSet[i]` is true the kernel uses the fixed value
 *		`inputVariables[i]` instead. If `isInputFromFileEnabled` is true,
 *		`inputVariables` holds all the inputs, as read from the input file
 *		before the kernel runs.
 */
typedef struct
{
	double          sensorSeparationM;
	double          waveSpeedMPerS;
	double          leakDistanceM;
	double          snrDb;
	double          freqLowHz;
	double          freqHighHz;
	double          sampleRate;
	size_t          numSamples;
	unsigned int    seed;
	GccWeightType   weightType;
	double          inputVariables[kInputDistributionIndexMax];
	bool            isInputVariableSet[kInputDistributionIndexMax];
	bool            isInputFromFileEnabled;
} KernelParameters;

/**
 *	@brief	Set the input variables: from the input file, to the fixed values
 *		in `parameters`, or to their default distributions.
 *
 *	@param	parameters	: The kernel parameters.
 *	@param	inputVariables	: Array of `kInputDistributionIndexMax` to fill.
 */
void
gccSetInputVariables(
	const KernelParameters *    parameters,
	double *                    inputVariables);

/**
 *	@brief	Evaluate the model once: compute the true delay from the true
 *		sensor separation and wave speed, run the estimator (signal
 *		synthesis, GCC and peak search) over it, and locate the leak.
 *
 *	@details The estimator runs inside `UxHwDoublePropagateFunction()`,
 *		once per support point of the true delay on the Signaloid
 *		platform, and once per call when running natively, where each
 *		uncertain value is one random sample and one call is one Monte
 *		Carlo iteration. Shared by both kernels.
 *
 *	@param	parameters	: The kernel parameters.
 *	@param	noise		: The fixed noise realization.
 *	@param	inputVariables	: The input variables (true sensor separation, true wave speed).
 *	@return			: The time delay and the leak position.
 */
GccModelResult
gccEvaluateModel(
	const KernelParameters *    parameters,
	const SyntheticNoise *      noise,
	const double *              inputVariables);

/**
 *	@brief	Select the quantity that one output reports.
 *
 *	@param	result		: The model result.
 *	@param	outputIndex	: The -S index.
 *	@return			: The selected quantity.
 */
double
gccOutputValue(GccModelResult result, size_t outputIndex);

/**
 *	@brief	UxHw calculation. Evaluates the model once, with no loop over
 *		samples, and reports the selected output or every output.
 *
 *	@param	parameters	: The kernel parameters.
 *	@param	outputSelect	: The -S index, or `kOutputDistributionIndexMax` for all.
 *	@param	outputVariables	: Array of `kOutputDistributionIndexMax` to fill.
 */
void
calculateOutputUxHw(
	const KernelParameters *    parameters,
	size_t                      outputSelect,
	double *                    outputVariables);

/**
 *	@brief	Monte Carlo calculation. Runs `numberOfMonteCarloIterations`
 *		evaluations of the model for the single selected output.
 *
 *	@details One sample per iteration goes into `monteCarloOutputSamples`.
 *		The sample of the last iteration goes into
 *		`outputVariables[outputSelect]`.
 *
 *	@param	parameters			: The kernel parameters.
 *	@param	outputSelect			: The -S index.
 *	@param	numberOfMonteCarloIterations	: Number of Monte Carlo iterations.
 *	@param	outputVariables			: Array of `kOutputDistributionIndexMax` to fill.
 *	@param	monteCarloOutputSamples		: Filled with one sample per iteration.
 */
void
calculateOutputMonteCarlo(
	const KernelParameters *    parameters,
	size_t                      outputSelect,
	size_t                      numberOfMonteCarloIterations,
	double *                    outputVariables,
	double *                    monteCarloOutputSamples);
