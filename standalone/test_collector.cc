// Runs the generator with the EventCollector (the way the IceTray module does) and prints
// a summary. Compare with the ASCII run of the same seed:  mupage.exe -i 1 -n 20000 -s 777 ...
#include <cstdio>
#include <fstream>
#include <iostream>

#include "EventCollector.hh"
#include "Generator.hh"
#include "ParseArgs.hh"
#include "Random.hh"

int main() {
  ParseArgs({"mupage", "-p", "dat/parameters.dat", "-i", "1", "-n", "20000"});
  Random rng(777);
  std::vector<mupage::GeneratedEvent> events;
  EventCollector collector(events);
  std::ofstream never_opened;   // no livetime text file
  mupage::LivetimeResult livetime;
  RunGenerator(rng, collector, never_opened, livetime);

  size_t nmu = 0;
  for (auto &e : events) nmu += e.muons.size();
  printf("COLLECTOR events=%zu muons=%zu livetime=%.4f +- %.4f s\n", events.size(), nmu,
         livetime.seconds, livetime.secondsError);
  const mupage::GeneratedEvent &e0 = events[0];
  printf("first event: id=%lu m=%u u=(%.4f,%.4f,%.4f) mu0=(%.3f,%.3f,%.3f) E=%.3f GeV w=%g\n",
         e0.eventId, e0.multiplicity, e0.ux, e0.uy, e0.uz, e0.muons[0].x, e0.muons[0].y, e0.muons[0].z,
         e0.muons[0].energyGeV, e0.weight);
}
