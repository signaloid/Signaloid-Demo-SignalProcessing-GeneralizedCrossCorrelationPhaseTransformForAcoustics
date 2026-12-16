[<img src="https://assets.signaloid.io/add-to-signaloid-cloud-logo-dark-latest.png#gh-dark-mode-only" alt="[Add to signaloid.io]" height="30">](https://signaloid.io/repositories?connect=https://github.com/signaloid/Signaloid-Demo-SignalProcessing-GeneralizedCrossCorrelationPhaseTransformForAcoustics#gh-dark-mode-only)
[<img src="https://assets.signaloid.io/add-to-signaloid-cloud-logo-light-latest.png#gh-light-mode-only" alt="[Add to signaloid.io]" height="30">](https://signaloid.io/repositories?connect=https://github.com/signaloid/Signaloid-Demo-SignalProcessing-GeneralizedCrossCorrelationPhaseTransformForAcoustics#gh-light-mode-only)

# GCC-PHAT Acoustic Pipe Leak Detection

Leak localization in a water pipe from two acoustic sensors, by Generalized Cross-Correlation with Phase Transform (GCC-PHAT), carrying the uncertainty of the sensor separation and the wave speed through to the leak position.

## Overview

A leak in a pressurized water pipe produces broadband noise that travels along the pipe in both directions. Two sensors placed on either side of the suspected leak record that noise. When the leak is closer to one sensor, its noise arrives there first, and the cross-correlation of the two recordings peaks at the difference in arrival times. The leak position follows from that time delay, the sensor separation, and the speed of sound in the pipe.

The sensor separation comes from a survey and the wave speed depends on the pipe material and its condition, so neither is known exactly. This application declares the true sensor separation and the true wave speed as distributions. They set the delay that the sensors record, so the application reports the distribution of the estimated time delay, and the distribution of the leak position that an operator computes from it, not just a single distance.

When running on the Signaloid UxHw acceleration platform, the application carries each input as a distribution and evaluates the whole pipeline once, with no sampling loop. The same source code also runs natively as a Monte Carlo simulation, using the UxHw® compatibility layer with the GNU Scientific Library (GSL).

### Features

This application calculates:
- **Time delay**: The delay between the two sensor signals, from the peak of their weighted cross-correlation. Its distribution comes from the uncertain true delay, which depends on the true sensor separation and wave speed. Three weightings are available: basic cross-correlation (BCC), phase transform (PHAT), and smoothed coherence transform (SCOT).
- **Leak position**: The distance from sensor 1 to the leak, computed from the time delay with the surveyed sensor separation and the assumed wave speed. Its spread is the localization error that the survey error and the wave speed error cause.

The two sensor signals are synthetic: one fixed recording of band-limited leak noise from a leak at a chosen position, delayed between the sensors by the true delay, with sensor noise at a chosen signal-to-noise ratio (SNR).

## Getting started

### Cloning the repository

The correct way to clone this repository to get the submodules is:
```sh
git clone --recursive git@github.com:signaloid/Signaloid-Demo-SignalProcessing-GeneralizedCrossCorrelationPhaseTransformForAcoustics.git
```

If you forgot to clone with `--recursive` and end up with empty submodule directories, you can remedy this with:
```sh
git submodule update --init
```

## Running on Signaloid Cloud Developer Platform

To run this application on the [Signaloid Cloud Developer Platform](https://signaloid.io), you need a Signaloid account. You can sign up using [this link](https://get.signaloid.io).

Once you have an account, click the "add to signaloid.io" button at the top of this README to connect this repository to the platform and run the application.

### Choosing a core

The default core, a C0Pro Rome core at precision 64, gives accurate results for both outputs. These results were checked against a native Monte Carlo reference with 100,000 samples:

| Core type | Outputs it supports |
|---|---|
| Rome (dependency tracking `None` or `Basic`) | Both, with every weighting. The means and standard deviations are within about 1 percent of a standard deviation of the reference, and the 5th, 50th and 95th percentiles within two samples of the time delay (250 µs, under a tenth of a standard deviation). |
| Athens (dependency tracking `None` or `Basic`) | Both, with the same accuracy as Rome. |
| Mercury | Both, with the same accuracy as Rome. |
| Europa, Jupiter | Not evaluated. |

The time delay is a whole number of samples (125 µs) on every core, as it is in Monte Carlo, so its distribution and the leak position distribution are sets of discrete values 125 µs and 3 cm apart.

## Running locally

You can compile and run this application locally as a native Monte Carlo implementation using GSL to generate samples.

### Prerequisites

The native build needs GNU Make, a C compiler, and GSL.

On Linux (Debian/Ubuntu):
```bash
sudo apt-get install -y build-essential libgsl-dev
```

On macOS, install the Xcode Command Line Tools and then install GSL with [Homebrew](https://brew.sh):
```bash
xcode-select --install
brew install gsl
```

### Compilation

From the repository root:
```bash
make local-build
```

This builds the native Monte Carlo executable `demo-native-mc` at the repository root, against the UxHw compatibility shim in `submodules/compat`. Run `make clean` to remove the build artifacts.

### Execution

Run in Monte Carlo mode with 10,000 iterations for the leak position:
```bash
./demo-native-mc -M 10000 -S 1
```

Use SCOT weighting at an SNR of 0 dB:
```bash
./demo-native-mc -M 10000 -S 1 -w scot -n 0
```

The results are in `data.out`.
The first line has the execution time in microseconds.
The next lines have the output samples, one per iteration.
Monte Carlo mode needs a single output (`-S 0` or `-S 1`).

> **Note:** Without `-M`, the native build evaluates the outputs once, with a *single sample* from the compatibility layer, so each output prints one sample. The distributional result comes from running on the Signaloid platform. Use Monte Carlo mode (`-M N`) for a representative native result.

## Command-line options

| Short | Long | Type | Default | Description |
|-------|------|------|---------|-------------|
| `-S` | `--select-output` | int | all outputs | Select an output, 0 or 1, or 2 for all outputs. See [Outputs](#outputs) |
| `-L` | `--sensor-separation` | double | 100 | Surveyed distance between the two sensors, in meters. The mean of the true sensor separation |
| `-V` | `--wave-speed` | double | 480 | Assumed speed of sound in the pipe, in m/s. The mean of the true wave speed |
| `-d` | `--leak-distance` | double | 35 | Distance from sensor 1 to the leak, in meters, used to generate the signals |
| `-n` | `--snr` | double | 10 | Signal-to-noise ratio of the sensor signals, in dB |
| `-w` | `--weight-type` | string | `phat` | Cross-correlation weighting: `bcc`, `phat` or `scot` |
| `-f` | `--first-input-variable` | double | - | Use this fixed true sensor separation instead of a distribution |
| `-s` | `--second-input-variable` | double | - | Use this fixed true wave speed instead of a distribution |
| `-i` | `--input` | string | - | Read the true sensor separation and the true wave speed from a CSV file. See [`inputs/README.md`](inputs/README.md). Not supported with `-M` |
| `-o` | `--output` | string | - | Write the outputs to a CSV file. Not supported with `-M` |
| `-M` | `--multiple-executions` | int | 1 | Number of Monte Carlo iterations (only needed for local execution) |
| `-T` | `--time` | flag | false | Print the execution time of the kernel |
| `-j` | `--json` | flag | false | Print the outputs in JSON format |
| `-h` | `--help` | flag | false | Display the help message |

**Note**: When running on Signaloid's platform, do not set `-M`. The platform's distribution arithmetic gives the output distributions in a single execution, and `-M` selects the sample-statistics path, which would report a variance of zero.

## Outputs

| `-S` | Output | Type | Description |
|------|--------|------|-------------|
| 0 | `timeDelay` | Distribution | Time delay between the two sensor signals, in seconds, from the peak of the weighted cross-correlation. Negative when the leak is closer to sensor 1. |
| 1 | `leakPosition` | Distribution | Distance from sensor 1 to the leak, in meters, from the time delay, the surveyed sensor separation and the assumed wave speed. |
| 2 | All outputs (default) | | |

Both outputs come from the same evaluation of the model, so the leak position uses the time delay that `-S 0` reports. The leak position formula uses the surveyed separation and the assumed wave speed, which are fixed values, so the spread of the leak position comes entirely from the time delay (see [Inputs](#inputs)).

## Model

### Leak localization

With the sensors a distance $L$ apart, a leak at distance $d$ from sensor 1 is $L - d$ from sensor 2. Its noise reaches sensor 2 a time

$$\tau = \frac{(L - d) - d}{v}$$

after sensor 1, where $v$ is the speed of sound in the pipe. Solving for the leak position gives

$$d = \frac{L - v\,\tau}{2}$$

The application reports $\tau$ with the opposite sign, as the lag at which the cross-correlation of sensor 1 against sensor 2 peaks, and computes the leak position as

$$d = \frac{L + v\,\tau}{2}$$

### Inputs

| Input | Distribution | Meaning |
|---|---|---|
| True sensor separation $L_\text{true}$ | Gaussian, mean $L$ = 100 m (`-L`), standard deviation 0.5 m | The surveyed separation $L$ has a survey error |
| True wave speed $v_\text{true}$ | Gaussian, mean $v$ = 480 m/s (`-V`), standard deviation 20 m/s | The assumed wave speed $v$ is uncertain, because the pipe material, wall thickness and soil coupling are not known exactly |

`-f` and `-s` replace either input by a fixed value, and `-i` reads both from a file.

The true values set the delay that the sensors record:

$$\tau_\text{true} = \frac{L_\text{true} - 2d}{v_\text{true}}$$

The operator does not know the true values. The leak position formula therefore uses the surveyed separation $L$ and the assumed wave speed $v$, so the spread of the leak position is the localization error that the survey error and the wave speed error cause.

### Synthetic signals

The leak noise and the sensor noise are one fixed realization, the same recording on every run and on every Monte Carlo iteration. It is drawn once, from a SplitMix64 pseudo-random generator with a fixed seed. Each frequency bin of the leak noise in the 50 Hz to 500 Hz band gets a Gaussian magnitude and a uniform phase, and each sample of the two sensor noises is Gaussian.

Sensor 1 receives the leak noise attenuated by $1/d$. Sensor 2 receives it attenuated by $1/(L - d)$ and delayed by $\tau_\text{true}$, as a linear phase shift. An inverse FFT gives 8192 samples per sensor at 8 kHz, and each sensor then adds its noise, scaled to the requested SNR. The attenuations use the nominal geometry, because a gain on one channel does not move the cross-correlation peak. The only uncertain quantity that reaches the signals is therefore $\tau_\text{true}$.

### Generalized cross-correlation

The time delay is estimated in five steps [1]:
1. Take the FFTs $X_1$ and $X_2$ of the two recordings, zero-padded to 16384 samples.
2. Form the cross-power spectrum $G_{12}[k] = X_1[k]\,X_2^*[k]$, keeping only the 50 Hz to 500 Hz band.
3. Weight each bin by $W[k]$:
	- BCC: $W = 1$.
	- PHAT: $W = 1 / |G_{12}|$, which keeps only the phase and sharpens the peak.
	- SCOT: $W = 1 / \sqrt{|X_1|^2\,|X_2|^2}$. For a single pair of spectra this has the same value as the PHAT weight.
4. Take the inverse FFT to get the cross-correlation $y[m]$.
5. Find the lag $m_0$ of its largest value. The time delay is $m_0 / f_s$, where $f_s$ is the sampling rate, so it is a multiple of one sample (125 µs).

### Propagating the true delay through the estimator

The estimator, from the signal synthesis to the peak search, is a function of the single uncertain value $\tau_\text{true}$. The application runs it inside `UxHwDoublePropagateFunction`, with $\tau_\text{true}$ as the only input. On the Signaloid platform this evaluates the estimator once for each point of the support of the $\tau_\text{true}$ distribution, and gives the distribution of the time delay. Natively, it evaluates the estimator once per Monte Carlo iteration.

## Implementation details

### One model, two backends

The model is written once, against the UxHw API, and both kernels call it through `gccEvaluateModel()` in `kernel.c`:

- **Monte Carlo** (native build, GSL compatibility layer): every UxHw distribution constructor returns one random sample, so each iteration of the Monte Carlo kernel in `gcc-phat-monte-carlo.c` draws fresh inputs and evaluates the model once, with the same noise realization.
- **Distributional** (Signaloid platform): the same calls operate on full distributions, so the UxHw kernel in `gcc-phat-uxhw.c` evaluates the model once and gives the distribution of each output.

The output table `kGccOutputs` in `kernel.c` maps each `-S` index to the model quantity it reports.

### FFT

The FFTs use [KISS FFT](https://github.com/mborgerding/kissfft) [2], included as a submodule in `submodules/kissfft`. It is built with `kiss_fft_scalar` set to `double`, in both `src/config.mk` and the `Makefile`, so that the FFT and the rest of the pipeline work in double precision.

## Expected results

Native Monte Carlo, 100,000 iterations, `GSL_RNG_SEED=1`, default options:

| `-S` | Output | Mean | Standard deviation | 5th percentile | 95th percentile |
|------|--------|------|--------------------|----------------|-----------------|
| 0 | `timeDelay` | −0.06259 s | 2.81 ms | −0.06738 s | −0.05813 s |
| 1 | `leakPosition` | 34.98 m | 0.675 m | 33.83 m | 36.05 m |

At the default SNR of 10 dB the cross-correlation peaks at the sample nearest to $-\tau_\text{true}$. The time delay therefore follows $\tau_\text{true}$, whose standard deviation is about $\sqrt{(0.5/480)^2 + (20 \times 0.0625/480)^2} = 2.80$ ms, and the leak position standard deviation is $480/2 \times 2.81$ ms $= 0.675$ m. BCC, PHAT and SCOT give the same distribution at this SNR.

The estimate holds down to an SNR of about −10 dB with the fixed recording. At −20 dB the sensor noise produces a larger peak at a lag of about −30 ms, so the estimate stays near −0.030 s for every true delay, and the leak position is wrong by about 8 m.

## Repository structure

```
.
├── README.md                     # This file
├── Makefile                      # Native Monte Carlo build (make local-build)
├── signaloid.yaml                # Signaloid platform configuration
├── inputs/                       # Example input file for -i
├── src/
│   ├── main.c                    # Entry point and output handling
│   ├── kernel.c                  # Output table, inputs, model evaluation, kernel entry points
│   ├── gcc-phat-uxhw.c           # UxHw kernel (one distributional pass)
│   ├── gcc-phat-monte-carlo.c    # Monte Carlo kernel (one sample per iteration)
│   ├── gcc-phat.c                # FFTs, cross-spectrum, weighting, inverse FFT and peak search
│   ├── synthetic-signals.c       # Fixed noise realization and the synthetic sensor signals
│   ├── pipe-leakLocalization.c   # Leak position from the time delay
│   ├── utilities.c               # Command-line parsing
│   └── config.mk                 # Source list for the Signaloid build
└── submodules/
    ├── common/                   # Command-line parsing and output routines
    ├── compat/                   # UxHw compatibility layer for native builds
    └── kissfft/                  # KISS FFT library
```

## References

1. C. H. Knapp and G. C. Carter, "The generalized correlation method for estimation of time delay," IEEE Transactions on Acoustics, Speech, and Signal Processing, vol. 24, no. 4, pp. 320–327, 1976.
2. M. Borgerding, "KISS FFT," [github.com/mborgerding/kissfft](https://github.com/mborgerding/kissfft).
3. [Signaloid Developer Documentation](https://docs.signaloid.io)
4. [UxHw API Reference](https://docs.signaloid.io/docs/uxhw-api/)

## License

See [LICENSE](LICENSE).

The FFT in this application is [KISS FFT](https://github.com/mborgerding/kissfft), Copyright (c) 2003-2010 Mark Borgerding, which is distributed under the BSD 3-Clause License. It is included as the submodule `submodules/kissfft`, whose `COPYING` file and source files carry its notice. The `src/kiss_fft*` files are links into the submodule.
