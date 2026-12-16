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
#include <ctype.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <errno.h>
#include <uxhw.h>
#include <assert.h>
#include <stdbool.h>
#include "utilities.h"
#include "common.h"

/*
 *	The no-OS build has no command line, so it needs no argument parsers.
 */
#ifndef NO_OS_AVAILABLE
/**
 *	@brief	Check that only whitespace is left in a parsed argument.
 *
 *	@param	rest	: The text after the parsed number.
 *	@return		: `true` if `rest` is empty or whitespace, else `false`.
 */
static bool
isOnlyWhitespace(const char *  rest)
{
	while (isspace((unsigned char) *rest))
	{
		rest++;
	}

	return (*rest == '\0');
}

/**
 *	@brief	Parse a whole command-line argument as a finite double.
 *
 *		`parseDoubleChecked()` from the common routines reads the number at
 *		the start of its argument, ignores the rest, and accepts "nan" and
 *		"inf". A command-line value must be one finite number, so here
 *		"0.05oops", "nan" and "inf" are errors. Surrounding whitespace is
 *		allowed.
 *
 *	@param	argument	: The argument.
 *	@param	value		: Receives the value. Left unchanged on error.
 *	@return			: `kCommonConstantReturnTypeSuccess` if successful, else `kCommonConstantReturnTypeError`.
 */
static CommonConstantReturnType
parseCommandLineDouble(const char *  argument, double *  value)
{
	char *  end     = NULL;
	double  parsed  = strtod(argument, &end);

	/*
	 *	`isfinite()` also rejects overflow, where `strtod()` returns HUGE_VAL.
	 *	Underflow gives the closest representable value, which is accepted.
	 */
	if ((end == argument) || !isfinite(parsed) || !isOnlyWhitespace(end))
	{
		return kCommonConstantReturnTypeError;
	}

	*value = parsed;

	return kCommonConstantReturnTypeSuccess;
}
#endif /* NO_OS_AVAILABLE */

void
printUsage(void)
{
	fprintf(stderr, "GCC-PHAT Acoustic Pipe Leak Detection with Signaloid UxHw Distribution Arithmetic\n");
	fprintf(stderr, "\n");
	printCommonUsage();
	fprintf(
		stderr,
		"	[-L, --sensor-separation <surveyed distance between sensors in meters (Default: %d)>]\n"
		"	[-V, --wave-speed <assumed speed of sound in pipe in m/s (Default: %lf)>]\n"
		"	[-d, --leak-distance <distance from sensor 1 to leak in meters (Default: %lf)>]\n"
		"	[-n, --snr <signal-to-noise ratio in dB (Default: %lf)>]\n"
		"	[-w, --weight-type <GCC weight: bcc|phat|scot (Default: phat)>]\n"
		"	[-f, --first-input-variable <true sensor separation, fixed instead of Gauss(L, 0.5): double>]\n"
		"	[-s, --second-input-variable <true wave speed, fixed instead of Gauss(V, 20): double>]\n",
		(int) kDefaultSensorSeparationM,
		kDefaultWaveSpeedMPerS,
		kDefaultLeakDistanceM,
		kDefaultSnrDb
	);
	fprintf(stderr, "\n");

	return;
}

CommonConstantReturnType
setDefaultCommandLineArguments(CommandLineArguments * arguments)
{
	if (arguments == NULL)
	{
		fprintf(stderr, "Error: The provided pointer to arguments is NULL.\n");

		return kCommonConstantReturnTypeError;
	}

	/*
	 *	Older GCC versions have a bug which gives a spurious warning for the C universal zero
	 *	initializer `{0}`. Any workaround makes the code less portable or prevents the common code
	 *	from adding new fields to the `CommonCommandLineArguments` struct. Therefore, we surpress
	 *	this warning.
	 *
	 *	See https://gcc.gnu.org/bugzilla/show_bug.cgi?id=53119.
	 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-braces"
	*arguments = (CommandLineArguments) {
		.common             = (CommonCommandLineArguments) { 0 },
		.kernelParameters   = (KernelParameters) {
			.sensorSeparationM  = (double) kDefaultSensorSeparationM,
			.waveSpeedMPerS     = kDefaultWaveSpeedMPerS,
			.leakDistanceM      = kDefaultLeakDistanceM,
			.snrDb              = kDefaultSnrDb,
			.freqLowHz          = kDefaultFreqLowHz,
			.freqHighHz         = kDefaultFreqHighHz,
			.sampleRate         = kDefaultSampleRate,
			.numSamples         = kDefaultNumSamples,
			.seed               = kDefaultSeed,
			.weightType         = kGccWeightPhat,
		},
	};
#pragma GCC diagnostic pop

	return kCommonConstantReturnTypeSuccess;
}

#ifndef NO_OS_AVAILABLE
/**
 *	@brief	Parse a GCC weight type string.
 *
 *	@param	str		: String to parse ("bcc", "phat", or "scot").
 *	@param	weightType	: Output weight type.
 *	@return			: `kCommonConstantReturnTypeSuccess` if successful.
 */
static CommonConstantReturnType
parseWeightType(const char * str, GccWeightType * weightType)
{
	if (strcmp(str, "bcc") == 0)
	{
		*weightType = kGccWeightBcc;
	}
	else if (strcmp(str, "phat") == 0)
	{
		*weightType = kGccWeightPhat;
	}
	else if (strcmp(str, "scot") == 0)
	{
		*weightType = kGccWeightScot;
	}
	else
	{
		fprintf(stderr, "Error: Unknown weight type \"%s\". Use bcc, phat, or scot.\n", str);

		return kCommonConstantReturnTypeError;
	}

	return kCommonConstantReturnTypeSuccess;
}

#endif

#ifdef NO_OS_AVAILABLE
CommonConstantReturnType
setNoOSCommandLineArguments(CommandLineArguments * arguments)
{
	if (arguments == NULL)
	{
		fprintf(stderr, "Error: The provided pointer to arguments is NULL.\n");

		return kCommonConstantReturnTypeError;
	}

	/*
	 *	Start from the defaults so that every demo-specific field is
	 *	initialized, then override the ones the no-OS build fixes. The
	 *	`common` sub-struct is zeroed by this call, so it is set explicitly
	 *	below.
	 */
	if (setDefaultCommandLineArguments(arguments) != kCommonConstantReturnTypeSuccess)
	{
		return kCommonConstantReturnTypeError;
	}

	arguments->common.numberOfMonteCarloIterations  = 1;
	arguments->common.outputSelect                  = kOutputDistributionIndexMax;
	arguments->common.isTimingEnabled               = false;
	arguments->common.isMonteCarloMode              = false;
	arguments->common.isOutputJSONMode              = false;
	arguments->common.isWriteToFileEnabled          = false;

	return kCommonConstantReturnTypeSuccess;
}
#endif

CommonConstantReturnType
getCommandLineArguments(int argc, char *  argv[], CommandLineArguments *  arguments)
{
#ifdef NO_OS_AVAILABLE
	/*
	 *	The no-OS build has no command line to parse, so ignore `argc` and
	 *	`argv` and use the hard-coded configuration instead.
	 */
	(void) argc;
	(void) argv;

	puts("Using hard coded command line arguments");

	return setNoOSCommandLineArguments(arguments);

#else
	const char *    firstInputVariableArg   = NULL;
	const char *    secondInputVariableArg  = NULL;
	const char *    sensorSeparationArg     = NULL;
	const char *    waveSpeedArg            = NULL;
	const char *    leakDistanceArg         = NULL;
	const char *    snrArg                  = NULL;
	const char *    weightTypeArg           = NULL;

	if (arguments == NULL)
	{
		fprintf(stderr, "Error: The provided pointer to arguments is NULL.\n");

		return kCommonConstantReturnTypeError;
	}

	if (setDefaultCommandLineArguments(arguments) != kCommonConstantReturnTypeSuccess)
	{
		return kCommonConstantReturnTypeError;
	}

	DemoOption options[] = {
		{ .opt = "f", .optAlternative = "first-input-variable",  .hasArg = true, .foundArg = &firstInputVariableArg,  .foundOpt = NULL },
		{ .opt = "s", .optAlternative = "second-input-variable", .hasArg = true, .foundArg = &secondInputVariableArg, .foundOpt = NULL },
		{ .opt = "L", .optAlternative = "sensor-separation",     .hasArg = true, .foundArg = &sensorSeparationArg,    .foundOpt = NULL },
		{ .opt = "V", .optAlternative = "wave-speed",            .hasArg = true, .foundArg = &waveSpeedArg,           .foundOpt = NULL },
		{ .opt = "d", .optAlternative = "leak-distance",         .hasArg = true, .foundArg = &leakDistanceArg,        .foundOpt = NULL },
		{ .opt = "n", .optAlternative = "snr",                   .hasArg = true, .foundArg = &snrArg,                 .foundOpt = NULL },
		{ .opt = "w", .optAlternative = "weight-type",           .hasArg = true, .foundArg = &weightTypeArg,          .foundOpt = NULL },
		{ 0 },
	};

	if (parseArgs(argc, argv, &arguments->common, options) != kCommonConstantReturnTypeSuccess)
	{
		fprintf(stderr, "Error: Parsing command line arguments failed.\n");
		printUsage();

		return kCommonConstantReturnTypeError;
	}

	if (arguments->common.isHelpEnabled)
	{
		printUsage();

		exit(EXIT_SUCCESS);
	}

	/*
	 *	If no output is selected, set `outputSelect` to `kOutputDistributionIndexMax`.
	 *	This triggers the demo to compute all outputs.
	 */
	if (!arguments->common.isOutputSelected)
	{
		arguments->common.outputSelect = kOutputDistributionIndexMax;
	}

	/*
	 *	When `outputSelect` is set to `kOutputDistributionIndexMax`, we cannot be
	 *	in Monte Carlo mode.
	 */
	if (arguments->common.outputSelect == kOutputDistributionIndexMax)
	{
		if (arguments->common.isMonteCarloMode)
		{
			fprintf(stderr, "Error: Please select a single output when in Monte Carlo mode.\n");

			return kCommonConstantReturnTypeError;
		}
	}
	/*
	 *	Selected output can never be greater than `kOutputDistributionIndexMax`.
	 */
	else if (arguments->common.outputSelect > kOutputDistributionIndexMax)
	{
		fprintf(stderr, "Error: Wrong output selection.\n");

		return kCommonConstantReturnTypeError;
	}

	/*
	 *	Monte Carlo mode does not support input from file.
	 */
	if ((arguments->common.isMonteCarloMode) && (arguments->common.isInputFromFileEnabled))
	{
		fprintf(stderr, "Error: Monte Carlo mode does not support input from file.\n");

		return kCommonConstantReturnTypeError;
	}

	arguments->kernelParameters.isInputFromFileEnabled = arguments->common.isInputFromFileEnabled;

	if (arguments->common.isVerbose)
	{
		fprintf(stderr, "Warning: Verbose mode not supported. Continuing in non-verbose mode.\n");
	}

	if (sensorSeparationArg != NULL)
	{
		double sensorSeparation;

		if (parseCommandLineDouble(sensorSeparationArg, &sensorSeparation) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: Sensor separation must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		if (sensorSeparation <= 0.0)
		{
			fprintf(stderr, "Error: Sensor separation must be positive.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.sensorSeparationM = sensorSeparation;
	}

	if (waveSpeedArg != NULL)
	{
		double waveSpeed;

		if (parseCommandLineDouble(waveSpeedArg, &waveSpeed) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: Wave speed must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		if (waveSpeed <= 0.0)
		{
			fprintf(stderr, "Error: Wave speed must be positive.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.waveSpeedMPerS = waveSpeed;
	}

	if (leakDistanceArg != NULL)
	{
		double leakDistance;

		if (parseCommandLineDouble(leakDistanceArg, &leakDistance) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: Leak distance must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		if (leakDistance < 0.0)
		{
			fprintf(stderr, "Error: Leak distance must be non-negative.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.leakDistanceM = leakDistance;
	}

	if (snrArg != NULL)
	{
		double snr;

		if (parseCommandLineDouble(snrArg, &snr) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: SNR must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.snrDb = snr;
	}

	if (weightTypeArg != NULL)
	{
		if (parseWeightType(weightTypeArg, &arguments->kernelParameters.weightType) != kCommonConstantReturnTypeSuccess)
		{
			printUsage();

			return kCommonConstantReturnTypeError;
		}
	}

	if (firstInputVariableArg != NULL)
	{
		double firstInputVariable;

		if (parseCommandLineDouble(firstInputVariableArg, &firstInputVariable) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: First input variable (sensor separation) must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		if (firstInputVariable <= 0.0)
		{
			fprintf(stderr, "Error: First input variable (sensor separation) must be positive.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.inputVariables[kInputDistributionIndexSensorSeparation]     = firstInputVariable;
		arguments->kernelParameters.isInputVariableSet[kInputDistributionIndexSensorSeparation] = true;
	}

	if (secondInputVariableArg != NULL)
	{
		double secondInputVariable;

		if (parseCommandLineDouble(secondInputVariableArg, &secondInputVariable) != kCommonConstantReturnTypeSuccess)
		{
			fprintf(stderr, "Error: Second input variable (wave speed) must be a real number.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		if (secondInputVariable <= 0.0)
		{
			fprintf(stderr, "Error: Second input variable (wave speed) must be positive.\n");
			printUsage();

			return kCommonConstantReturnTypeError;
		}

		arguments->kernelParameters.inputVariables[kInputDistributionIndexWaveSpeed]        = secondInputVariable;
		arguments->kernelParameters.isInputVariableSet[kInputDistributionIndexWaveSpeed]    = true;
	}

	return kCommonConstantReturnTypeSuccess;

#endif
}
