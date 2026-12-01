#include "detector.hh"

#include "G4Event.hh"
#include "G4LogicalVolume.hh"
#include "G4RunManager.hh"
#include "G4Step.hh"
#include "G4SystemOfUnits.hh"
#include "G4VProcess.hh"
#include "SimulationConfig.hh"

#include <algorithm>
#include <iomanip>
#include <tuple>

namespace {
	G4double ChargeInFc(G4double energy)
	{
		constexpr G4double pairEnergy = 3.6 * eV;
		constexpr G4double electronChargeFc = 1.602176634e-4;
		return energy / pairEnergy * electronChargeFc;
	}
}

bool CellAddress::operator<(const CellAddress& other) const
{
	return std::tie(device, row, column) < std::tie(other.device, other.row, other.column);
}

UpsetDetector::UpsetDetector(const ElectronicsConfig& config)
	: G4VSensitiveDetector("pcbUpsets"), fConfig(config)
{}

void UpsetDetector::Initialize(G4HCofThisEvent*)
{
	fDeposits.clear();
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
	const G4double ionizingEnergy = step->GetTotalEnergyDeposit() - step->GetNonIonizingEnergyDeposit();
	if (ionizingEnergy <= 0.0) {
		return false;
	}

	const auto& touchable = step->GetPreStepPoint()->GetTouchableHandle();
	// From the cell outwards: device copy number, column replica, row replica.
	const CellAddress cell{touchable->GetCopyNumber(0), touchable->GetCopyNumber(2),
	                       touchable->GetCopyNumber(1)};
	const auto* post = step->GetPostStepPoint();
	const auto* track = step->GetTrack();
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

void UpsetDetector::EndOfEvent(G4HCofThisEvent*)
{
	const auto* event = G4RunManager::GetRunManager()->GetCurrentEvent();
	if (event->IsAborted()) {
		return;
	}
	++fEventCount;
	const auto eventId = fConfig.HistoryId(event->GetEventID());
	const bool replay = fConfig.replayEvent >= 0;
	const auto candidatesBefore = fCandidates.size();
	const auto previousPrecision = G4cout.precision();
	std::array<bool, ElectronicsBoard::kDigitalDevices.size()> deviceHadDeposit{};
	std::array<bool, ElectronicsBoard::kDigitalDevices.size()> deviceHadCandidate{};

	if (replay) {
		G4cout << std::setprecision(12) << "Replay event " << eventId << ", critical charge " << fConfig.criticalChargeFc
		       << " fC, collection window " << fConfig.collectionWindow / picosecond << " ps" << G4endl;
	}
	for (auto& [cell, deposits] : fDeposits) {
		deviceHadDeposit.at(cell.device) = true;
		// Geant4 transports one track at a time. Deposits from different tracks
		// have to be sorted by physical time before looking for a crossing.
		std::stable_sort(deposits.begin(), deposits.end(), [](const auto& left, const auto& right) {
			return left.time < right.time;
		});
		if (replay) {
			G4cout << ElectronicsBoard::kDigitalDevices.at(cell.device)
			       << " cell (row " << cell.row << ", column " << cell.column << ")" << G4endl;
		}
		bool thresholdCrossed = false;
		for (std::size_t i = 0; i < deposits.size(); ++i) {
			const auto& current = deposits[i];
			G4double primaryEnergy = 0.0;
			G4double secondaryEnergy = 0.0;
			// Sum only this cell's deposits within the window ending at this step.
			// Walking backwards keeps the window calculation easy to inspect.
			for (std::size_t j = i + 1; j > 0; --j) {
				const auto& earlier = deposits[j - 1];
				if (current.time - earlier.time > fConfig.collectionWindow) {
					break;
				}
				if (earlier.parentId == 0) {
					primaryEnergy += earlier.energy;
				} else {
					secondaryEnergy += earlier.energy;
				}
			}
			const auto charge = ChargeInFc(primaryEnergy + secondaryEnergy);
			if (replay) {
				G4cout << "  " << current.time / picosecond << " ps, " << current.particle
				       << " track " << current.trackId << " (parent " << current.parentId << ")"
				       << " step " << current.stepNumber << ", " << current.energy / keV
				       << " keV ionizing, " << charge << " fC in window, "
				       << current.creatorProcess << " in " << current.creationVolume
				       << ", step ended by " << current.stepProcess << ", position "
				       << current.position / um << " um" << G4endl;
			}
			if (!thresholdCrossed && charge >= fConfig.criticalChargeFc) {
				thresholdCrossed = true;
				fCandidates.push_back({eventId, cell, current, primaryEnergy, secondaryEnergy, charge});
				++fDeviceCounts[cell.device].candidateCells;
				deviceHadCandidate[cell.device] = true;
				if (replay) {
					G4cout << "  SEU candidate: first threshold crossing in this cell" << G4endl;
				} else {
					break;
				}
			}
		}
	}

	for (std::size_t device = 0; device < fDeviceCounts.size(); ++device) {
		fDeviceCounts[device].eventsWithDeposit += deviceHadDeposit[device];
		fDeviceCounts[device].eventsWithCandidate += deviceHadCandidate[device];
	}
	const auto newCandidates = fCandidates.size() - candidatesBefore;
	fBoardCounts.eventsWithDeposit += !fDeposits.empty();
	fBoardCounts.eventsWithCandidate += newCandidates > 0;
	fBoardCounts.candidateCells += newCandidates;
	if (replay) {
		G4cout << "Event " << eventId << ": " << fDeposits.size() << " cells with deposition, "
		       << newCandidates << " SEU candidates" << G4endl;
		G4cout.precision(previousPrecision);
	}
}
