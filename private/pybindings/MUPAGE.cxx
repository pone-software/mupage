// Python glue. We have no custom frame objects to expose (everything in the frames is a
// native I3 type), so this only makes "from icecube import MUPAGE" load libMUPAGE.so,
// which registers the module "MUPAGEGenerator" with IceTray.
#include <icetray/load_project.h>

I3_PYTHON_MODULE(MUPAGE) {
  boost::python::import("icecube._icetray");
  load_project("libMUPAGE", false);
}
