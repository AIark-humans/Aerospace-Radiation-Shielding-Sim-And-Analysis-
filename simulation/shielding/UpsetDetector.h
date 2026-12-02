#ifndef UPSET_DETECTOR_H
#define UPSET_DETECTOR_H

#include "ElectronicsBoard.h"
#include "G4VSensitiveDetector.hh"

#include <array>
#include <cstddef>
#include <map>
#include <vector>

struct ElectronicsConfig;
class TransportScoring;

struct CellAddress {
	G4int device;
	G4int row;
	G4int column;
	bool operator<(const CellAddress& other) const;
};

struct IonizingDeposit {
	G4double time;
	G4ThreeVector position;
	G4double energy;
	G4int trackId;
	G4int parentId;
	G4int stepNumber;
	G4String particle;
	G4String creatorProcess;
	G4String creationVolume;
	G4String stepProcess;
};

struct UpsetCandidate {
	G4int eventId;
	CellAddress cell;
	IonizingDeposit trigger;
	G4double primaryIonizingEnergy;
	G4double secondaryIonizingEnergy;
	G4double chargeFc;
};

struct IonizingEnergy {
	G4double primary = 0.0;
	G4double secondary = 0.0;

	void AddDeposit(G4double energy, G4int parentId);
	G4double Total() const { return primary + secondary; }
};

struct UpsetCounts {
	G4int eventsWithDeposit = 0;
	G4int eventsWithCandidate = 0;
	std::size_t candidateCells = 0;
	G4double primaryIonizingEnergy = 0.0;
	G4double secondaryIonizingEnergy = 0.0;
	G4double ionizingEnergySquared = 0.0;

	void RecordEvent(const IonizingEnergy& energy, bool hadDeposit, std::size_t cellsWithCandidates);
};

class UpsetDetector : public G4VSensitiveDetector {
public:
	UpsetDetector(const ElectronicsConfig& config, TransportScoring& transport);

	void Initialize(G4HCofThisEvent*) override;
	void EndOfEvent(G4HCofThisEvent*) override;
	void ResetRun();

	G4int EventCount() const { return fEventCount; }
	const UpsetCounts& BoardCounts() const { return fBoardCounts; }
	const auto& DeviceCounts() const { return fDeviceCounts; }
	const std::vector<UpsetCandidate>& Candidates() const { return fCandidates; }

protected:
	G4bool ProcessHits(G4Step* step, G4TouchableHistory*) override;

private:
	bool ScoreCell(const CellAddress& cell, std::vector<IonizingDeposit>& deposits, G4int historyId);

	const ElectronicsConfig& fConfig;
	TransportScoring& fTransport;
	std::map<CellAddress, std::vector<IonizingDeposit>> fDeposits;
	std::array<UpsetCounts, ElectronicsBoard::kDigitalDevices.size()> fDeviceCounts{};
	std::array<IonizingEnergy, ElectronicsBoard::kDigitalDevices.size()> fEventEnergy{};
	UpsetCounts fBoardCounts;
	G4int fEventCount = 0;
	std::vector<UpsetCandidate> fCandidates;
};

#endif
