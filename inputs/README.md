# Input Files

## `input.csv`
This CSV file holds one sample for each of the two input variables of this demo. These are the true sensor separation in meters (`sensorSeparation`) and the true wave speed in m/s (`waveSpeed`). The demo reads them when you pass `-i inputs/input.csv`. Input from file does not work with Monte Carlo mode (`-M`).

The headers must match `expectedInputHeaders` in `src/main.c`. The order of the headers is not important.

Without `-i`, the demo uses Gaussian distributions centered on the surveyed sensor separation (`-L`) and the assumed wave speed (`-V`). `-f, --first-input-variable` and `-s, --second-input-variable` fix the true sensor separation and the true wave speed instead. The options `-L`, `-V`, `-d`, `-n` and `-w` set the other parameters. See the main `README.md` for details.
