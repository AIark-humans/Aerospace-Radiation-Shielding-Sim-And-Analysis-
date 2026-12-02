#include "TransportScoring.h"

#include "G4LogicalVolume.hh"
#include "G4Step.hh"
#include "G4Track.hh"
#include "G4VPhysicalVolume.hh"
#include "G4VProcess.hh"

#include "SimulationConfig.h"
#include "construction.h"

namespace {
	G4String ParticleType(const G4Track& track)
	{
		const auto& name = track.GetDefinition()->GetParticleName();
		if (name == "proton") {
			return track.GetParentID() == 0 ? "incident_proton" : "secondary_proton";
		}
		return name;
	}
}

G4int TransportSummary::PrimaryCount() const
{
	return primaryExitCount + primaryStoppedCount + primaryOtherExitCount + primaryMissedShieldCount;
}

TransportScoring::TransportScoring(const SimulationConfig& config)
	: fConfig(config)
{}

void TransportScoring::Reset()
{
	fTracks.clear();
	fSummary = {};
}

TrackRecord& TransportScoring::PrimaryTrack(G4int eventId, G4int trackId)
{
	auto [entry, inserted] = fTracks.try_emplace({eventId, trackId});
	auto& record = entry->second;
	if (inserted) {
		record.particle = "proton";
		record.creatorProcess = "primary";
		record.creationVolume = "primary_vertex";
		record.creationZ = fConfig.beam.position.z();
		record.creationEnergy = fConfig.beam.energy;
	}
	return record;
}

void TransportScoring::RecordPrimaryShieldStep(G4int eventId, const G4Step& step)
{
	auto& record = PrimaryTrack(eventId, step.GetTrack()->GetTrackID());
	if (record.outcome == TrackOutcome::MissedShield) {
		record.outcome = TrackOutcome::EnteredShield;
	}
	record.primaryShieldEnergyDeposited += step.GetTotalEnergyDeposit();
}

void TransportScoring::RecordPrimaryStopped(G4int eventId, G4int trackId, G4double stoppingZ)
{
	auto& record = PrimaryTrack(eventId, trackId);
	if (record.outcome != TrackOutcome::ExitedDownstream) {
		record.outcome = TrackOutcome::StoppedInShield;
		record.stoppingZ = stoppingZ;
	}
}

void TransportScoring::RecordPrimaryOtherExit(G4int eventId, G4int trackId)
{
	auto& record = PrimaryTrack(eventId, trackId);
	if (record.outcome != TrackOutcome::ExitedDownstream) {
		record.outcome = TrackOutcome::OtherExit;
	}
}

void TransportScoring::RecordDownstreamCrossing(G4int eventId, const G4Track& track, G4double exitEnergy)
{
	const auto trackId = track.GetTrackID();
	const bool primary = track.GetParentID() == 0;
	auto& record = primary ? PrimaryTrack(eventId, trackId) : fTracks[{eventId, trackId}];
	if (record.outcome == TrackOutcome::ExitedDownstream) {
		return;
	}

	++fSummary.crossingsByType[ParticleType(track)];
	if (!primary) {
		++fSummary.secondaryCrossings;
		const auto* creator = track.GetCreatorProcess();
		const auto* origin = track.GetLogicalVolumeAtVertex();
		record.parentId = track.GetParentID();
		record.particle = track.GetDefinition()->GetParticleName();
		record.creatorProcess = creator ? creator->GetProcessName() : "primary";
		record.creationVolume = origin ? origin->GetName() : "unknown";
		record.creationZ = track.GetVertexPosition().z();
		record.creationEnergy = track.GetVertexKineticEnergy();
	}
	record.outcome = TrackOutcome::ExitedDownstream;
	record.exitEnergy = exitEnergy;
}

void TransportScoring::RecordCellDeposit(G4int eventId, const G4Track& track, G4double energy)
{
	if (fConfig.run.study != Study::Reference) {
		return;
	}

	fSummary.cellIonizingEnergyByType[ParticleType(track)] += energy;
	const auto trackId = track.GetTrackID();
	if (track.GetParentID() == 0) {
		PrimaryTrack(eventId, trackId).cellIonizingEnergy += energy;
	} else if (auto found = fTracks.find({eventId, trackId}); found != fTracks.end()) {
		found->second.cellIonizingEnergy += energy;
	}
}

void TransportScoring::FinalizePrimaryTrack(G4int eventId, const G4Track& track)
{
	auto& record = PrimaryTrack(eventId, track.GetTrackID());
	if (record.outcome == TrackOutcome::EnteredShield) {
		const auto* volume = track.GetVolume();
		if (volume != nullptr && volume->GetName() == kShieldVolumeName) {
			record.outcome = TrackOutcome::StoppedInShield;
			record.stoppingZ = track.GetPosition().z();
		} else {
			record.outcome = TrackOutcome::OtherExit;
		}
	}

	switch (record.outcome) {
	case TrackOutcome::ExitedDownstream:
		++fSummary.primaryExitCount;
		fSummary.primaryExitEnergy += record.exitEnergy;
		break;
	case TrackOutcome::StoppedInShield:
		++fSummary.primaryStoppedCount;
		break;
	case TrackOutcome::OtherExit:
		++fSummary.primaryOtherExitCount;
		break;
	case TrackOutcome::MissedShield:
		++fSummary.primaryMissedShieldCount;
		break;
	case TrackOutcome::EnteredShield:
		break;
	}
}
