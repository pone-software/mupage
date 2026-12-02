#ifndef MUPAGE_PARSEARGS_HH
#define MUPAGE_PARSEARGS_HH

#include <string>
#include <vector>

// Original command-line parser (CLI11). Fills the global parameters of Parameters.hh.
void ParseArgs(int argc, char **argv);

// Same, from a list of strings; args[0] is a dummy program name.
// Throws std::runtime_error instead of printing help / exiting.
void ParseArgs(const std::vector<std::string> &args);

// Text dump of the full configuration that was parsed (parameter file + overrides).
const std::string &ConfigDump();

#endif
