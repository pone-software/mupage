// Plain C++ data structures that carry MUPAGE results between the generator core
// and the IceTray module. Deliberately NO IceTray types in here, so the core can
// be compiled and tested without IceTray.
#ifndef MUPAGE_GENERATEDEVENT_H_INCLUDED
#define MUPAGE_GENERATEDEVENT_H_INCLUDED

#include <vector>

namespace mupage {

// One muon that reaches the can.
struct MuonRecord {
  double x, y, z;     // position on the can surface [m] (can_center already added)
  double energyGeV;   // energy at the can [GeV]
  double delayNs;     // delay relative to the bundle axis [ns]
};

// One accepted event (= one muon bundle).
struct GeneratedEvent {
  unsigned long eventId = 0;        // 1-based, as in the ASCII output
  unsigned int multiplicity = 0;    // bundle multiplicity m (before the can selection)
  double bundleEnergyGeV = 0;       // total bundle energy [GeV]
  double eventTime = 0;             // 0 unless a time range was requested
  double ux = 0, uy = 0, uz = 0;    // direction cosines (direction of travel)
  double weight = 1;                // MUPAGE event weight (1 if unweighted)
  std::vector<MuonRecord> muons;    // only muons that reach the can
};

// The result of the livetime calculation (what the ".livetime" text file ends with).
struct LivetimeResult {
  double seconds = 0;        // average livetime of the whole run [s]
  double secondsError = 0;   // its statistical error [s]
};

}  // namespace mupage

#endif
