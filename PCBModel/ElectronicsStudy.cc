#include "ElectronicsStudy.hh"

#include "G4GeometryTolerance.hh"
#include "G4RunManager.hh"
#include "SimulationConfig.hh"
#include "detector.hh"
#include "PcbConstruction.hh"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <stdexcept>

namespace {
	constexpr const char* kSweepMaterials[]{ "G4_Al", "HDPE", kDummyShield };

	G4String ShieldLabel(const ShieldConfig& shield)
	{
		return shield.thickness > 0.0 ? shield.material : G4String("none");
	}

	void WriteShieldLayers(std::ostream& out, const ShieldConfig& shield)
	{
		const auto count = shield.LayerCount();
		out << ',' << count << ',';
		if (count == kDummyLayerMaterials.size()) {
			out << kDummyLayerMaterials.front();
			for (std::size_t layer = 1; layer < count; ++layer) {
				out << '|' << kDummyLayerMaterials[layer];
			}
		} else if (count == 1) {
			out << shield.material;
		}
	}

	void WriteCounts(std::ostream& out, const SimulationConfig& config, const char* scenario,
	                 G4double arealDensity, const UpsetDetector& scorer, const char* device,
	                 const UpsetCounts& counts)
	{
		const auto events = scorer.EventCount();
		const auto faceBeam = config.beam.sampleShieldFace;
		const char* circularShape = config.beam.radius > 0.0 ? "disk" : "pencil";
		out << scenario << ',' << device << ','
		    << ShieldLabel(config.shield) << ','
		    << config.shield.thickness / mm << ',' << arealDensity / (g / cm2) << ','
		    << config.shield.distanceToDetector / mm << ',' << config.beam.energy / MeV << ','
		    << config.electronics.beamTarget << ',' << config.beam.radius / mm << ','
		    << config.beam.position.z() / mm << ',' << config.run.randomSeed << ','
		    << config.electronics.criticalChargeFc << ',' << config.electronics.collectionWindow / picosecond << ','
		    << events << ',' << counts.eventsWithDeposit << ',' << counts.eventsWithCandidate << ','
		    << counts.candidateCells << ',' << static_cast<G4double>(counts.eventsWithCandidate) / events << ','
		    << (faceBeam ? "rectangle" : circularShape) << ','
		    << (faceBeam ? config.shield.width / mm : 0.0) << ','
		    << (faceBeam ? config.shield.height / mm : 0.0);
		WriteShieldLayers(out, config.shield);
		out << '\n';
	}

	void WriteCandidates(std::ostream& out, const SimulationConfig& config, const char* scenario,
	                     const std::vector<UpsetCandidate>& candidates)
	{
		for (const auto& candidate : candidates) {
			const auto& cell = candidate.cell;
			const auto& trigger = candidate.trigger;
			out << scenario << ',' << candidate.eventId << ',' << ElectronicsBoard::kDigitalDevices.at(cell.device)
			    << ',' << cell.row << ',' << cell.column << ',' << trigger.time / picosecond << ','
			    << trigger.position.x() / um << ',' << trigger.position.y() / um << ',' << trigger.position.z() / um << ','
			    << candidate.chargeFc << ',' << candidate.primaryIonizingEnergy / keV << ','
			    << candidate.secondaryIonizingEnergy / keV << ',' << trigger.energy / keV << ','
			    << trigger.trackId << ',' << trigger.parentId << ',' << trigger.stepNumber << ','
			    << trigger.particle << ',' << trigger.creatorProcess << ',' << trigger.creationVolume << ','
			    << trigger.stepProcess << ',' << ShieldLabel(config.shield) << ','
			    << config.shield.thickness / mm << ',' << config.beam.energy / MeV << '\n';
		}
	}
}

void ConfigureElectronics(SimulationConfig& config)
{
	config.beam.position = ElectronicsBoard::BeamTarget(config.electronics.beamTarget);
	const auto sourceZ = ElectronicsBoard::FrontZ() - config.shield.distanceToDetector
	                   - config.shield.thickness - 20 * mm;
	config.beam.position.setZ(sourceZ);
	if (config.beam.energy <= 0.0 || config.beam.radius < 0.0) {
		throw std::invalid_argument("Electronics requires positive beam energy and a nonnegative beam radius.");
	}
	const auto halfWidth = config.beam.sampleShieldFace ? config.shield.width / 2 : config.beam.radius;
	const auto halfHeight = config.beam.sampleShieldFace ? config.shield.height / 2 : config.beam.radius;
	if (std::abs(config.beam.position.x()) + halfWidth >= kWorldHalfLength
	    || std::abs(config.beam.position.y()) + halfHeight >= kWorldHalfLength) {
		throw std::invalid_argument("The beam footprint must fit inside the simulated world.");
	}
	if (config.shield.thickness < 0.0 || config.shield.distanceToDetector < 0.0 || sourceZ <= -kWorldHalfLength) {
		throw std::invalid_argument("Shield thickness and gap must be nonnegative and leave the source inside the world.");
	}
	const auto minThickness = 2 * G4GeometryTolerance::GetInstance()->GetSurfaceTolerance();
	if (config.shield.thickness > 0.0 && config.shield.thickness < minThickness * config.shield.LayerCount()) {
		throw std::invalid_argument("Shield layer thickness is below Geant4's geometry tolerance.");
	}
	if (config.electronics.criticalChargeFc <= 0.0 || config.electronics.collectionWindow <= 0.0) {
		throw std::invalid_argument("Critical charge and collection window must be positive.");
	}
	const auto& replayScenario = config.electronics.replayScenario;
	if (!replayScenario.empty() && config.electronics.replayEvent < 0) {
		throw std::invalid_argument("--replay-scenario requires --replay-event.");
	}
	if (!replayScenario.empty() && replayScenario != "unshielded" && replayScenario != "shielded") {
		throw std::invalid_argument("--replay-scenario must be unshielded or shielded.");
	}
	if (replayScenario == "shielded" && config.shield.thickness == 0.0) {
		throw std::invalid_argument("A shielded replay requires positive shield thickness.");
	}
}

void RunElectronicsStudy(G4RunManager& runManager, DetectorConstruction& detector,
                         SimulationConfig& config)
{
	const std::filesystem::path summaryPath{std::string(config.run.outputCsvFilename)};
	const auto candidatesPath = summaryPath.parent_path() / (summaryPath.stem().string() + "_candidates.csv");
	std::ofstream summary(summaryPath);
	if (!summary) {
		throw std::runtime_error("Unable to open upset summary: " + summaryPath.string());
	}
	std::ofstream candidates(candidatesPath);
	if (!candidates) {
		throw std::runtime_error("Unable to open candidate CSV: " + candidatesPath.string());
	}
	summary << std::setprecision(12)
	        << "scenario,device,shield_material,shield_thickness_mm,shield_areal_density_g_cm2,shield_gap_mm,"
	        << "proton_energy_MeV,beam_target,beam_radius_mm,beam_source_z_mm,random_seed,critical_charge_fC,"
	        << "collection_window_ps,primaries,events_with_cell_deposit,events_with_seu_candidate,"
	        << "seu_candidate_cells,candidate_probability_per_primary,beam_shape,beam_width_mm,beam_height_mm,"
	        << "shield_layer_count,shield_layer_materials_upstream_to_downstream\n";
	candidates << std::setprecision(12)
	           << "scenario,event_id,device,row,column,trigger_step_end_ps,x_um,y_um,z_um,collected_charge_fC,"
	           << "primary_ionizing_keV,secondary_ionizing_keV,trigger_step_ionizing_keV,track_id,parent_id,"
	           << "track_step,particle,creator_process,creation_volume,step_defining_process,"
	           << "shield_material,shield_thickness_mm,proton_energy_MeV\n";

	const auto runCase = [&](const char* scenario) {
		const auto arealDensity = DetectorConstruction::ShieldArealDensity(config.shield);
		runManager.Initialize();
		auto& scorer = detector.GetUpsetDetector();
		scorer.ResetRun();
		G4cout << "Running " << scenario << " electronics scenario with "
		       << ShieldLabel(config.shield) << ", "
		       << config.shield.thickness / mm << " mm at " << config.beam.energy / MeV << " MeV" << G4endl;
		runManager.BeamOn(config.run.numberOfEvents);
		if (scorer.EventCount() != config.run.numberOfEvents) {
			throw std::runtime_error(std::string("Incomplete electronics run for ") + scenario);
		}
		WriteCounts(summary, config, scenario, arealDensity, scorer, "board", scorer.BoardCounts());
		for (std::size_t device = 0; device < ElectronicsBoard::kDigitalDevices.size(); ++device) {
			WriteCounts(summary, config, scenario, arealDensity, scorer, ElectronicsBoard::kDigitalDevices[device],
			            scorer.DeviceCounts()[device]);
		}
		WriteCandidates(candidates, config, scenario, scorer.Candidates());
		G4cout << scenario << " " << scorer.BoardCounts().eventsWithCandidate << " of " << scorer.EventCount()
		       << " primary events had an SEU candidate" << G4endl;
	};

	if (config.run.sweepEnergies.empty()) {
		const auto material = config.shield.material;
		const auto thickness = config.shield.thickness;
		detector.SetShieldMaterialAndThickness(material, 0.0);
		runCase("unshielded");
		if (thickness > 0.0) {
			detector.SetShieldMaterialAndThickness(material, thickness);
			runCase("shielded");
		}
	} else {
		for (const auto energy : config.run.sweepEnergies) {
			config.beam.energy = energy;
			for (const auto* material : kSweepMaterials) {
				for (const auto thickness : config.run.sweepThicknesses) {
					detector.SetShieldMaterialAndThickness(material, thickness);
					ConfigureElectronics(config);
					runCase("shielded");
				}
			}
		}
	}
	summary.close();
	candidates.close();
	if (!summary || !candidates) {
		throw std::runtime_error("Unable to finish writing electronics CSVs.");
	}
	G4cout << "Upset summary written to " << summaryPath.string() << G4endl;
	G4cout << "Candidate events written to " << candidatesPath.string() << G4endl;
}
