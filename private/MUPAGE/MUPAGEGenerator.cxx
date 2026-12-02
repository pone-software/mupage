#include <MUPAGE/MUPAGEGenerator.h>

#include <fstream>
#include <stdexcept>

#include <boost/make_shared.hpp>

#include <icetray/I3Units.h>
#include <dataclasses/I3Map.h>
#include <dataclasses/I3String.h>
#include <dataclasses/physics/I3EventHeader.h>
#include <dataclasses/physics/I3MCTree.h>
#include <dataclasses/physics/I3Particle.h>

// The MUPAGE core (plain C++, no IceTray). Included after the IceTray headers on purpose.
#include "EventCollector.hh"
#include "Generator.hh"
#include "ParseArgs.hh"
#include "Parameters.hh"
#include "Random.hh"

I3_MODULE(MUPAGEGenerator);

namespace {
// The MUPAGE physics code draws all its random numbers through Random::Rndm().
// This adapter answers those calls from the tray's I3RandomService instead of its own
// generator, so the whole tray is controlled by ONE seed (like LeptonInjector, PROPOSAL, CLSim).
class I3RandomAdapter : public Random {
 public:
  explicit I3RandomAdapter(boost::shared_ptr<I3RandomService> service)
      : Random(1), service_(service) {}   // the seed 1 belongs to the unused built-in generator
  double Rndm() override { return service_->Uniform(); }   // uniform in [0,1)

 private:
  boost::shared_ptr<I3RandomService> service_;
};
}  // namespace

MUPAGEGenerator::MUPAGEGenerator(const I3Context& context)
    : I3ConditionalModule(context),
      nEvents_(0),
      runNumber_(1),
      randomServiceName_("I3RandomService"),
      outKey_("I3MCTree"),
      storeHeader_(true),
      storeConfiguration_(false),
      muonType_(0),
      next_(0),
      wroteSFrame_(false) {
  AddOutBox("OutBox");

  AddParameter("ParameterFile",
               "MUPAGE parameter file (like dat/parameters.dat). Required.",
               parameterFile_);
  AddParameter("NEvents", "Number of events (muon bundles) to generate. Required.",
               nEvents_);
  AddParameter("RandomService", "Name of the random service to use", randomServiceName_);
  AddParameter("RunNumber", "MC run number, stored in the I3EventHeader.", runNumber_);
  AddParameter("ExtraArgs",
               "Extra MUPAGE command-line options that override the parameter file, "
               "e.g. ['--Zmin=-500', '--Zmax=500', '--CANr=1000'].",
               extraArgs_);
  AddParameter("OutKey", "Frame key of the output I3MCTree.", outKey_);
  AddParameter("StoreHeader", "Write run / event number into an I3EventHeader.",
               storeHeader_);
  AddParameter("StoreConfiguration",
               "Also store the full MUPAGE configuration as text (I3String) in the S frame.",
               storeConfiguration_);
}

void MUPAGEGenerator::Configure() {
  GetParameter("ParameterFile", parameterFile_);
  GetParameter("NEvents", nEvents_);
  GetParameter("RandomService", randomServiceName_);
  GetParameter("RunNumber", runNumber_);
  GetParameter("ExtraArgs", extraArgs_);
  GetParameter("OutKey", outKey_);
  GetParameter("StoreHeader", storeHeader_);
  GetParameter("StoreConfiguration", storeConfiguration_);

  if (parameterFile_.empty()) log_fatal("ParameterFile must be set");
  if (nEvents_ == 0) log_fatal("NEvents must be set (>= 1)");

  // the random service, looked up by name in the tray context (as in LeptonInjector)
  random_ = context_.Get<boost::shared_ptr<I3RandomService> >(randomServiceName_);
  if (!random_) log_fatal_stream(GetName() << ": A random service is required");

  // Build the command line the old mupage.exe would have received and hand it to the
  // original parser (which also reads the parameter file).
  std::vector<std::string> args = {"mupage",
                                   "-p", parameterFile_,
                                   "-i", std::to_string(runNumber_),
                                   "-n", std::to_string(nEvents_)};
  args.insert(args.end(), extraArgs_.begin(), extraArgs_.end());
  try {
    ParseArgs(args);
  } catch (const std::exception& e) {
    log_fatal_stream("Cannot parse the MUPAGE configuration: " << e.what());
  }
  configDump_ = ConfigDump();

  // MUPAGE itself does not distinguish mu+ and mu-; the particle type comes from GEANTid.
  if (GEANTid == 5)
    muonType_ = I3Particle::MuPlus;
  else if (GEANTid == 6)
    muonType_ = I3Particle::MuMinus;
  else
    log_fatal_stream("GEANTid must be 5 (mu+) or 6 (mu-), got " << GEANTid);

  // Run the generator; every accepted event lands in events_.
  events_.clear();
  events_.reserve(nEvents_);
  I3RandomAdapter rng(random_);
  EventCollector collector(events_);
  std::ofstream noLivetimeFile;   // never opened -> no text file is written
  try {
    RunGenerator(rng, collector, noLivetimeFile, livetime_);
  } catch (const std::exception& e) {
    log_fatal_stream("MUPAGE generation failed: " << e.what());
  }

  if (!(livetime_.seconds > 0.))
    log_warn("Average livetime is %g s: too few events to estimate it, MUPAGEWeight will be 0.",
             livetime_.seconds);
  log_info_stream("Generated " << events_.size() << " events, livetime " << livetime_.seconds
                               << " +- " << livetime_.secondsError << " s");
  next_ = 0;
  wroteSFrame_ = false;
}

void MUPAGEGenerator::DAQ(I3FramePtr frame) {
  // like LeptonInjector: the S frame goes out once, before the first event
  if (!wroteSFrame_) {
    PushFrame(MakeSFrame());
    wroteSFrame_ = true;
  }

  // nothing left to hand out: pass the frame on untouched
  if (next_ >= events_.size()) {
    PushFrame(frame);
    return;
  }

  FillFrame(frame, events_[next_]);   // events_[next_] = the next event not yet emitted
  PushFrame(frame);
  ++next_;                            // the next call hands out the following event

  // I3InfiniteSource never stops by itself: tell the tray we are done
  if (next_ == events_.size()) RequestSuspension();
}

I3FramePtr MUPAGEGenerator::MakeSFrame() const {
  I3FramePtr sframe(new I3Frame('S'));

  boost::shared_ptr<I3MapStringDouble> livetime(new I3MapStringDouble);
  // plain seconds on purpose (not I3Units::second, which would show up as nanoseconds)
  (*livetime)["Livetime_s"] = livetime_.seconds;
  (*livetime)["LivetimeError_s"] = livetime_.secondsError;
  sframe->Put("MUPAGELivetime", livetime);

  if (storeConfiguration_)
    sframe->Put("MUPAGEConfiguration", boost::make_shared<I3String>(configDump_));
  return sframe;
}

void MUPAGEGenerator::FillFrame(I3FramePtr frame, const mupage::GeneratedEvent& ev) const {
  // ---- the muons: I3MCTree with a dummy primary and the muons as its daughters.
  // This is the same layout the old MUPAGEImporter produced, so PropagateMuons sees no change.
  // Units: MUPAGE already works in m / GeV / ns, the I3Units factors document that.
  boost::shared_ptr<I3MCTree> tree(new I3MCTree);

  I3Particle primary;   // no type, no energy (as in the importer)
  if (!ev.muons.empty()) {
    const mupage::MuonRecord& m0 = ev.muons[0];
    primary.SetPos(I3Position(m0.x * I3Units::m, m0.y * I3Units::m, m0.z * I3Units::m));
    primary.SetTime(m0.delayNs * I3Units::ns);
  } else {
    log_warn("Event %lu has no muon at the can", ev.eventId);
  }
  // direction cosines of the direction of travel -> use the 3-component constructor,
  // NOT I3Direction(zenith, azimuth), which uses the "where it came from" convention
  primary.SetDir(I3Direction(ev.ux, ev.uy, ev.uz));
  I3MCTree::iterator primaryIt = tree->insert(tree->end(), primary);

  for (std::vector<mupage::MuonRecord>::const_iterator it = ev.muons.begin();
       it != ev.muons.end(); ++it) {
    I3Particle mu;
    mu.SetType(static_cast<I3Particle::ParticleType>(muonType_));
    mu.SetLocationType(I3Particle::InIce);
    mu.SetPos(I3Position(it->x * I3Units::m, it->y * I3Units::m, it->z * I3Units::m));
    mu.SetDir(I3Direction(ev.ux, ev.uy, ev.uz));
    mu.SetEnergy(it->energyGeV * I3Units::GeV);
    mu.SetTime(it->delayNs * I3Units::ns);
    tree->append_child(primaryIt, mu);
  }
  frame->Put(outKey_, tree);

  // ---- per-event information.
  // RateWeight: every event of the run represents the same simulated time (the livetime),
  // times MUPAGE's own weight (1 unless weighted generation was requested). Summing
  // RateWeight over selected events gives a rate in Hz. Plain numbers (Hz, GeV), not
  // converted to I3 internal units, so they are readable in dataio-shovel.
  boost::shared_ptr<I3MapStringDouble> info(new I3MapStringDouble);
  (*info)["RateWeight"] = livetime_.seconds > 0. ? ev.weight / livetime_.seconds : 0.;   // [Hz]
  (*info)["GenerationWeight"] = ev.weight;                                  // MUPAGE weight (1 if unweighted)
  (*info)["Livetime"] = livetime_.seconds;           // simulated livetime [s] - if using multiple mupage files to simulate some livetime t_data, use t_data / sum(Livetime), summing over the simulated livetimes
  (*info)["Multiplicity"] = ev.multiplicity;                      // bundle multiplicity
  (*info)["MuonsAtCan"] = static_cast<double>(ev.muons.size());   // muons that reach the can
  (*info)["BundleEnergy"] = ev.bundleEnergyGeV;                   // [GeV]
  (*info)["EventTime"] = ev.eventTime;                            // 0 unless a time range was set
  frame->Put("MUPAGEEventInfo", info);

  // ---- event header (keep what I3InfiniteSource already put there, e.g. the start time)
  if (storeHeader_) {
    boost::shared_ptr<I3EventHeader> header;
    if (frame->Has("I3EventHeader")) {
      header.reset(new I3EventHeader(frame->Get<I3EventHeader>("I3EventHeader")));
      frame->Delete("I3EventHeader");
    } else {
      header.reset(new I3EventHeader);
    }
    header->SetRunID(runNumber_);
    header->SetEventID(ev.eventId);
    frame->Put("I3EventHeader", header);
  }
}
