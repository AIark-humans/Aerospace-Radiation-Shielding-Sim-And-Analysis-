// =============================================================================
// main.cc
//
// GEANT4 proton stopping-power validation application.
//
// For each candidate material (HDPE, Kapton) and a sweep of monoenergetic
// proton beam energies (5 MeV, then 10-500 MeV in 10 MeV steps), this
// program measures mass stopping power using a thin-target method.
//
// The slab thickness is adaptively chosen such that the mean fractional
// energy loss falls within [1%, 2%] of the incident beam energy. This keeps
// the energy loss small enough that:
//
//     StoppingPower ~= deltaE / thickness
//
// approximates the instantaneous mass stopping power, comparable to a
// PSTAR table value.
//
// The stopping-power measurement is transport-based: GEANT4/QBBC physics
// processes determine the simulated energy loss. No analytic Bethe-Bloch
// evaluation is performed in this file.
// =============================================================================

#include "DetectorConstruction.hh"
#include "PrimaryGeneratorAction.hh"
#include "RunAction.hh"
#include "ActionInitialization.hh"

#include "G4RunManagerFactory.hh"
#include "G4UImanager.hh"
#include "QBBC.hh"
#include "G4SystemOfUnits.hh"
#include "Randomize.hh"
#include "G4Timer.hh"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct Config
{
  std::string stoppingPowerCsv = "stopping_power_results.csv";
  std::string stoppingPowerDiagCsv = "stopping_power_diagnostics.csv";

  int mtThreads = 0; // 0 => serial run manager

  // Thin-target stopping-power search parameters.
  long exploreEvents = 3000;
  long productionEvents = 30000;
  int maxIterations = 8;
  double targetLossFraction = 0.015;
  double lossFractionLow = 0.010;
  double lossFractionHigh = 0.020;

  long seed = 12345;
};

struct MaterialSpec
{
  std::string nistName; // e.g. "G4_POLYETHYLENE"
  std::string label;    // e.g. "HDPE", used in CSV rows and console output
};

const std::vector<MaterialSpec> kMaterials = {
  {"G4_POLYETHYLENE", "HDPE"},
  {"G4_KAPTON", "Kapton"},
};

std::vector<double> BuildEnergyList()
{
  // "First 5 MeV, then 10 MeV, and continue in increments of 10" up to 500.
  std::vector<double> energies;
  energies.push_back(5.0);

  for (double e = 10.0; e <= 500.0 + 1e-6; e += 10.0) {
    energies.push_back(e);
  }

  return energies;
}

// Crude Bragg-Kleeman-type seed for the initial thin-target thickness
// guess at each energy.
//
// This is only used to provide a reasonable starting point for the
// adaptive search. The search itself determines the final thickness.
double SeedThinThicknessCm(double energyMeV, double densityGcm3)
{
  constexpr double a = 0.0022;
  constexpr double p = 1.77;

  const double rangeGcm2 = a * std::pow(energyMeV, p);
  const double rangeCm = rangeGcm2 / densityGcm3;

  double seed = 0.015 * rangeCm;

  if (seed < 1.0e-5) {
    seed = 1.0e-5;
  }

  if (seed > 5.0) {
    seed = 5.0;
  }

  return seed;
}

void ParseArgs(int argc, char** argv, Config& cfg)
{
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];

    auto next = [&](const char* flag) -> std::string {
      if (i + 1 >= argc) {
        std::cerr << "Missing value for " << flag << "\n";
        std::exit(1);
      }

      return argv[++i];
    };

    if (arg == "--output") {
      cfg.stoppingPowerCsv = next("--output");
    }
    else if (arg == "--diagnostics") {
      cfg.stoppingPowerDiagCsv = next("--diagnostics");
    }
    else if (arg == "--mt") {
      cfg.mtThreads = std::stoi(next("--mt"));
    }
    else if (arg == "--explore") {
      cfg.exploreEvents = std::stol(next("--explore"));
    }
    else if (arg == "--production") {
      cfg.productionEvents = std::stol(next("--production"));
    }
    else if (arg == "--max-iter") {
      cfg.maxIterations = std::stoi(next("--max-iter"));
    }
    else if (arg == "--seed") {
      cfg.seed = std::stol(next("--seed"));
    }
    else if (arg == "--help") {
      std::cout <<
        "Usage: pstarValidation [options]\n"
        "  --output <file>       Stopping-power CSV "
        "(default stopping_power_results.csv)\n"
        "  --diagnostics <file>  Stopping-power diagnostics CSV\n"
        "  --mt <N>              Use N worker threads "
        "(default 0 = serial)\n"
        "  --explore <N>         Events per thin-target search iteration "
        "(default 3000)\n"
        "  --production <N>      Events in thin-target production run "
        "(default 30000)\n"
        "  --max-iter <N>        Max thin-target search iterations "
        "(default 8)\n"
        "  --seed <N>            RNG seed (default 12345)\n";

      std::exit(0);
    }
    else {
      std::cerr << "Unknown argument: " << arg << " (use --help)\n";
      std::exit(1);
    }
  }
}

// ---------------------------------------------------------------------
// Thin-target stopping-power sweep for one material.
// ---------------------------------------------------------------------
void RunStoppingPowerSweep(
    G4RunManager* runManager,
    DetectorConstruction* detector,
    RunAction* masterRunAction,
    const Config& cfg,
    const std::string& materialLabel,
    double densityGcm3,
    const std::vector<double>& energies,
    std::ofstream& csv,
    std::ofstream& diag)
{
  for (double energyMeV : energies) {

    PrimaryGeneratorAction::SetBeamEnergyMeV(energyMeV);

    double thicknessCm =
        SeedThinThicknessCm(energyMeV, densityGcm3);

    RunResult result;
    int iterUsed = 0;

    // ---------------------------------------------------------------
    // Adaptive search for a thin slab producing 1-2% energy loss.
    // ---------------------------------------------------------------
    for (int iter = 0; iter < cfg.maxIterations; ++iter) {

      iterUsed = iter + 1;

      detector->SetThickness(thicknessCm * cm);

      runManager->BeamOn(
          static_cast<G4int>(cfg.exploreEvents));

      result = masterRunAction->GetResult();

      if (result.nEvents < cfg.exploreEvents / 2) {

        // Too many primaries ranged out or were absorbed.
        // Shrink the slab and retry.
        thicknessCm *= 0.5;

        continue;
      }

      const double lossFraction =
          result.meanDeltaE_MeV / energyMeV;

      if (lossFraction >= cfg.lossFractionLow &&
          lossFraction <= cfg.lossFractionHigh) {

        break;
      }

      if (lossFraction <= 0.0) {

        thicknessCm *= 4.0;

        continue;
      }

      thicknessCm *=
          (cfg.targetLossFraction / lossFraction);

      if (thicknessCm < 1.0e-6) {
        thicknessCm = 1.0e-6;
      }

      if (thicknessCm > 20.0) {
        thicknessCm = 20.0;
      }
    }

    // ---------------------------------------------------------------
    // Final high-statistics production run.
    // ---------------------------------------------------------------
    detector->SetThickness(thicknessCm * cm);

    runManager->BeamOn(
        static_cast<G4int>(cfg.productionEvents));

    result = masterRunAction->GetResult();

    const double lossFraction =
        result.meanDeltaE_MeV / energyMeV;

    const bool converged =
        (lossFraction >= cfg.lossFractionLow &&
         lossFraction <= cfg.lossFractionHigh);

    if (!converged) {

      std::cerr
          << "[WARNING] "
          << materialLabel
          << " E=" << energyMeV
          << " MeV: thin-target search did not converge "
             "into the 1-2% loss band after "
          << iterUsed
          << " iterations (achieved loss fraction = "
          << lossFraction * 100.0
          << "%). Reporting result anyway.\n";
    }

    if (result.stoppedFraction > 0.001) {

      std::cerr
          << "[WARNING] "
          << materialLabel
          << " E=" << energyMeV
          << " MeV: "
          << result.stoppedFraction * 100.0
          << "% of primaries stopped/were absorbed "
             "inside the slab; consider a thinner slab "
             "or check --max-iter.\n";
    }

    if (result.nEvents < 100) {

      std::cerr
          << "[ERROR] "
          << materialLabel
          << " E=" << energyMeV
          << " MeV: too few valid transmission events ("
          << result.nEvents
          << ") to form reliable statistics. "
             "Skipping CSV row.\n";

      continue;
    }

    // ---------------------------------------------------------------
    // Calculate mass stopping power.
    // ---------------------------------------------------------------
    const double thicknessUsedCm =
        thicknessCm;

    const double stoppingPowerMeVcm =
        result.meanDeltaE_MeV /
        thicknessUsedCm;

    const double massStoppingPower =
        stoppingPowerMeVcm /
        densityGcm3;

    // Statistical uncertainty.
    const double stdDevMassStoppingPower =
        (result.stdDevDeltaE_MeV /
         thicknessUsedCm) /
        densityGcm3;

    const double standardErrorOfMean =
        stdDevMassStoppingPower /
        std::sqrt(
            static_cast<double>(
                result.nEvents));

    const double relativeErrorPct =
        (massStoppingPower > 0.0)
            ? (standardErrorOfMean /
               massStoppingPower) *
                  100.0
            : 0.0;

    // ---------------------------------------------------------------
    // Write stopping-power result.
    // ---------------------------------------------------------------
    csv << materialLabel << ","
        << energyMeV << ","
        << massStoppingPower << ","
        << stdDevMassStoppingPower << ","
        << relativeErrorPct
        << "\n";

    csv.flush();

    // ---------------------------------------------------------------
    // Write diagnostics.
    // ---------------------------------------------------------------
    diag << materialLabel << ","
         << energyMeV << ","
         << thicknessUsedCm << ","
         << lossFraction << ","
         << result.stoppedFraction << ","
         << iterUsed << ","
         << result.meanTrackLength_mm << ","
         << result.meanEdep_MeV << ","
         << result.nEvents
         << "\n";

    diag.flush();

    // ---------------------------------------------------------------
    // Console output.
    // ---------------------------------------------------------------
    std::cout
        << "[StoppingPower] "
        << materialLabel
        << " E="
        << std::setw(6)
        << std::fixed
        << std::setprecision(1)
        << energyMeV
        << " MeV  thickness="
        << std::scientific
        << std::setprecision(3)
        << thicknessUsedCm
        << " cm  loss="
        << std::fixed
        << std::setprecision(2)
        << lossFraction * 100.0
        << "%  MassStoppingPower="
        << std::scientific
        << std::setprecision(5)
        << massStoppingPower
        << " MeV*cm^2/g  relErr="
        << std::fixed
        << std::setprecision(3)
        << relativeErrorPct
        << "%\n";
  }
}

} // namespace

int main(int argc, char** argv)
{
  Config cfg;

  ParseArgs(argc, argv, cfg);

  CLHEP::HepRandom::setTheSeed(cfg.seed);

  // ---------------------------------------------------------------------
  // Run manager + mandatory user initializations.
  // ---------------------------------------------------------------------
  auto runManagerType =
      (cfg.mtThreads > 0)
          ? G4RunManagerType::MT
          : G4RunManagerType::Serial;

  G4RunManager* runManager =
      G4RunManagerFactory::CreateRunManager(
          runManagerType,
          cfg.mtThreads);

  auto* detector =
      new DetectorConstruction();

  runManager->SetUserInitialization(
      detector);

  runManager->SetUserInitialization(
      new QBBC(0));

  auto* masterRunAction =
      new RunAction();

  runManager->SetUserInitialization(
      new ActionInitialization(
          masterRunAction));

  runManager->Initialize();

  // ---------------------------------------------------------------------
  // Quiet batch mode.
  // ---------------------------------------------------------------------
  G4UImanager* ui =
      G4UImanager::GetUIpointer();

  ui->ApplyCommand("/run/verbose 0");
  ui->ApplyCommand("/event/verbose 0");
  ui->ApplyCommand("/tracking/verbose 0");

  // ---------------------------------------------------------------------
  // Output files.
  // ---------------------------------------------------------------------
  std::ofstream spCsv(
      cfg.stoppingPowerCsv);

  spCsv
      << "Material,"
         "Energy_MeV,"
         "MassStoppingPower_MeVcm2g,"
         "StandardDeviation,"
         "RelativeError\n";

  spCsv
      << std::scientific
      << std::setprecision(6);

  std::ofstream spDiag(
      cfg.stoppingPowerDiagCsv);

  spDiag
      << "Material,"
         "Energy_MeV,"
         "Thickness_cm,"
         "LossFraction,"
         "StoppedFraction,"
         "Iterations,"
         "MeanTrackLength_mm,"
         "MeanEdepInSlab_MeV,"
         "NEventsProduction\n";

  spDiag
      << std::scientific
      << std::setprecision(6);

  // ---------------------------------------------------------------------
  // Energy sweep.
  // ---------------------------------------------------------------------
  const std::vector<double> energies =
      BuildEnergyList();

  G4Timer totalTimer;

  totalTimer.Start();

  // ---------------------------------------------------------------------
  // Run stopping-power validation for each material.
  // ---------------------------------------------------------------------
  for (const MaterialSpec& material :
       kMaterials) {

    detector->SetMaterialByName(
        material.nistName);

    const double densityGcm3 =
        detector->GetSlabDensity();

    std::cout
        << "\n=== "
        << material.label
        << " ("
        << material.nistName
        << "), density = "
        << densityGcm3
        << " g/cm^3 ===\n";

    RunStoppingPowerSweep(
        runManager,
        detector,
        masterRunAction,
        cfg,
        material.label,
        densityGcm3,
        energies,
        spCsv,
        spDiag);
  }

  totalTimer.Stop();

  std::cout
      << "\nTotal wall-clock time: "
      << totalTimer.GetRealElapsed()
      << " s\n";

  std::cout
      << "Stopping-power results written to: "
      << cfg.stoppingPowerCsv
      << "\n";

  std::cout
      << "Stopping-power diagnostics written to: "
      << cfg.stoppingPowerDiagCsv
      << "\n";

  delete runManager;

  return 0;
}
