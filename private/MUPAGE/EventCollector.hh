// An OutputWriter that, instead of printing ASCII lines, stores every event as a
// plain C++ struct. The generator's physics loop calls WriteEvent() exactly as it
// always did; the module later turns these structs into I3 frame objects.
#ifndef MUPAGE_EVENTCOLLECTOR_HH
#define MUPAGE_EVENTCOLLECTOR_HH

#include <vector>

#include <MUPAGE/GeneratedEvent.h>
#include "OutputWriter.hh"
#include "Parameters.hh"
#include "Vector.hh"

class EventCollector : public OutputWriter {
 public:
  explicit EventCollector(std::vector<mupage::GeneratedEvent> &out) : out_(out) {}

  // same signature as OutputWriterNative::WriteEvent; same selection of muons
  void WriteEvent(int i, unsigned int m, Vec3D posBundle, Vec3D uBundle,
                  double bundle_energy, double *xMuOnCAN, double *yMuOnCAN,
                  double *zMuOnCAN, double *E, double *t, int *MuOnCAN,
                  double evttime, double weight) override {
    mupage::GeneratedEvent ev;
    ev.eventId = static_cast<unsigned long>(i) + 1;
    ev.multiplicity = m;
    ev.bundleEnergyGeV = bundle_energy * TeVtoGeV();   // TeV -> GeV
    ev.eventTime = evttime;
    ev.ux = uBundle.x;
    ev.uy = uBundle.y;
    ev.uz = uBundle.z;
    ev.weight = weight;
    for (unsigned int ll = 0; ll < m; ++ll) {
      if (MuOnCAN[ll] == 0) {   // muon has E>0 and is on the can (as in OutputWriterNative)
        mupage::MuonRecord mu;
        mu.x = xMuOnCAN[ll] + can_center_x;
        mu.y = yMuOnCAN[ll] + can_center_y;
        mu.z = zMuOnCAN[ll];
        mu.energyGeV = E[ll] * TeVtoGeV();
        mu.delayNs = t[ll];
        ev.muons.push_back(mu);
      }
    }
    out_.push_back(ev);
  }

 private:
  std::vector<mupage::GeneratedEvent> &out_;
};

#endif
