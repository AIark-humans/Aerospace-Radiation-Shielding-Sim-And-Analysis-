#include <fstream>
#include <iomanip>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "G4Material.hh"
#include "G4RunManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4UImanager.hh"
#include "Randomize.hh"
#include "QBBC.hh"

#include "action.h"
#include "construction.h"
#include "generator.h"
#include "RunAction.h"
#include "SimulationConfig.h"

namespace {
	constexpr G4int kEventsPerRun = 100000;

	struct SweepPoint {
		G4String shieldMaterial;
		G4double arealDensity;
		G4double shieldThickness;
		G4double protonEnergy;
	};

	void ConfigureSimulation(SimulationConfig& config)
	{
		config.shield.material = "HDPE";
		config.shield.thickness = 1.0 * cm;
		config.shield.width = 16.0 * cm;
		config.shield.height = 16.0 * cm;
		config.shield.distanceToDetector = 2 * mm;

		config.beam.particleType = "proton";
		config.beam.energy = 10.0 * MeV;
		config.beam.position = G4ThreeVector(0.0, 0.0, -20.0 * cm);
		config.beam.direction = G4ThreeVector(0.0, 0.0, 1.0);
		config.beam.radius = 2.0 * mm;

		config.detector.skinThickness = 2.5 * mm;
		config.detector.organThickness = 5.0 * cm;
		config.detector.width = 10.0 * cm;
		config.detector.height = 10.0 * cm;
		config.detector.position = G4ThreeVector(0.0, 0.0, 8.0 * cm);
		config.detector.material = "G4_SKIN_ICRP";

		config.run.numberOfEvents = kEventsPerRun;
		config.run.outputCsvFilename = "../data/shielding_parameter_sweep.csv";
		config.run.randomSeed = 12345;
	}

	void ConfigureBatchVerbosity()
	{
		auto* uiManager = G4UImanager::GetUIpointer();
		uiManager->ApplyCommand("/run/verbose 0");
		uiManager->ApplyCommand("/event/verbose 0");
		uiManager->ApplyCommand("/tracking/verbose 0");
	}

	std::vector<G4String> ShieldMaterials()
	{
		return {"Polyimide"};
	}

	// Areal densities to sweep, in g/cm^2. Physical thickness depends on the
	// shield material's density, so this list is converted to a thickness
	// per-material in ShieldThicknessesForMaterial() rather than being a
	// fixed thickness list itself.
	std::vector<G4double> ArealDensitiesGramPerCm2()
	{
		return {0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0, 2.1 , 2.2, 2.3, 2.4, 2.5, 2.6, 2.7, 2.8, 2.9, 3.0, 3.1, 3.2, 3.3, 3.4, 3.5};
	}

	struct ThicknessPoint {
		G4double arealDensity;
		G4double thickness;
	};

	std::vector<ThicknessPoint> ShieldThicknessesForMaterial(const G4String& materialName)
	{
		G4Material* material = DetectorConstruction::BuildShieldMaterial(materialName);
		if (material == nullptr) {
			throw std::runtime_error("Unable to resolve density for shield material: " + std::string(materialName));
		}

		const G4double density = material->GetDensity();
		if (density <= 0.0) {
			throw std::runtime_error("Shield material has non-positive density: " + std::string(materialName));
		}

		std::vector<ThicknessPoint> points;
		for (const auto arealDensityGramPerCm2 : ArealDensitiesGramPerCm2()) {
			const G4double arealDensity = arealDensityGramPerCm2 * g / (cm * cm);
			points.push_back({arealDensity, arealDensity / density});
		}
		return points;
	}

	std::vector<G4double> ProtonEnergies()
	{
		std::vector<G4double> values;
		values.push_back(5 * MeV);
		for (G4int energyMeV = 10; energyMeV <= 100; energyMeV += 5) {
			values.push_back(energyMeV * MeV);
		}
		return values;
	}

	void WriteSweepHeader(std::ofstream& out)
	{
		out << "shield_material,"
		    << "areal_density_g_cm2,"
		    << "shield_thickness_cm,"
		    << "proton_energy_MeV,"
		    << "number_of_primary_particles,"
		    << "total_energy_deposited_detector_MeV,"
		    << "total_energy_deposited_skin_MeV,"
		    << "total_energy_deposited_organ_MeV,"
			<< "total_energy_deposited_organ_squared_MeV2,"
		    << "total_absorbed_dose_detector_Gy,"
		    << "total_absorbed_dose_skin_Gy,"
		    << "total_absorbed_dose_organ_Gy,"
		    << "mean_dose_per_proton_skin_Gy,"
		    << "mean_dose_per_proton_organ_Gy,"
		    << "mean_dose_per_proton_Gy,"
		    << "mean_energy_deposited_per_proton_MeV,"
		    << "mean_energy_deposited_per_proton_skin_MeV,"
		    << "mean_energy_deposited_per_proton_organ_MeV,"
		    << "skin_mass_kg,"
		    << "organ_mass_kg,"
		    << "detector_mass_kg,"
		    << "scored_skin_events,"
		    << "scored_organ_events,"
		    << "proton_dose_organ_Gy,"
		    << "neutron_dose_organ_Gy,"
		    << "gamma_dose_organ_Gy,"
			<< "equivalent_dose_Sv,"
			<< "equivalent_dose_squared_Sv2"
		    << '\n';
	}

	void WriteSweepRow(std::ofstream& out, const SweepPoint& point, const RunSummary& summary, G4int numberOfEvents)
	{
		out << point.shieldMaterial << ','
		    << point.arealDensity / (g / (cm * cm)) << ','
		    << point.shieldThickness / cm << ','
		    << point.protonEnergy / MeV << ','
		    << numberOfEvents << ','
		    << summary.detectorEnergyDeposited / MeV << ','
		    << summary.skinEnergyDeposited / MeV << ','
		    << summary.organEnergyDeposited / MeV << ','
			<< summary.organEnergyDepositedSquared / (MeV * MeV) << ','
		    << summary.detectorDose / gray << ','
		    << summary.skinDose / gray << ','
		    << summary.organDose / gray << ','
		    << (summary.skinDose / gray) / numberOfEvents << ','
		    << (summary.organDose / gray) / numberOfEvents << ','
		    << (summary.detectorDose / gray) / numberOfEvents << ','
		    << (summary.detectorEnergyDeposited / MeV) / numberOfEvents << ','
		    << (summary.skinEnergyDeposited / MeV) / numberOfEvents << ','
		    << (summary.organEnergyDeposited / MeV) / numberOfEvents << ','
		    << summary.skinMass / kg << ','
		    << summary.organMass / kg << ','
		    << summary.detectorMass / kg << ','
		    << summary.scoredSkinEvents << ','
		    << summary.scoredOrganEvents << ','
			<< summary.protonDoseOrgan / gray << ','
			<< summary.neutronDoseOrgan / gray << ','
			<< summary.gammaDoseOrgan / gray << ','
			<< summary.equivalentDose / gray << ','
			<< summary.equivalentDoseSquared / (gray * gray)
		    << '\n';
	}

	void ApplySweepPoint(DetectorConstruction* detectorConstruction, PrimaryGenerator* primaryGenerator, const SweepPoint& point)
	{
		detectorConstruction->SetShieldMaterialAndThickness(point.shieldMaterial, point.shieldThickness);
		primaryGenerator->SetParticleType("proton");
		primaryGenerator->SetBeamEnergy(point.protonEnergy);
	}

	void RunParameterSweep(G4RunManager* runManager,
	                       DetectorConstruction* detectorConstruction,
	                       PrimaryGenerator* primaryGenerator,
	                       RunAction* runAction,
	                       const SimulationConfig& config)
	{
		std::ofstream out(config.run.outputCsvFilename);
		if (!out) {
			throw std::runtime_error("Unable to open sweep CSV output file.");
		}

		out << std::setprecision(10);
		WriteSweepHeader(out);

		for (const auto& material : ShieldMaterials()) {
			for (const auto& thicknessPoint : ShieldThicknessesForMaterial(material)) {
				for (const auto energy : ProtonEnergies()) {
					const SweepPoint point{material, thicknessPoint.arealDensity, thicknessPoint.thickness, energy};
					ApplySweepPoint(detectorConstruction, primaryGenerator, point);
					runManager->BeamOn(config.run.numberOfEvents);
					WriteSweepRow(out, point, runAction->GetRunSummary(), config.run.numberOfEvents);
				}
			}
		}
	}
}

int main()
{
	auto config = std::make_shared<SimulationConfig>();
	ConfigureSimulation(*config);
	G4Random::setTheSeed(config->run.randomSeed);

	auto* runManager = new G4RunManager();
	auto* detectorConstruction = new DetectorConstruction(config);

	runManager->SetUserInitialization(detectorConstruction);
	runManager->SetUserInitialization(new QBBC());
	runManager->SetUserInitialization(new ActionInitialization(config));
	runManager->SetNumberOfThreads(8);
	runManager->Initialize();
	ConfigureBatchVerbosity();

	auto* primaryGenerator = PrimaryGenerator::Instance();
	auto* runAction = RunAction::Instance();
	if (primaryGenerator == nullptr || runAction == nullptr) {
		throw std::runtime_error("Simulation actions were not initialized.");
	}

	RunParameterSweep(runManager, detectorConstruction, primaryGenerator, runAction, *config);

	delete runManager;
	return 0;
}
