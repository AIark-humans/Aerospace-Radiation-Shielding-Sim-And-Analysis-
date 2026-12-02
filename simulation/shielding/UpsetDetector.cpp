#include "UpsetDetector.h"

#include "G4Event.hh"
#include "G4LogicalVolume.hh"
#include "G4RunManager.hh"
#include "G4Step.hh"
#include "G4SystemOfUnits.hh"
#include "G4VProcess.hh"

#include "SimulationConfig.h"
#include "TransportScoring.h"

#include <algorithm>
#include <iomanip>
#include <tuple>

namespace {
	G4double ChargeInFc(G4double energy)
	{
		// Assume full collection of the charge generated in silicon.
		constexpr G4double pairEnergy = 3.6 * eV;
		constexpr G4double electronChargeFc = 1.602176634e-4;
		return energy / pairEnergy * electronChargeFc;
	}

	IonizingEnergy EnergyInCollectionWindow(const std::vector<IonizingDeposit>& deposits,
	                                        std::size_t currentStep, G4double collectionWindow)
	{
		IonizingEnergy energy;
		const auto endTime = deposits[currentStep].time;
		for (std::size_t step = currentStep + 1; step > 0; --step) {
			const auto& deposit = deposits[step - 1];
			if (endTime - deposit.time > collectionWindow) {
				break;
			}
			energy.AddDeposit(deposit.energy, deposit.parentId);
		}
		return energy;
	}

	void PrintReplayStep(const IonizingDeposit& deposit, G4double charge)
	{
		G4cout << "  " << deposit.time / picosecond << " ps, " << deposit.particle
		       << " track " << deposit.trackId << " (parent " << deposit.parentId << ")"
		       << " step " << deposit.stepNumber << ", " << deposit.energy / keV
		       << " keV ionizing, " << charge << " fC in window, " << deposit.creatorProcess
		       << " in " << deposit.creationVolume << ", step ended by " << deposit.stepProcess
		       << ", position " << deposit.position / um << " um" << G4endl;
	}
}

bool CellAddress::operator<(const CellAddress& other) const
{
	return std::tie(device, row, column) < std::tie(other.device, other.row, other.column);
}

void IonizingEnergy::AddDeposit(G4double energy, G4int parentId)
{
	if (parentId == 0) {
		primary += energy;
	} else {
		secondary += energy;
	}
}

void UpsetCounts::RecordEvent(const IonizingEnergy& energy, bool hadDeposit, std::size_t cellsWithCandidates)
{
	eventsWithDeposit += hadDeposit;
	eventsWithCandidate += cellsWithCandidates > 0;
	candidateCells += cellsWithCandidates;
	primaryIonizingEnergy += energy.primary;
	secondaryIonizingEnergy += energy.secondary;
	const auto total = energy.Total();
	ionizingEnergySquared += total * total;
}

UpsetDetector::UpsetDetector(const ElectronicsConfig& config, TransportScoring& transport)
	: G4VSensitiveDetector("pcbUpsets"), fConfig(config), fTransport(transport)
{}

void UpsetDetector::Initialize(G4HCofThisEvent*)
{
	fDeposits.clear();
	fEventEnergy = {};
}

void UpsetDetector::ResetRun()
{
	fEventCount = 0;
	fBoardCounts = {};
	fDeviceCounts = {};
	fCandidates.clear();
}

G4bool UpsetDetector::ProcessHits(G4Step* step, G4TouchableHistory*)
{
	const auto ionizingEnergy = step->GetTotalEnergyDeposit() - step->GetNonIonizingEnergyDeposit();
	if (ionizingEnergy <= 0.0) {
		return false;
	}

	const auto& touchable = step->GetPreStepPoint()->GetTouchableHandle();
	// From the cell outwards: device copy number, column replica, row replica.
	const CellAddress cell{touchable->GetCopyNumber(0), touchable->GetCopyNumber(2),
	                       touchable->GetCopyNumber(1)};
	const auto* post = step->GetPostStepPoint();
	const auto* track = step->GetTrack();
	const auto* event = G4RunManager::GetRunManager()->GetCurrentEvent();
	fEventEnergy.at(cell.device).AddDeposit(ionizingEnergy, track->GetParentID());
	fTransport.RecordCellDeposit(event->GetEventID(), *track, ionizingEnergy);

	const auto* creator = track->GetCreatorProcess();
	const auto* origin = track->GetLogicalVolumeAtVertex();
	const auto* process = post->GetProcessDefinedStep();
	fDeposits[cell].push_back({
		post->GetGlobalTime(), post->GetPosition(), ionizingEnergy,
		track->GetTrackID(), track->GetParentID(), track->GetCurrentStepNumber(),
		track->GetDefinition()->GetParticleName(), creator ? creator->GetProcessName() : "primary",
		origin ? origin->GetName() : "unknown", process ? process->GetProcessName() : "unknown",
	});
	return true;
}

bool UpsetDetector::ScoreCell(const CellAddress& cell, std::vector<IonizingDeposit>& deposits, G4int historyId)
{
	// Geant4 processes one track at a time. Sort deposits from all tracks by when they landed.
	std::stable_sort(deposits.begin(), deposits.end(), [](const auto& left, const auto& right) {
		return left.time < right.time;
	});
	const bool replay = fConfig.Replaying();
	if (replay) {
		G4cout << ElectronicsBoard::kDigitalDevices.at(cell.device)
		       << " cell (row " << cell.row << ", column " << cell.column << ")" << G4endl;
	}

	bool hasCandidate = false;
	for (std::size_t step = 0; step < deposits.size(); ++step) {
		const auto& deposit = deposits[step];
		const auto energy = EnergyInCollectionWindow(deposits, step, fConfig.collectionWindow);
		const auto charge = ChargeInFc(energy.Total());
		if (replay) {
			PrintReplayStep(deposit, charge);
		}
		if (!hasCandidate && charge >= fConfig.criticalChargeFc) {
			fCandidates.push_back({historyId, cell, deposit, energy.primary, energy.secondary, charge});
			hasCandidate = true;
			if (!replay) {
				return true;
			}
			G4cout << "  SEU candidate: first threshold crossing in this cell" << G4endl;
		}
	}
	return hasCandidate;
}

void UpsetDetector::EndOfEvent(G4HCofThisEvent*)
{
	const auto* event = G4RunManager::GetRunManager()->GetCurrentEvent();
	if (event->IsAborted()) {
		return;
	}
	++fEventCount;
	const auto historyId = fConfig.HistoryId(event->GetEventID());
	const bool replay = fConfig.Replaying();
	const auto previousPrecision = G4cout.precision();
	if (replay) {
		G4cout << std::setprecision(12) << "Replay event " << historyId << ", critical charge " << fConfig.criticalChargeFc
		       << " fC, collection window " << fConfig.collectionWindow / picosecond << " ps" << G4endl;
	}

	std::array<bool, ElectronicsBoard::kDigitalDevices.size()> deviceHadDeposit{};
	std::array<std::size_t, ElectronicsBoard::kDigitalDevices.size()> cellsWithCandidates{};
	for (auto& [cell, deposits] : fDeposits) {
		deviceHadDeposit.at(cell.device) = true;
		if (ScoreCell(cell, deposits, historyId)) {
			++cellsWithCandidates[cell.device];
		}
	}

	IonizingEnergy boardEnergy;
	std::size_t boardCandidates = 0;
	for (std::size_t device = 0; device < fDeviceCounts.size(); ++device) {
		const auto& energy = fEventEnergy[device];
		fDeviceCounts[device].RecordEvent(energy, deviceHadDeposit[device], cellsWithCandidates[device]);
		boardEnergy.primary += energy.primary;
		boardEnergy.secondary += energy.secondary;
		boardCandidates += cellsWithCandidates[device];
	}
	fBoardCounts.RecordEvent(boardEnergy, !fDeposits.empty(), boardCandidates);

	if (replay) {
		G4cout << "Event " << historyId << ": " << fDeposits.size() << " cells with deposition, "
		       << boardCandidates << " SEU candidates" << G4endl;
		G4cout.precision(previousPrecision);
	}
}
