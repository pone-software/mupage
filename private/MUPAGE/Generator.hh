#ifndef MUPAGE_GENERATOR_HH
#define MUPAGE_GENERATOR_HH

#include <fstream>

#include <MUPAGE/GeneratedEvent.h>
#include "OutputWriter.hh"
#include "Random.hh"

// Everything main() in mupage.cc used to do after the argument parsing.
//
//  * reads the global parameters of Parameters.hh (call ParseArgs first)
//  * draws ALL its random numbers from genrandom (created by the caller)
//  * sends every accepted event to writer.WriteEvent(...) (unchanged physics loop)
//  * writes the livetime table to livetime_fout if that stream is open
//    (pass a never-opened std::ofstream to skip the text file)
//  * returns the average livetime (and its error) in `livetime`
//  * throws std::runtime_error if the vertical depth is outside the validity range
//
// Changes w.r.t. main(): no argument parsing, random generator and writer are
// given by the caller, "return 1" -> exception, livetime also returned in `livetime`.
void RunGenerator(Random &genrandom, OutputWriter &writer,
                  std::ofstream &livetime_fout, mupage::LivetimeResult &livetime);

#endif
