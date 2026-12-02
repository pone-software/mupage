// Command-line / config-file parsing, moved verbatim from mupage.cc.
// Only change: the printed configuration is also kept in g_configDump.
#include "ParseArgs.hh"

#include <climits>  // for INT_MAX
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "CLI11.hpp"
#include "Parameters.hh"

static std::string g_configDump;
const std::string &ConfigDump() { return g_configDump; }

namespace {
class MupageHelpFormatter : public CLI::Formatter {
 public:
  std::string make_help(const CLI::App *app, std::string name,
                        CLI::AppFormatMode mode) const override {
    if (mode == CLI::AppFormatMode::Sub) return make_expanded(app, mode);

    std::stringstream out;
    if ((app->get_name().empty()) && (app->get_parent() != nullptr)) {
      if (app->get_group() != "SUBCOMMANDS") out << app->get_group() << ':';
    }
    if (is_description_paragraph_formatting_enabled()) {
      CLI::detail::streamOutAsParagraph(out, make_description(app),
                                        description_paragraph_width_, "");
    } else {
      out << make_description(app) << '\n';
    }
    out << make_usage(app, name);
    out << make_positionals(app);
    out << make_groups_filtered(app, mode);
    out << make_subcommands(app, mode);
    std::string footer_string = make_footer(app);

    if (is_footer_paragraph_formatting_enabled()) {
      CLI::detail::streamOutAsParagraph(out, footer_string,
                                        footer_paragraph_width_);
    } else {
      out << footer_string;
    }

    return out.str();
  }

 private:
  std::string make_groups_filtered(const CLI::App *app,
                                   CLI::AppFormatMode mode) const {
    std::stringstream out;
    std::vector<std::string> groups = app->get_groups();

    for (const std::string &group : groups) {
      if (mode != CLI::AppFormatMode::All &&
          group == "Flux parametrisation parameters")
        continue;

      std::vector<const CLI::Option *> opts =
          app->get_options([app, mode, &group](const CLI::Option *opt) {
            return opt->get_group() == group && opt->nonpositional() &&
                   (mode != CLI::AppFormatMode::Sub ||
                    (app->get_help_ptr() != opt &&
                     app->get_help_all_ptr() != opt));
          });
      if (!group.empty() && !opts.empty())
        out << make_group(group, false, opts);
    }

    return out.str();
  }
};
}  // namespace

void ParseArgs(int argc, char **argv) {
  CLI::App app{
      "Generate atmospheric muon bundles from parametric formulas.\n"
      "Normal workflow: provide -p/--config with a parameters file, then use\n"
      "command-line options for run settings and any needed overrides.\n"
      "Use --help-all to show expert physics-model parameters.\n"
      "Running example:\n"
      "./mupage.exe -i 1 -n 10 -s 12345678 -o mupage.txt -p "
      "dat/parameters.dat\n"
      "compare output with benchmark/mupage.txt"};

  app.set_help_all_flag("--help-all",
                        "Print full help, including expert physics parameters");
  // app.failure_message(CLI::FailureMessage::help);
  app.formatter_fn(
      [](const CLI::App *app, std::string name, CLI::AppFormatMode mode) {
        auto fmt = std::make_shared<MupageHelpFormatter>();
        fmt->column_width(36);
        fmt->right_column_width(72);
        fmt->label("OPTIONS", "Options");
        fmt->enable_option_defaults(mode == CLI::AppFormatMode::All);
        fmt->enable_option_type_names(mode == CLI::AppFormatMode::All);
        fmt->enable_default_flag_values(mode == CLI::AppFormatMode::All);
        return fmt->make_help(app, name, mode);
      });

  //make error on unknown variables in the config file
  app.allow_config_extras(CLI::config_extras_mode::error);
  // config file i.e. parameter file
  std::vector<std::string> filenames;
  app.add_option("-o,--output", filenames,
                 "Output event file and optional livetime file")
      ->expected(1, 2)
      ->group("Run Options");
  app.set_config("-p,--config", "",
                 "Read parameters from config file (normal workflow)", true)
      ->check(CLI::ExistingFile)
      ->group("Run Options");
  app.get_config_formatter_base()->valueSeparator(' ');

  // Define options
  app.add_option("-i,--runnumber", numrun, "MC run number")
      ->required()
      ->check(CLI::Range(1, INT_MAX))
      ->group("Run Options");  // UINT_MAX not supported

  app.add_option("-n,--nevents", events, "Number of events to generate")
      ->required()
      ->check(CLI::Range(1, INT_MAX))
      ->group("Run Options");  // ULONG_MAX not supported

  app.add_option("-s,--seed", seed, "Random number seed")
      ->check(CLI::Range(1, INT_MAX))
      ->group("Run Options");  // ULONG_MAX not supported

  std::string ts;
  app.add_option("-t,--timerange", ts,
                 "Generation time interval as <tmin,tmax>")
      ->capture_default_str()
      ->group("Output / Timing");
  CLI::deprecate_option(app, "-t", "--tmin");

  app.add_option("--tmin", TimeStampStart, "Generation time interval min time")
      ->capture_default_str()
      ->group("Output / Timing");

  app.add_option("--tmax", TimeStampStop, "Generation time interval max time")
      ->capture_default_str()
      ->group("Output / Timing");

  std::map<std::string, std::string> formats;
  formats["native"] = "native ASCII format";
#ifdef _ANTARES_ENABLED__
  formats["antares"] = "ANTARES evt format";
#endif
#ifdef _KM3NET_ENABLED__
  formats["km3net"] = "KM3NeT ROOT format";
#endif

  std::string fhelper =
      "Output file format\n"
      "Output file format\n"
      "possible choices are:";
  for (const auto &pair : formats) {
    fhelper += "\n - ";
    fhelper += pair.first;
    fhelper += " : ";
    fhelper += pair.second;
  }

  app.add_option("-f,--format", OutputFormat, fhelper)
      ->capture_default_str()
      ->check(CLI::IsMember(formats))
      ->group("Output / Timing");

  app.add_option("-q,--timeorder", TimeOrder,
                 "Order generated event times (0 = no, 1 = yes)")
      ->capture_default_str()
      ->group("Output / Timing");

  app.add_option("-w,--weighted", doweighted,
                 "Generate weighted events (0 = no, 1 = yes)")
      ->capture_default_str()
      ->group("Output / Timing");

  // config variables processing
  app.add_option("--DEPTHmax", DEPTHmax, "maximum depth in km (not in km.w.e.)")
      ->required()
      ->group("Config Overrides");

  app.add_option("--Zmin", Zmin, "minimum z in m")
      ->required()
      ->group("Config Overrides")
      ->capture_default_str();
  app.add_option("--Zmax", Zmax, "maximum z in m")
      ->required()
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--CANr", CANr, "can radius in m")
      ->required()
      ->group("Config Overrides")
      ->capture_default_str();
  app.add_option("--EnlargedCANr", EnlargedCANr,
                 "meters to add to the can radius")
      ->group("Config Overrides");

  app.add_option("--can_center_x", can_center_x, "center of can X in m")
      ->capture_default_str()
      ->group("Config Overrides");
  app.add_option("--can_center_y", can_center_y, "center of can Y in m")
      ->capture_default_str()
      ->group("Config Overrides");

  app.add_option("--THETAmin", THETAmin, "minimum zenith angle in degrees")
      ->check(CLI::NonNegativeNumber)
      ->group("Config Overrides")
      ->capture_default_str();
  app.add_option("--THETAmax", THETAmax, "maximum zenith angle in degrees")
      ->check(CLI::Range(0., 85.))
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--Rmin", Rmin, "minimum radial distribution in m")
      ->check(CLI::NonNegativeNumber)
      ->group("Config Overrides")
      ->capture_default_str();
  app.add_option("--Rmax", Rmax, "maximum radial distribution in m")
      ->check(CLI::NonNegativeNumber)
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--Ethreshold", Ethreshold, "minimum energy threshold in TeV")
      ->check(CLI::Range(static_cast<double>(Emin) - 1e-8, 100000000.))
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--MULTmin", MULTmin, "minimum multiplicity")
      ->check(CLI::PositiveNumber)
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--MULTmax", MULTmax, "maximum multiplicity")
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--GEANTid", GEANTid, "particle ID (muon in GEANT convention)")
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--density", density, "mean seawater density in g/cm^-3")
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--Emax", Emax, "maximum energy of generated muons in TeV")
      ->check(CLI::Range(500., 100000000.))
      ->group("Config Overrides")
      ->capture_default_str();

  app.add_option("--K0a", K0a, "parameter K1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--K1a", K1a, "parameter K1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--K0b", K0b, "parameter K0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--K1b", K1b, "parameter K1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ni0a", ni0a, "parameter ni0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ni0b", ni0b, "parameter ni0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ni0c", ni0c, "parameter ni0c")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ni1a", ni1a, "parameter ni1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ni1b", ni1b, "parameter ni1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--BETA", BETA, "parameter BETA")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--g0", g0, "parameter g0")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--g1", g1, "parameter g1")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--e0a", e0a, "parameter e0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--e0b", e0b, "parameter e0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--e1a", e1a, "parameter e1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--e1b", e1b, "parameter e1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--A0", A0, "parameter A0")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--A1", A1, "parameter A1")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--B0a", B0a, "parameter B0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--B0b", B0b, "parameter B0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--B1a", B1a, "parameter B1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--B1b", B1b, "parameter B1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--Q0", Q0, "parameter Q0")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--Q1", Q1, "parameter Q1")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--C0a", C0a, "parameter C0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--C0b", C0b, "parameter C0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--C1", C1, "parameter C1")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--D0a", D0a, "parameter D0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--D0b", D0b, "parameter D0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--D1a", D1a, "parameter D1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--D1b", D1b, "parameter D1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--RHO0a", RHO0a, "parameter RHO0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--RHO0b", RHO0b, "parameter RHO0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--RHO1", RHO1, "parameter RHO1")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--THETA0", THETA0, "parameter THETA0")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--Fpiccolo", Fpiccolo, "parameter Fpiccolo")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  app.add_option("--ALPHA0a", ALPHA0a, "parameter ALPHA0a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ALPHA0b", ALPHA0b, "parameter ALPHA0b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ALPHA1a", ALPHA1a, "parameter ALPHA1a")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();
  app.add_option("--ALPHA1b", ALPHA1b, "parameter ALPHA1b")
      ->group("Flux parametrisation parameters")
      ->capture_default_str();

  // CLI11_PARSE(app, argc, argv);
  try {
    app.parse(argc, argv);
  } catch (const CLI::ParseError &e) {
    app.exit(e);  // to print help and error
    throw e;
  }

  // Post processing
  if (!filenames.empty()) OutputFileName = filenames[0];
  if (filenames.size() >= 2) LivetimeFileName = filenames[1];

  /*
    if (ts.size() == 2) {
      TimeStampStart = ts[0];
      TimeStampStop  = ts[1];
    }
  */

  if (ts != "") {
    std::vector<std::string> timeinterval;
    std::stringstream ss(ts);
    std::string item;
    while (std::getline(ss, item, ',')) {
      timeinterval.push_back(item);
    }
    if (timeinterval.size() != 2) {
      auto e = CLI::ValidationError{
          "For -t use two comma separated integer values."};
      app.exit(e);  // to print error
      throw e;
    }
    TimeStampStart = std::stoi(timeinterval[0].c_str());
    TimeStampStop = std::stoi(timeinterval[1].c_str());
  }

  if ((TimeStampStart != 0) || (TimeStampStop != 0)) {
    if (TimeStampStop <= TimeStampStart) {
      auto e = CLI::ValidationError{
          "For -t and/or --tmin --tmax respect tmin < tmax condition."};
      app.exit(e);  // to print error
      throw e;
    } else {
      GenTime = true;
    }
  }

  if (Zmax <= Zmin) {
    auto e = CLI::ValidationError{
        "For --Zmin --Zmax respect Zmin < Zmax condition."};
    app.exit(e);  // to print error
    throw e;
  }

  if (Rmax <= Rmin) {
    auto e = CLI::ValidationError{
        "For --Rmin --Rmax respect Rmin < Rmax condition."};
    app.exit(e);  // to print error
    throw e;
  }

  // in future: app.config_to_str(CLI::ConfigOutputMode::AllDefaults)
  g_configDump = app.config_to_str(true);
  std::cout << g_configDump << std::endl;
}

// Convenience wrapper for callers that are not a real command line (the IceTray module).
// args[0] is the (dummy) program name. Throws std::runtime_error on any parse error.
void ParseArgs(const std::vector<std::string> &args) {
  std::vector<std::string> copy(args);
  std::vector<char *> argv;
  for (auto &s : copy) argv.push_back(&s[0]);
  argv.push_back(nullptr);
  try {
    ParseArgs(static_cast<int>(copy.size()), argv.data());
  } catch (const CLI::ParseError &e) {
    throw std::runtime_error(std::string("MUPAGE argument parsing failed: ") + e.what());
  }
}
