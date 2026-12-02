#include "SweepCsv.h"

#include "ShieldingStudy.h"
#include "SimulationConfig.h"
#include "TransportScoring.h"
#include "UpsetDetector.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace {
	std::ofstream OpenCsv(const std::filesystem::path& path)
	{
		std::ofstream out(path);
		if (!out) {
			throw std::runtime_error("Unable to open CSV: " + path.string());
		}
		out.exceptions(std::ios::failbit | std::ios::badbit);
		out << std::setprecision(12);
		return out;
	}

	std::filesystem::path CompanionPath(const std::filesystem::path& path, const char* suffix)
	{
		return path.parent_path() / (path.stem().string() + suffix + ".csv");
	}

	void WriteShieldColumns(std::ostream& out, const ShieldConfig& shield, const G4String& material,
	                        G4double arealDensity, const AdditiveConfiguration* formulation)
	{
		const char* layout = shield.layered ? "multilayer" : "homogeneous";
		const char* geometry = shield.thickness > 0.0 ? layout : "none";
		out << material << ',' << shield.thickness / mm << ',' << arealDensity / kArealDensityUnit
		    << ',' << shield.distanceToDetector / mm << ',' << geometry
		    << ',' << shield.upstream.material << ',' << shield.upstream.thickness / mm
		    << ',' << shield.downstream.material << ',' << shield.downstream.thickness / mm << ',';
		if (formulation != nullptr) {
			out << formulation->pdmsMassFraction << ',' << formulation->hdpeMassFraction
			    << ',' << formulation->waterMassFraction;
		} else {
			out << ",,";
		}
	}

	void WriteBeamColumns(std::ostream& out, const SimulationConfig& config)
	{
		const auto& beam = config.beam;
		const auto& shield = config.shield;
		const auto& electronics = config.electronics;
		const char* shape = "pencil";
		G4double beamWidth = 0.0;
		G4double beamHeight = 0.0;
		if (beam.sampleShieldFace) {
			shape = "rectangle";
			beamWidth = shield.width / mm;
			beamHeight = shield.height / mm;
		} else if (beam.radius > 0.0) {
			shape = "disk";
		}

		out << beam.energy / MeV << ',' << electronics.beamTarget << ',' << beam.radius / mm
		    << ',' << beam.position.z() / mm << ',' << shape << ',' << beamWidth << ',' << beamHeight;
	}

	void WriteTransportColumns(std::ostream& out, const TransportSummary& summary, G4int primaries)
	{
		const auto exits = summary.primaryExitCount;
		const auto meanExitEnergy = exits > 0 ? summary.primaryExitEnergy / exits / MeV : 0.0;
		out << exits << ',' << static_cast<G4double>(exits) / primaries
		    << ',' << summary.primaryStoppedCount << ',' << summary.primaryOtherExitCount
		    << ',' << summary.primaryMissedShieldCount << ',' << meanExitEnergy
		    << ',' << summary.secondaryCrossings;
	}

	void WriteUpsetColumns(std::ostream& out, const UpsetCounts& counts, G4int events)
	{
		const auto total = counts.primaryIonizingEnergy + counts.secondaryIonizingEnergy;
		const auto meanEnergy = total / events;
		G4double variance = 0.0;
		if (events > 1) {
			const auto centeredSum = counts.ionizingEnergySquared - events * meanEnergy * meanEnergy;
			variance = std::max(0.0, centeredSum / (events - 1));
		}
		out << counts.eventsWithDeposit << ',' << counts.eventsWithCandidate << ',' << counts.candidateCells
		    << ',' << static_cast<G4double>(counts.eventsWithCandidate) / events
		    << ',' << counts.primaryIonizingEnergy / keV << ',' << counts.secondaryIonizingEnergy / keV
		    << ',' << meanEnergy / keV << ',' << std::sqrt(variance / events) / keV;
	}

	void WriteCandidates(std::ostream& out, const std::string& caseId, const char* scenario,
	                     const std::vector<UpsetCandidate>& candidates)
	{
		for (const auto& candidate : candidates) {
			const auto& cell = candidate.cell;
			const auto& trigger = candidate.trigger;
			out << caseId << ',' << scenario << ',' << candidate.eventId << ','
			    << ElectronicsBoard::kDigitalDevices.at(cell.device) << ',' << cell.row << ',' << cell.column
			    << ',' << trigger.time / picosecond << ',' << trigger.position.x() / um << ','
			    << trigger.position.y() / um << ',' << trigger.position.z() / um << ',' << candidate.chargeFc
			    << ',' << candidate.primaryIonizingEnergy / keV << ',' << candidate.secondaryIonizingEnergy / keV
			    << ',' << trigger.energy / keV << ',' << trigger.trackId << ',' << trigger.parentId << ','
			    << trigger.stepNumber << ',' << trigger.particle << ',' << trigger.creatorProcess
			    << ',' << trigger.creationVolume << ',' << trigger.stepProcess << '\n';
		}
	}

	template <typename Value>
	Value MapValue(const std::map<G4String, Value>& values, const G4String& key)
	{
		const auto found = values.find(key);
		return found == values.end() ? Value{} : found->second;
	}

	void WriteParticleTypes(std::ostream& out, const std::string& caseId, const TransportSummary& summary)
	{
		std::set<G4String> particleTypes;
		for (const auto& entry : summary.crossingsByType) {
			particleTypes.insert(entry.first);
		}
		for (const auto& entry : summary.cellIonizingEnergyByType) {
			particleTypes.insert(entry.first);
		}
		for (const auto& type : particleTypes) {
			out << caseId << ',' << type << ',' << MapValue(summary.crossingsByType, type) << ','
			    << MapValue(summary.cellIonizingEnergyByType, type) / keV << '\n';
		}
	}

	const char* TrackOutcomeName(TrackOutcome outcome)
	{
		switch (outcome) {
		case TrackOutcome::MissedShield: return "missed_shield";
		case TrackOutcome::EnteredShield: return "entered_shield";
		case TrackOutcome::ExitedDownstream: return "exited_downstream";
		case TrackOutcome::StoppedInShield: return "stopped_in_shield";
		case TrackOutcome::OtherExit: return "left_shield_other";
		}
		throw std::logic_error("Unknown track outcome.");
	}

	void WriteTracks(std::ostream& out, const std::string& caseId, const TransportScoring& transport)
	{
		for (const auto& [key, track] : transport.Tracks()) {
			out << caseId << ',' << key.first << ',' << key.second << ',' << track.parentId
			    << ',' << track.particle << ',' << track.creatorProcess << ',' << track.creationVolume
			    << ',' << track.creationZ / cm << ',' << track.creationEnergy / MeV << ',';
			if (track.outcome == TrackOutcome::ExitedDownstream) {
				out << track.exitEnergy / MeV;
			}
			out << ',' << track.cellIonizingEnergy / keV << ',' << track.primaryShieldEnergyDeposited / MeV
			    << ',' << TrackOutcomeName(track.outcome) << ',';
			if (track.outcome == TrackOutcome::StoppedInShield) {
				out << track.stoppingZ / cm;
			}
			out << '\n';
		}
	}
}

SweepCsv::SweepCsv(const SimulationConfig& config) : fConfig(config)
{
	const std::filesystem::path path{std::string(config.run.outputCsvFilename)};
	if (path.has_parent_path()) {
		std::filesystem::create_directories(path.parent_path());
	}
	fSummary = OpenCsv(path);
	fCandidates = OpenCsv(CompanionPath(path, "_candidates"));
	fSummary << "study,case_id,scenario,device,configuration_id,configuration_type,shield_material,"
	         << "shield_thickness_mm,shield_areal_density_g_cm2,shield_gap_mm,shield_geometry,"
	         << "upstream_material,upstream_thickness_mm,downstream_material,downstream_thickness_mm,"
	         << "pdms_mass_fraction,hdpe_mass_fraction,water_mass_fraction,proton_energy_MeV,beam_target,"
	         << "beam_radius_mm,beam_source_z_mm,beam_shape,beam_width_mm,beam_height_mm,random_seed,"
	         << "critical_charge_fC,collection_window_ps,primaries,events_with_cell_deposit,events_with_seu_candidate,"
	         << "seu_candidate_cells,candidate_probability_per_primary,total_primary_cell_ionizing_keV,"
	         << "total_secondary_cell_ionizing_keV,mean_cell_ionizing_keV_per_primary,cell_ionizing_standard_error_keV,"
	         << "primary_exit_count,primary_exit_fraction,primary_stopped_count,primary_other_exit_count,"
	         << "primary_missed_shield_count,primary_mean_exit_energy_MeV,secondary_downstream_crossings\n";
	fCandidates << "case_id,scenario,event_id,device,row,column,trigger_step_end_ps,x_um,y_um,z_um,collected_charge_fC,"
	            << "primary_ionizing_keV,secondary_ionizing_keV,trigger_step_ionizing_keV,track_id,parent_id,"
	            << "track_step,particle,creator_process,creation_volume,step_defining_process\n";
	if (config.run.study == Study::Reference) {
		fParticleTypes = OpenCsv(CompanionPath(path, "_particle_types"));
		fTracks = OpenCsv(CompanionPath(path, "_tracks"));
		fParticleTypes << "case_id,particle_type,downstream_crossings,cell_ionizing_energy_keV\n";
		fTracks << "case_id,event_id,track_id,parent_id,particle,creator_process,creation_volume,creation_z_cm,"
		        << "creation_energy_MeV,exit_energy_MeV,cell_ionizing_energy_keV,"
		        << "primary_shield_energy_deposited_MeV,track_outcome,stopping_z_cm\n";
	}
}

void SweepCsv::WriteCase(G4double arealDensity, const AdditiveConfiguration* formulation,
                         const UpsetDetector& scorer, const TransportScoring& transport)
{
	const auto& shield = fConfig.shield;
	const auto& electronics = fConfig.electronics;
	const char* study = StudyName(fConfig.run.study);
	const bool hasShield = shield.thickness > 0.0;
	const char* scenario = hasShield ? "shielded" : "unshielded";
	const G4String material = hasShield ? shield.material : G4String("none");
	const auto& configurationId = formulation != nullptr ? formulation->id : material;
	const char* layout = shield.layered ? "multilayer" : "homogeneous";
	const G4String configurationType = formulation != nullptr ? formulation->type : G4String(layout);
	const auto primaries = scorer.EventCount();

	std::ostringstream key;
	key << std::setprecision(12) << study << '/' << configurationId << '/'
	    << fConfig.beam.energy / MeV << '/' << arealDensity / kArealDensityUnit;
	const auto caseId = key.str();

	const auto writeDevice = [&](const char* device, const UpsetCounts& counts) {
		fSummary << study << ',' << caseId << ',' << scenario << ',' << device << ','
		         << configurationId << ',' << configurationType << ',';
		WriteShieldColumns(fSummary, shield, material, arealDensity, formulation);
		fSummary << ',';
		WriteBeamColumns(fSummary, fConfig);
		fSummary << ',' << fConfig.run.randomSeed
		         << ',' << electronics.criticalChargeFc << ',' << electronics.collectionWindow / picosecond
		         << ',' << primaries << ',';
		WriteUpsetColumns(fSummary, counts, primaries);
		fSummary << ',';
		WriteTransportColumns(fSummary, transport.Summary(), primaries);
		fSummary << '\n';
	};

	writeDevice("board", scorer.BoardCounts());
	for (std::size_t device = 0; device < ElectronicsBoard::kDigitalDevices.size(); ++device) {
		writeDevice(ElectronicsBoard::kDigitalDevices[device], scorer.DeviceCounts()[device]);
	}

	WriteCandidates(fCandidates, caseId, scenario, scorer.Candidates());
	if (fTracks.is_open()) {
		WriteParticleTypes(fParticleTypes, caseId, transport.Summary());
		WriteTracks(fTracks, caseId, transport);
	}
	fSummary.flush();
	fCandidates.flush();
}

void SweepCsv::Close()
{
	fSummary.close();
	fCandidates.close();
	if (fTracks.is_open()) {
		fParticleTypes.close();
		fTracks.close();
	}
}
