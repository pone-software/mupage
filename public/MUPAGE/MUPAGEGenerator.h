#ifndef MUPAGE_MUPAGEGENERATOR_H_INCLUDED
#define MUPAGE_MUPAGEGENERATOR_H_INCLUDED

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <icetray/I3ConditionalModule.h>
#include <icetray/I3Frame.h>
#include <phys-services/I3RandomService.h>
#include <MUPAGE/GeneratedEvent.h>

// Generates atmospheric muon bundles with the MUPAGE parametric formulas and puts
// them into DAQ frames as native I3 objects.
//
// Output
//   S frame (once, first):  MUPAGELivetime  I3MapStringDouble {Livetime_s, LivetimeError_s}
//   every DAQ frame:        I3MCTree        muons (dummy primary + muon daughters)
//                           MUPAGEEventInfo I3MapStringDouble {RateWeight [Hz], Weight,
//                                           Multiplicity, MuonsAtCan, BundleEnergy [GeV], EventTime}
//                           I3EventHeader   run / event number (if StoreHeader)
//
// All events are generated in Configure(); DAQ() then hands them out one per frame.
//
// NOTE: the MUPAGE core still keeps its parameters in global variables, so only
// ONE MUPAGEGenerator may be configured per process.
class MUPAGEGenerator : public I3ConditionalModule {
 public:
  MUPAGEGenerator(const I3Context& context);

  void Configure();
  void DAQ(I3FramePtr frame);

 private:
  I3FramePtr MakeSFrame() const;
  void FillFrame(I3FramePtr frame, const mupage::GeneratedEvent& ev) const;

  // ---- module parameters (set from Python) ----
  unsigned int nEvents_;
  unsigned int runNumber_;
  std::string parameterFile_;
  std::string randomServiceName_;
  std::string outKey_;
  std::vector<std::string> extraArgs_;
  bool storeHeader_;
  bool storeConfiguration_;

  // ---- state that lives for the whole run ----
  boost::shared_ptr<I3RandomService> random_;
  std::vector<mupage::GeneratedEvent> events_;   // every generated event, filled in Configure()
  mupage::LivetimeResult livetime_;              // average livetime of the run [s]
  std::string configDump_;                       // full MUPAGE configuration, as text
  int muonType_;                                 // I3Particle::ParticleType, set from GEANTid
  size_t next_;                                  // index of the next event to hand out
  bool wroteSFrame_;

  SET_LOGGER("MUPAGEGenerator");
};

#endif
