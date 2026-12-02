// Standalone mupage.exe built from the same core as the IceTray module.
// What is left of the old mupage.cc: print header, parse args, choose writer, run.
#include <fstream>
#include <iostream>
#include <string>

#include "CLI11.hpp"
#include "Generator.hh"
#include "OutputWriter.hh"
#include "OutputWriterNative.hh"
#include "Random.hh"
#include "ParseArgs.hh"
#include "Parameters.hh"

void PrintHeader(void);

int main(int argc, char **argv) {
  PrintHeader();

  try {
    ParseArgs(argc, argv);
  } catch (const CLI::CallForAllHelp &e) {
    return 0;
  } catch (const CLI::CallForHelp &e) {
    return 0;
  } catch (const CLI::ParseError &e) {
    return 1;
  }

  if (OutputFileName.empty()) {
    std::cerr << "mupage: -o/--output is required" << std::endl;
    return 1;
  }
  if (seed == 0) {
    std::cerr << "mupage: -s/--seed is required" << std::endl;
    return 1;
  }
  Random genrandom(seed);

  std::ofstream livetime_fout;
  if (LivetimeFileName != "")
    livetime_fout.open(LivetimeFileName.c_str(), std::ios::out);

  if (OutputFormat != "native") {
    std::cerr << OutputFormat << " is not available in this build" << std::endl;
    return 1;
  }
  OutputWriter *OutWrt = new OutputWriterNative();

  mupage::LivetimeResult livetime;
  try {
    RunGenerator(genrandom, *OutWrt, livetime_fout, livetime);
  } catch (const std::exception &e) {
    std::cerr << e.what() << std::endl;
    delete OutWrt;
    return 1;
  }
  delete OutWrt;
  return 0;
}

void PrintHeader(void) {
  using namespace std;

  cout << endl;
  std::ifstream f("logo.txt");
  if (f.is_open()) std::cout << f.rdbuf();
  cout << "Version: " << versn << endl;

  return;
}