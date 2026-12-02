#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>

#include "G4EmStandardPhysics_option4.hh"
#include "G4ProductionCutsTable.hh"
#include "G4RunManager.hh"
#include "G4UImanager.hh"
#include "G4UserRunAction.hh"
#include "QBBC.hh"
#include "Randomize.hh"

#include "ShieldingStudy.h"
#include "SimulationConfig.h"
#include "SteppingAction.h"
#include "StudyOptions.h"
#include "TrackingAction.h"
#include "TransportScoring.h"
#include "UpsetDetector.h"
#include "Visualization.h"
#include "construction.h"
#include "generator.h"

namespace {
	// Geant4 calls this for each case and for runs issued from the viewer.
	class ResetScoresOnRun : public G4UserRunAction {
	public:
		ResetScoresOnRun(const DetectorConstruction& detector, TransportScoring& transport)
			: fDetector(detector), fTransport(transport)
		{}

		void BeginOfRunAction(const G4Run*) override
		{
			fTransport.Reset();
			fDetector.GetUpsetDetector().ResetRun();
		}

	private:
		const DetectorConstruction& fDetector;
		TransportScoring& fTransport;
	};

	void ConfigurePhysics(G4RunManager& runManager)
	{
		auto physics = std::make_unique<QBBC>(0);
		physics->ReplacePhysics(new G4EmStandardPhysics_option4(0));
		G4ProductionCutsTable::GetProductionCutsTable()->SetEnergyRange(100 * eV, 100 * TeV);
		physics->SetDefaultCutValue(10 * um);
		runManager.SetUserInitialization(physics.release());
	}
}

int main(int argc, char* argv[]) try
{
	SimulationConfig config;
	config.run.sweepMaterial = SHIELDING_DEFAULT_MATERIAL;
	if (!ApplyCommandLineArguments(config, argc, argv, SHIELDING_DEFAULT_STUDY)) {
		return EXIT_SUCCESS;
	}
	G4Random::setTheSeed(config.run.randomSeed);

	// The run manager owns the Geant4 actions. Their inputs live until it shuts down.
	TransportScoring transport(config);
	G4RunManager runManager;
	auto* detector = new DetectorConstruction(config, transport);
	runManager.SetUserInitialization(detector);
	if (config.electronics.replayScenario == "unshielded") {
		detector->SetShieldMaterialAndThickness(config.shield.material, 0.0);
	}
	if (config.shield.thickness > 0.0
	    && DetectorConstruction::BuildShieldMaterial(config.shield.material) == nullptr) {
		throw std::invalid_argument("Unknown shield material: " + std::string(config.shield.material));
	}

	ConfigurePhysics(runManager);
	runManager.SetUserAction(new ResetScoresOnRun(*detector, transport));
	runManager.SetUserAction(new PrimaryGenerator(config));
	runManager.SetUserAction(new SteppingAction(*detector, transport));
	runManager.SetUserAction(new TrackingAction(transport));

	auto* ui = G4UImanager::GetUIpointer();
	ui->ApplyCommand("/run/verbose 0");
	ui->ApplyCommand("/event/verbose 0");
	ui->ApplyCommand("/tracking/verbose 0");

	if (config.run.interactive || !config.run.visualizationMacro.empty()) {
		runManager.Initialize();
		RunVisualization(runManager, argv[0], config);
	} else if (config.electronics.Replaying()) {
		runManager.Initialize();
		runManager.BeamOn(1);
		if (detector->GetUpsetDetector().EventCount() != 1) {
			throw std::runtime_error("The replay event did not complete.");
		}
	} else {
		RunShieldingStudy(runManager, *detector, transport, config);
	}
	return EXIT_SUCCESS;
} catch (const std::exception& error) {
	std::cerr << error.what() << '\n';
	return EXIT_FAILURE;
}
