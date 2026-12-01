#include "ElectronicsStudy.hh"
#include "PcbConstruction.hh"
#include "SimulationConfig.hh"
#include "StudyOptions.hh"
#include "Visualization.hh"
#include "action.hh"
#include "detector.hh"
#include "physics.hh"

#include "G4RunManager.hh"
#include "G4UImanager.hh"
#include "Randomize.hh"

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char* argv[]) try {
    SimulationConfig config;
    ApplyCommandLineArguments(config, argc, argv);
    const bool visualization = config.run.interactive || !config.run.visualizationMacro.empty();
    const bool replay = config.electronics.replayEvent >= 0;
    if (config.electronics.replayScenario == "unshielded") {
        // Keep the same source position as in the original comparison.
        config.shield.thickness = 0;
    }
    if (!visualization && !replay) {
        const std::filesystem::path output{std::string(config.run.outputCsvFilename)};
        if (output.has_parent_path()) {
            std::filesystem::create_directories(output.parent_path());
        }
    }

    G4Random::setTheSeed(config.run.randomSeed);
    G4RunManager runManager;
    DetectorConstruction::ShieldArealDensity(config.shield);
    auto* detector = new DetectorConstruction(config);
    runManager.SetUserInitialization(detector);
    runManager.SetUserInitialization(new PhysicsList());
    runManager.SetUserInitialization(new ActionInitialization(config));

    if (visualization) {
        runManager.Initialize();
        RunVisualization(runManager, argv[0], config);
        return EXIT_SUCCESS;
    }

    auto* ui = G4UImanager::GetUIpointer();
    ui->ApplyCommand("/run/verbose 0");
    ui->ApplyCommand("/event/verbose 0");
    ui->ApplyCommand("/tracking/verbose 0");
    if (replay) {
        runManager.Initialize();
        runManager.BeamOn(1);
        if (detector->GetUpsetDetector().EventCount() != 1) {
            throw std::runtime_error("The replay event did not complete.");
        }
    } else {
        RunElectronicsStudy(runManager, *detector, config);
    }
    return EXIT_SUCCESS;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}
