# Source code

## main.c
Entry point. It parses the command-line arguments, calls the UxHw or the
Monte Carlo kernel, and prints the results.

## kernel.c/h
These define the output table, which maps each `-S` index to the model
quantity it reports, and the kernel inputs. They contain the input
distributions, `gccEvaluateModel()`, which computes the true delay from the
true sensor separation and wave speed, runs the estimator (signal synthesis,
GCC and peak search) over it with `UxHwDoublePropagateFunction()`, and locates
the leak, and the kernel entry points `calculateOutputUxHw()` and
`calculateOutputMonteCarlo()`, which draw the fixed noise realization once.

## gcc-phat-uxhw.c/h
The UxHw kernel. It evaluates the model once, with no loop over samples, and
reports the selected output or both outputs.

## gcc-phat-monte-carlo.c/h
The Monte Carlo kernel. It loops over the iterations, draws fresh inputs on
every one, reuses the same noise realization, and stores one output sample
per iteration.

## gcc-phat.c/h
The generalized cross-correlation: the FFT of the two sensor signals, the
band-limited cross-power spectrum, the BCC, PHAT or SCOT weighting, the
inverse FFT, and the peak search.

## synthetic-signals.c/h
The synthetic sensor signals. `generateSyntheticNoise()` draws one fixed
realization of band-limited leak noise and of white sensor noise from a seeded
SplitMix64 generator. `generateSyntheticLeakSignals()` delays and attenuates
the leak noise for each sensor and adds the sensor noise at the requested SNR.

## pipe-leakLocalization.c/h
The leak position from the sensor separation, the wave speed and the time
delay.

## utilities.c/h
These contain utility methods for parsing, setting, and reporting
the usage of demo-specific command-line arguments of C/C++ demo applications.
These methods call similar methods from `common.c` for handling
command-line arguments common to all of our C/C++ demo applications.

## common.c/h
These contain utility methods for parsing, setting, and reporting
the usage of command-line arguments common to all of our C/C++ demo applications,
as well as other methods that we commonly use across our
C/C++ demo applications, e.g., standard methods for I/O handling. These
source files are symlinks to the original files contained in the repository
[Signaloid-Demo-CommonUtilityRoutines](https://github.com/signaloid/Signaloid-Demo-CommonUtilityRoutines)
which is included as a submodule in `submodules/common`.

## uxhw.c/h
These contain methods that implement the probabilistic versions of the methods
in the UxHw API (e.g., `UxHwDoubleGaussDist`) and uses the GNU Scientific Library (GSL)
random number generators to achieve that. This allows building our C/C++ demo applications
natively (i.e., on conventional architectures) and running native Monte Carlo evaluations
of our C/C++ demo applications without modifying the source code.
These source files are symlinks to the original files and are contained in the repository
[Signaloid-Demo-UxHwCompatibilityForNativeExecution](https://github.com/signaloid/Signaloid-Demo-UxHwCompatibilityForNativeExecution)
which is included as a submodule in `submodules/compat`.

## kiss_fft.c/h, _kiss_fft_guts.h, kiss_fft_log.h
The KISS FFT library. These source files are symlinks to the original files in
the repository [kissfft](https://github.com/mborgerding/kissfft), which is
included as a submodule in `submodules/kissfft`. KISS FFT is distributed under
the BSD 3-Clause License, see `submodules/kissfft/COPYING`.

## config.mk
Signaloid cores use this file to identify the source codes they will use when
building the C/C++ demo application. It also sets `kiss_fft_scalar` to
`double`.

# To Build Natively on Non-Signaloid Platforms
From the repository root, run:
```
make local-build
```
This builds the executable `demo-native-mc`. See the top-level `README.md`
for the prerequisites on Linux and macOS.
