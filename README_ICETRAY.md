# MUPAGE as an IceTray module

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

Edits to legacy files
* `Parameters.hh`: `typedef std::string MUPAGE` -> `MupageString` (the name is now the project name);
  defaults for `GIT_VERSION` / `BUILD_DATE` if the build does not define them.
* `mupage.cc` was split: `main()` -> `RunGenerator()` (Generator.cc; the physics loop is verbatim,
  changes: no arg parsing, writer given by the caller, `return 1` -> exception, livetime numbers also
  returned in a struct); `ParseArgs` -> ParseArgs.cc (one added line keeps the printed configuration).

Verified (no IceTray needed): `standalone/run_checks.sh` -> output identical to benchmark/mupage.txt;
a 20000-event run is byte-identical (events + livetime file) to the original code; EventCollector sees
the same events/muons as the ASCII writer.

NOT verified: everything that needs IceTray (MUPAGEGenerator.cxx, CMakeLists.txt, pybindings).
Known risks: global parameter variables (`seed`, `events`, `density`, ...) have external linkage;
one MUPAGEGenerator per process.
