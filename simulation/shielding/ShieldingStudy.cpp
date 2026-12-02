#include "ShieldingStudy.h"

#include "G4Material.hh"
#include "G4RunManager.hh"
#include "G4SystemOfUnits.hh"

#include "SimulationConfig.h"
#include "SweepCsv.h"
#include "TransportScoring.h"
#include "UpsetDetector.h"
#include "construction.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {
	struct StudyPoint {
		G4double protonEnergy;
		G4double arealDensity;
	};

	// The PCB reference and additive runs use fixed areal densities from the
	// historical HDPE tissue-dose plateau starts in Analysis/tables/compare_thickness.csv.
	constexpr StudyPoint kReferencePoints[] = {
		{20 * MeV, 0.2 * g / cm2},
		{25 * MeV, 0.4 * g / cm2},
		{30 * MeV, 0.6 * g / cm2},
		{35 * MeV, 0.8 * g / cm2},
		{40 * MeV, 1.1 * g / cm2},
		{45 * MeV, 1.5 * g / cm2},
		{50 * MeV, 1.8 * g / cm2},
		{55 * MeV, 2.2 * g / cm2},
		{60 * MeV, 2.6 * g / cm2},
		{65 * MeV, 3.1 * g / cm2},
		{70 * MeV, 3.5 * g / cm2},
		{75 * MeV, 3.5 * g / cm2},
	};

	std::vector<G4double> AdditiveFractions(const RunConfig& run)
	{
		if (run.additiveMassFraction) {
			return {*run.additiveMassFraction};
		}
		std::vector<G4double> fractions;
		for (G4int percent = 5; percent <= 95; percent += 5) {
			fractions.push_back(percent / 100.0);
		}
		return fractions;
	}

	std::vector<AdditiveConfiguration> BuildAdditiveConfigurations(const RunConfig& run)
	{
		const auto& selection = run.additiveConfiguration;
		if (selection != "all" && selection != "pdms_hdpe_composite" && selection != "hydrated_pdms"
		    && selection != "pdms_hdpe_layers_pdms_first" && selection != "pdms_hdpe_layers_hdpe_first") {
			throw std::invalid_argument("Unknown --configuration value: " + std::string(selection));
		}
		const auto selected = [&selection](const char* type) {
			return selection == "all" || selection == type;
		};

		// Register base materials before the blends and keep both reference formulations in the grid.
		DetectorConstruction::BuildShieldMaterial("Silicone");
		DetectorConstruction::BuildShieldMaterial("HDPE");
		DetectorConstruction::BuildShieldMaterial("G4_WATER");
		std::vector<AdditiveConfiguration> configurations = {
			{"reference_pdms", "reference", "Silicone", 1.0, 0.0, 0.0},
			{"reference_hdpe", "reference", "HDPE", 0.0, 1.0, 0.0},
		};

		for (const auto fraction : AdditiveFractions(run)) {
			std::ostringstream label;
			label << std::fixed << std::setprecision(6) << fraction;
			const G4String suffix = label.str();
			const auto pdmsFraction = 1.0 - fraction;
			const bool allowedHdpeFraction = fraction <= 0.40 + 1.0e-12;

			if (allowedHdpeFraction && selected("pdms_hdpe_composite")) {
				const G4String material = "PDMS_HDPE_wHDPE_" + suffix;
				DetectorConstruction::BuildPDMSHDPEComposite(fraction, material);
				configurations.push_back({
					"composite_wHDPE_" + suffix, "pdms_hdpe_composite", material, pdmsFraction, fraction, 0.0,
				});
			}
			if (selected("hydrated_pdms")) {
				const G4String material = "Hydrated_PDMS_wWater_" + suffix;
				DetectorConstruction::BuildHydratedPDMS(fraction, material);
				configurations.push_back({
					"hydrated_wWater_" + suffix, "hydrated_pdms", material, pdmsFraction, 0.0, fraction,
				});
			}
			if (!allowedHdpeFraction) {
				continue;
			}
			if (selected("pdms_hdpe_layers_pdms_first")) {
				configurations.push_back({
					"layers_pdms_hdpe_wHDPE_" + suffix, "pdms_hdpe_layers_pdms_first", "PDMS_HDPE_multilayer",
					pdmsFraction, fraction, 0.0, LayerOrder::PdmsFirst,
				});
			}
			if (selected("pdms_hdpe_layers_hdpe_first")) {
				configurations.push_back({
					"layers_hdpe_pdms_wHDPE_" + suffix, "pdms_hdpe_layers_hdpe_first", "HDPE_PDMS_multilayer",
					pdmsFraction, fraction, 0.0, LayerOrder::HdpeFirst,
				});
			}
		}
		return configurations;
	}

	G4double MaterialDensity(const G4String& name)
	{
		const auto* material = DetectorConstruction::BuildShieldMaterial(name);
		if (material == nullptr) {
			throw std::runtime_error("Unable to resolve density for shield material: " + std::string(name));
		}
		const auto density = material->GetDensity();
		if (density <= 0.0) {
			throw std::runtime_error("Shield material has non-positive density: " + std::string(name));
		}
		return density;
	}

	class ShieldingStudy {
	public:
		ShieldingStudy(G4RunManager& runManager, DetectorConstruction& detector,
		               const TransportScoring& transport, SimulationConfig& config)
			: fRunManager(runManager), fDetector(detector), fTransport(transport), fConfig(config), fCsv(config)
		{}

		void Run()
		{
			switch (fConfig.run.study) {
			case Study::Sweep:
				RunSweep();
				break;
			case Study::Reference:
				RunReference();
				break;
			case Study::Additives:
				RunAdditives();
				break;
			case Study::Stopping:
				RunStopping();
				break;
			case Study::Electronics:
				RunElectronics();
				break;
			}
			fCsv.Close();
			G4cout << "Wrote " << fConfig.run.outputCsvFilename << G4endl;
		}

	private:
		void RunCase(const StudyPoint& point, const AdditiveConfiguration* formulation = nullptr)
		{
			const auto upstreamFaceZ = fDetector.DownstreamShieldFaceZ() - fConfig.shield.thickness;
			if (fConfig.beam.position.z() >= upstreamFaceZ) {
				throw std::invalid_argument("The source must be upstream of the shield and PCB.");
			}

			const auto primaries = fConfig.run.numberOfEvents;
			fConfig.beam.energy = point.protonEnergy;
			fRunManager.Initialize();
			fRunManager.BeamOn(primaries);

			const auto& upsetScorer = fDetector.GetUpsetDetector();
			if (upsetScorer.EventCount() != primaries || fTransport.Summary().PrimaryCount() != primaries) {
				throw std::runtime_error("The run did not score every primary and shield outcome.");
			}
			fCsv.WriteCase(point.arealDensity, formulation, upsetScorer, fTransport);
		}

		void RunSlab(const G4String& material, const StudyPoint& point,
		             const AdditiveConfiguration* formulation = nullptr)
		{
			const auto thickness = point.arealDensity / MaterialDensity(material);
			fDetector.SetShieldMaterialAndThickness(material, thickness);
			RunCase(point, formulation);
		}

		void RunFormulation(const AdditiveConfiguration& formulation, const StudyPoint& point)
		{
			if (formulation.layerOrder == LayerOrder::SingleSlab) {
				RunSlab(formulation.material, point, &formulation);
				return;
			}
			// Each layer gets its share of the total mass per unit area.
			const ShieldLayer pdms{"Silicone", formulation.pdmsMassFraction * point.arealDensity / MaterialDensity("Silicone")};
			const ShieldLayer hdpe{"HDPE", formulation.hdpeMassFraction * point.arealDensity / MaterialDensity("HDPE")};
			if (formulation.layerOrder == LayerOrder::PdmsFirst) {
				fDetector.SetShieldLayers(formulation.material, pdms, hdpe);
			} else {
				fDetector.SetShieldLayers(formulation.material, hdpe, pdms);
			}
			RunCase(point, &formulation);
		}

		void RunSweep()
		{
			const auto& run = fConfig.run;
			std::vector<G4double> densities;
			if (run.sweepArealDensity) {
				densities.push_back(*run.sweepArealDensity);
			} else {
				for (G4int tenth = 1; tenth <= 35; ++tenth) {
					densities.push_back(0.1 * tenth * g / cm2);
				}
			}
			std::vector<G4double> energies;
			if (run.selectedEnergy) {
				energies.push_back(*run.selectedEnergy);
			} else {
				for (G4int energy = 5; energy <= 100; energy += 5) {
					energies.push_back(energy * MeV);
				}
			}
			for (const auto arealDensity : densities) {
				for (const auto energy : energies) {
					RunSlab(run.sweepMaterial, {energy, arealDensity});
				}
			}
		}

		std::vector<StudyPoint> ReferencePoints() const
		{
			const auto& energy = fConfig.run.selectedEnergy;
			std::vector<StudyPoint> points;
			for (const auto& point : kReferencePoints) {
				if (!energy || point.protonEnergy == *energy) {
					points.push_back(point);
				}
			}
			return points;
		}

		void RunReference()
		{
			const auto points = ReferencePoints();
			for (const G4String material : {"HDPE", "Silicone"}) {
				for (const auto& point : points) {
					RunSlab(material, point);
				}
			}
		}

		void RunAdditives()
		{
			const auto points = ReferencePoints();
			auto formulations = BuildAdditiveConfigurations(fConfig.run);
			const auto& id = fConfig.run.additiveConfigurationId;
			if (!id.empty()) {
				const auto otherFormulation = [&id](const auto& formulation) { return formulation.id != id; };
				formulations.erase(std::remove_if(formulations.begin(), formulations.end(), otherFormulation),
				                   formulations.end());
				if (formulations.empty()) {
					throw std::invalid_argument("Unknown additive configuration ID: " + std::string(id));
				}
			}
			for (const auto& formulation : formulations) {
				for (const auto& point : points) {
					RunFormulation(formulation, point);
				}
			}
		}

		void RunStopping()
		{
			const auto& run = fConfig.run;
			const auto& type = run.additiveConfiguration;
			if (type != "pdms_hdpe_composite" && type != "hydrated_pdms") {
				throw std::invalid_argument("Stopping supports pdms_hdpe_composite or hydrated_pdms.");
			}

			const auto formulations = BuildAdditiveConfigurations(run);
			const auto isSelected = [&type](const auto& formulation) { return formulation.type == type; };
			const auto selected = std::find_if(formulations.begin(), formulations.end(), isSelected);
			if (selected == formulations.end()) {
				throw std::invalid_argument("The requested stopping fraction is outside the study's limits.");
			}

			const auto firstTenth = std::lround(10.0 * run.stoppingMinArealDensity);
			const auto lastTenth = std::lround(10.0 * run.stoppingMaxArealDensity);
			for (auto tenth = firstTenth; tenth <= lastTenth; ++tenth) {
				RunFormulation(*selected, {*run.selectedEnergy, 0.1 * tenth * g / cm2});
			}
		}

		void RunElectronics()
		{
			const auto material = fConfig.shield.material;
			const auto thickness = fConfig.shield.thickness;
			const auto energy = fConfig.beam.energy;

			fDetector.SetShieldMaterialAndThickness(material, 0.0);
			RunCase({energy, 0.0});
			if (thickness > 0.0) {
				const auto arealDensity = MaterialDensity(material) * thickness;
				fDetector.SetShieldMaterialAndThickness(material, thickness);
				RunCase({energy, arealDensity});
			}
		}

		G4RunManager& fRunManager;
		DetectorConstruction& fDetector;
		const TransportScoring& fTransport;
		SimulationConfig& fConfig;
		SweepCsv fCsv;
	};
}

void RunShieldingStudy(G4RunManager& runManager, DetectorConstruction& detector,
                       const TransportScoring& transport, SimulationConfig& config)
{
	ShieldingStudy(runManager, detector, transport, config).Run();
}
