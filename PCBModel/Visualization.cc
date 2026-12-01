#include "Visualization.hh"

#include "G4RunManager.hh"
#include "G4UIExecutive.hh"
#include "G4UImanager.hh"
#include "G4VisExecutive.hh"
#include "SimulationConfig.hh"

#include <memory>
#include <stdexcept>
#include <string>

void RunVisualization(G4RunManager& runManager, char* executable, const SimulationConfig& config)
{
	const auto& options = config.run;
	char* uiArguments[] = {executable, nullptr};
	std::unique_ptr<G4UIExecutive> session;
	if (options.interactive) {
		session = std::make_unique<G4UIExecutive>(1, uiArguments);
	}
	G4VisExecutive visManager(1, uiArguments);
	visManager.Initialize();
	auto* ui = G4UImanager::GetUIpointer();
	if (!options.visualizationMacro.empty()) {
		ui->ExecuteMacroFile(options.visualizationMacro.c_str());
		if (ui->GetLastReturnCode() != 0) {
			throw std::runtime_error("Geant4 macro failed: " + std::string(options.visualizationMacro));
		}
	} else {
		visManager.SetDefaultXGeometryString("1000x760");
		const char* commands[] = {
			"/vis/open",
			"/vis/drawVolume",
			"/vis/viewer/set/autoRefresh false",
			"/vis/scene/add/trajectories smooth",
			"/vis/modeling/trajectories/create/drawByParticleID tracks",
			"/vis/modeling/trajectories/tracks/set proton cyan",
			"/vis/modeling/trajectories/tracks/set neutron yellow",
			"/vis/modeling/trajectories/tracks/set gamma magenta",
			"/vis/scene/endOfEventAction accumulate 20",
			"/vis/viewer/set/style surface",
			"/vis/viewer/set/background 0.07 0.10 0.14",
			"/vis/viewer/set/upVector 0 1 0",
			"/vis/viewer/set/viewpointVector 0.36 0.48 -1",
			"/vis/viewer/set/lightsMove with-camera",
			"/vis/viewer/set/lightsVector 1 0.3 1",
			"/vis/viewer/zoomTo 1.15",
			"/vis/viewer/set/lineSegmentsPerCircle 48",
			"/vis/viewer/set/autoRefresh true",
			"/vis/viewer/flush",
		};
		for (const auto* command : commands) {
			if (ui->ApplyCommand(command) != 0) {
				throw std::runtime_error(std::string("Geant4 visualization command failed: ") + command);
			}
		}
		if (visManager.GetCurrentViewer() == nullptr) {
			throw std::runtime_error("No Geant4 viewer opened. Check the installed visualization drivers.");
		}
		if (config.electronics.replayEvent >= 0) {
			runManager.BeamOn(1);
		}
	}
	if (session) {
		session->SessionStart();
	}
}
