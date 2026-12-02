# MUPAGE: atmospheric muon bundle generator as an IceTray module.
#
# NOTE: modelled on the public IceTray LeptonInjector/CMakeLists.txt. Your flagship
# IceTray may use different macros -- compare with a small C++ project of that tree.

i3_project(MUPAGE
    PYTHON_DIR python)

set(LIB_${PROJECT_NAME}_SOURCEFILES
    private/MUPAGE/MUPAGEGenerator.cxx
    # the generator core (originally src/*.cc of the standalone MUPAGE)
    private/MUPAGE/Generator.cc
    private/MUPAGE/ParseArgs.cc
    private/MUPAGE/Muons.cc
    private/MUPAGE/Parameters.cc
    private/MUPAGE/Random.cc
    private/MUPAGE/EventTime.cc
    private/MUPAGE/Vector.cc
    private/MUPAGE/OutputWriter.cc)
set(LIB_${PROJECT_NAME}_PROJECTS icetray dataclasses phys-services serialization)
set(LIB_${PROJECT_NAME}_TOOLS boost python)

# builds libMUPAGE.so  (the real code; contains the module "MUPAGEGenerator")
i3_add_library(${PROJECT_NAME}
    ${LIB_${PROJECT_NAME}_SOURCEFILES}
    USE_TOOLS ${LIB_${PROJECT_NAME}_TOOLS}
    USE_PROJECTS ${LIB_${PROJECT_NAME}_PROJECTS})

# builds _MUPAGE.so  (tiny Python extension that just loads libMUPAGE.so)
i3_add_pybindings(MUPAGE
    private/pybindings/MUPAGE.cxx
    USE_TOOLS ${LIB_${PROJECT_NAME}_TOOLS}
    USE_PROJECTS ${LIB_${PROJECT_NAME}_PROJECTS} MUPAGE)
