# MUPAGE : a MUon GEnerator from PArametric formulas. 

The MUPAGE code was developed for the production of atmospheric 
muon bundles on the underwater detector CAN surface, without a
full Monte Carlo simulation but using parametric formulas described in Ref. [1].

The first release was written by G. Carminati, M. Bazzotti, A. Margiotta, M. Spurio in 2007 within the ANTARES Collaboration and described in Ref. [2].

The code is maintained by the KM3NeT collaboration since v3r5.

**Update Dec. 2026: a PONE dedicated rewrite to allow running mupage as a tray module.**

# Getting started

To build IceTray compatible MUPAGE, an icetray image and configured environment is required for the code to be used as a tray module.
Old standalone mupage was preserved in standalone/ for now, to verify the new codes are working as intended. To build the old mupage executable,
run:
```
./standalone/build.sh
```
Below I include some instructions to build the new IceTray-compatible MUPAGE: once it becomes a part of the container I can remove this.
For now, I will include this for developers to be able to test it before it is included in the icetray container.

### Build with CMake

Preliminary steps: clone the repo, and enter an icetray apptainer environment, with variables such as $I3_SRC and $I3_BUILD correctly
pointing to the source and build directories of mupage

Then, to build the Icetray-compatible mupage with CMake use : 
```
cmake ${I3_SRC}
cmake --build ${I3_BUILD} --target MUPAGE MUPAGE-pybindings
```

# New code structure

```
MUPAGE/
├── CMakeLists.txt                  builds libMUPAGE.so and _MUPAGE.so  (adapt to your flagship tree)
├── python/__init__.py              makes `from icecube import MUPAGE` load the library
├── public/MUPAGE/
│   ├── MUPAGEGenerator.h           the I3Module (declaration)
│   └── GeneratedEvent.h            plain structs shared by core and module (no IceTray types)
├── private/MUPAGE/
│   ├── MUPAGEGenerator.cxx         NEW  the I3Module: parameters, Configure, DAQ, I3 conversion
│   ├── EventCollector.hh           NEW  OutputWriter that stores events as plain structs
│   ├── Generator.cc/.hh            NEW  main() of mupage.cc, turned into RunGenerator()
│   ├── ParseArgs.cc/.hh            NEW  ParseArgs() of mupage.cc, moved verbatim (+1 line)
│   ├── Muons, Random, EventTime, Vector, OutputWriter, Parameters.cc   UNCHANGED
│   ├── Parameters.hh               2 small edits (see below)
│   └── CLI11.hpp                   UNCHANGED (was externals/CLI)
├── private/pybindings/MUPAGE.cxx   NEW  loads libMUPAGE (no custom classes to expose)
├── resources/{data,example}        parameter files, example tray script
└── standalone/                     the classic mupage.exe, built from the SAME core; not part of IceTray
    ├── mupage.cc  OutputWriterNative.*  build.sh  run_checks.sh  test_collector.cc  benchmark/
```

the following files:
```
libMUPAGE.so
_MUPAGE.so
```
are created upon compilation instead of the old executable. This allows the runnning of mupage as a tray module.

The file `MupageGenerator.cxx` contains the `I3Module` which is called from python. The `Configure()` class method
first loads the input parameters parsed from python. These consist of parameters such as the number of events to generate,
the random seed, the output file, the parameter file to use, some booleans to store additional information 
in output (`StoreHeader` and `StoreConfiguration`),and finally `ExtraArgs` - here the user can parse simulation details
such as can height, minimum and maximum multiplicity, and other parameters whose defaults are stored in the parameter file 
(in `resources/data/`), which get overriden by what the user parses. The configure method then calls `RunGenerator()`, a class 
contained in `Generator.cc`. This class contains the main mupage code: the loop which generates the muon events according to 
a given parametric formula and computes the livetime. This gets stored in an event vector, `events_` using the class `EventCollector`,
method `WriteEvent`. 

The second class method, `DAQ()`, fills the first simulation frame upon first call with `FillSFrame()`. The `S` frame
contains the total simulated livetime, and the livetime error. This frame serves a specific purpose: in case you are 
using more than one mupage file to simulate some livetime or to plot rates with more statistics, this first `S` frame in 
each file can be used to sum the simulated livetimes. The correct expression for the rate is then $1/\Sigma Livetime$.
On subsequent calls, it fills a `Q` frame with an element of the event vector using `FillFrame(frame, events_[next_])`. 
The `FillFrame()` method converts the information stored in the events vector as c++ data structures into `I3` data types. 
It fills an `I3MCTree` with `I3Particle` objects, following the convention used in `MUPAGE_Importer.py` previously - the
parent particle is set to unknown with no type or energy, and then the generated muon(s) are set as daughters with their
generated positions, direction, energies, type and times relative to the first muon at `t=0`. Besides the `I3MCTree`, 
an `I3MapStringDouble` is also added to each frame, containing: 

```
["RateWeight"]        the rate, 1/livetime [s^-1]
["GenerationWeight"]  the generation weight, equal to 1 unless using weighted mode to run mupage
["Livetime"]          the simulated livetimes
["Multiplicity"]      the generated bundle multiplicity
["MuonsAtCan"]        number of muons that reach the can after energy losses are applied
["BundleEnergy"]      the generated energy of the muon bundle
["EventTime"]         the event time; usually 0 unless a time range is set
```  

Edits to legacy files
* `Parameters.hh`: `typedef std::string MUPAGE` -> `MupageString` (the name is now the project name);
  defaults for `GIT_VERSION` / `BUILD_DATE` if the build does not define them.
* `ParseArgs` -> ParseArgs.cc (one added line keeps the printed configuration).


# Example

An example of how mupage is run is provided. Use: 
```
resources/example/run_mupage.py -p resources/data/parameters_DAEMON.dat -n $NEVENTS -s $SEED -o $OUTPUT
```
where -n is the number of events, -s is the seed and -o is the output file to write. The example contains the minimum
necessary code to execute mupage as a tray module:
1. create a tray, a random service object and `I3RandomService`
2. call mupage with example input arguments to the tray module

The old parser that overrides the parameter file has been preserved in order to not complicate things too much.
The extra arguments for the parser are given in ExtraArgs=["--Zmin=-500", "--Zmax=500", "--CANr=1000"]

Below I left some of the relevant lines from the original README, deleting the things that were not relevant for the new mupage build.
I left also the old file structure as I refer to it above when comparing the new files to the old mupage.

# Leftover (but still useful) documentation from KM3NeT mupage

## How to modify input parameters
  
- `dat/parameters.dat` is the minimum configuraiton file; it is possible to modify the minimum and the 
  maximum value of muon multiplicity, the minimum and the maximum value of 
  the radial distribution for multiple muons, the range of zenithal angle and
  the seawater density. It is also possible to generate events with a 
  threshold energy (larger than 0.001 TeV, that is the minimum generable energy). 
  Beside each parameter you find the description of it (see Ref. [2]) and the units to use. 
  Default values from `src/Parameters.cc` are used for the non set variables.

- `dat/parameters_original.dat` which has explicit parametrisation values from [1].
  
- `dat/parameters_DAEMON.dat` which is based on the fit of the DAEMON flux model <https://github.com/mceq-project/daemonflux>. NEW: https://doi.org/10.48550/arXiv.2612.03649

- `dat/parameters_CORSIKA_Sibyll2.3d.dat` which is based on the fit of the CORSIKA Sibyll 2.3d simulations <https://doi.org/10.1140/epjc/s10052-024-13018-8> .


**WARNING: Use the reported units!**

- **NB**: In file `dat/parameters.dat` the seawater density is reported. For 
    not using, set it up as 1.

- **NB**: In file `dat/parameters.dat` the MULTmax default parameter is setted 
    up as 1000. If a smaller detector than ANTARES full detector is
    used, `MULTmax` can be fixed as 100. This doesn't cause a 
    physical information losing, but a lot of CPU time can be 
    saved. In this way, the running process can be faster also of a
    factor 4.

- We provide python notebooks in `notebooks` to plot the parametrisations.

## Brief description of the files

 - `src/mupage.cc`: C++ code; MUPAGE main source there.

 - `dat/parameters.dat`: input file with some default parameters:

    - the ANTARES detector CAN parameters and its depth (for default,
      parameters are taken from the `$THRONG_DIR/DETECTOR/d10_c00_s00.det` file);
    - the zenith angle range; 
    - parameters for multiplicity, radial distribution, energy spectra
      (see Ref. [2]);
    - seawater density
    - threshold energy

 - `inc/Date.hh` && src/Date.cc`: library to write processing date and time
	      		     (by G.Carminati, A.Sottoriva)

 - `inc/Muons.hh` && `src/Muons.cc` : class to generate an event

 - `inc/OutputWriter*.hh` && `src/OutputWriter*.cc` : classes to write event output files in different formats

 - `inc/Parameters.hh` && `src/Parameters.cc`: class with parameters from 
			"A parameterisation of single and multiple 
			muons in the deep water or ice" by 
			Y.Becherini et al., AstroPart. Phys.25 (2006) 1-13 
                        and used in MUPAGE code yo compute parametric formulas.

 - `inc/Vector.hh` && `src/Vector.cc` : class to store 2D and 3D vectors

## References:

[1] A parameterisation of single and multiple muons in the deep water or ice https://doi.org/10.1016/j.astropartphys.2005.10.005

[2] Atmospheric MUons from PArametric formulas: a fast GEnerator for neutrino telescopes (MUPAGE) https://arxiv.org/pdf/0802.0562.pdf
