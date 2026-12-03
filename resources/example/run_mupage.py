#!/usr/bin/env python3
"""Generate MUPAGE muon bundles directly in a tray (no ASCII file, no MUPAGEImporter).

    python run_mupage.py -n 1000 -s 42 -i 1 -p /path/to/dat/parameters.dat -o mupage.i3.zst
"""
import argparse
from icecube.icetray import I3Tray
from icecube import icetray, dataclasses, phys_services, MUPAGE

parser = argparse.ArgumentParser()
parser.add_argument("-p", "--parameter-file", required=True)
parser.add_argument("-n", "--nevents", type=int, required=True)
parser.add_argument("-s", "--seed", type=int, required=True)
parser.add_argument("-i", "--runnumber", type=int, default=1)
parser.add_argument("-o", "--outfile", default="mupage.i3.zst")
args = parser.parse_args()

tray = I3Tray()

# ONE random service for the whole tray (MUPAGE, PROPOSAL, CLSim, ...)
randomService = phys_services.I3GSLRandomService(seed=args.seed)
tray.context["I3RandomService"] = randomService

tray.AddModule("I3InfiniteSource", "TheSource", Stream=icetray.I3Frame.DAQ)

tray.AddModule("MUPAGEGenerator", "mupage",
               ParameterFile=args.parameter_file,
               NEvents=args.nevents,
               RunNumber=args.runnumber,
               RandomService="I3RandomService",
               # anything in the parameter file can be overridden like on the command line:
               #ExtraArgs=[
               #     "--Zmin=-500",
               #     "--Zmax=500",
               #     "--CANr=1000",
               #     "--MULTmin=101",
                #    "--MULTmax=1000",
                #],
               )

# --- later in the same tray, exactly like after LeptonInjector: ---
# tray.Add(PropagateMuons, "ParticlePropagators", RandomService=randomService, ...)
# ... CLSim etc ...

tray.AddModule("I3Writer", "writer", Filename=args.outfile,
               Streams=[icetray.I3Frame.DAQ, icetray.I3Frame.Simulation])
tray.Execute()
