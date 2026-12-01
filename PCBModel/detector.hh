#ifndef UPSET_DETECTOR_H
#define UPSET_DETECTOR_H

#include "ElectronicsBoard.hh"
#include "G4VSensitiveDetector.hh"

#include <array>
#include <cstddef>
#include <map>
#include <vector>

struct ElectronicsConfig;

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

struct UpsetCounts {
	G4int eventsWithDeposit = 0;
	G4int eventsWithCandidate = 0;
	std::size_t candidateCells = 0;
};

class UpsetDetector : public G4VSensitiveDetector {
public:
	explicit UpsetDetector(const ElectronicsConfig& config);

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
	const ElectronicsConfig& fConfig;
	std::map<CellAddress, std::vector<IonizingDeposit>> fDeposits;
	std::array<UpsetCounts, ElectronicsBoard::kDigitalDevices.size()> fDeviceCounts{};
	UpsetCounts fBoardCounts;
	G4int fEventCount = 0;
	std::vector<UpsetCandidate> fCandidates;
};

#endif
