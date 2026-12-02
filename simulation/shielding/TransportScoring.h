#pragma once

#include "G4String.hh"
#include "G4Types.hh"

#include <map>
#include <utility>

class G4Step;
class G4Track;
struct SimulationConfig;

enum class TrackOutcome { MissedShield, EnteredShield, ExitedDownstream, StoppedInShield, OtherExit };

struct TrackRecord {
	G4int parentId = 0;
	G4String particle;
	G4String creatorProcess;
	G4String creationVolume;
	TrackOutcome outcome = TrackOutcome::MissedShield;
	G4double creationZ = 0.0;
	G4double creationEnergy = 0.0;
	G4double exitEnergy = 0.0;
	G4double cellIonizingEnergy = 0.0;
	G4double primaryShieldEnergyDeposited = 0.0;
	G4double stoppingZ = 0.0;
};

struct TransportSummary {
	G4int primaryExitCount = 0;
	G4int primaryStoppedCount = 0;
	G4int primaryOtherExitCount = 0;
	G4int primaryMissedShieldCount = 0;
	G4double primaryExitEnergy = 0.0;
	G4int secondaryCrossings = 0;
	std::map<G4String, G4int> crossingsByType;
	std::map<G4String, G4double> cellIonizingEnergyByType;

	G4int PrimaryCount() const;
};

class TransportScoring {
public:
	explicit TransportScoring(const SimulationConfig& config);

	void Reset();
	void RecordPrimaryShieldStep(G4int eventId, const G4Step& step);
	void RecordPrimaryStopped(G4int eventId, G4int trackId, G4double stoppingZ);
	void RecordPrimaryOtherExit(G4int eventId, G4int trackId);
	void RecordDownstreamCrossing(G4int eventId, const G4Track& track, G4double exitEnergy);
	void RecordCellDeposit(G4int eventId, const G4Track& track, G4double energy);
	void FinalizePrimaryTrack(G4int eventId, const G4Track& track);

	const TransportSummary& Summary() const { return fSummary; }
	const auto& Tracks() const { return fTracks; }

private:
	TrackRecord& PrimaryTrack(G4int eventId, G4int trackId);

	const SimulationConfig& fConfig;
	TransportSummary fSummary;
	// Geant4 repeats track IDs in each event.
	std::map<std::pair<G4int, G4int>, TrackRecord> fTracks;
};
