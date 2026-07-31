#include "TissueSensitiveDetector.h"

#include "G4Event.hh"
#include "G4RunManager.hh"
#include "G4Step.hh"
#include "G4TouchableHandle.hh"

#include "RunAction.h"

TissueSensitiveDetector::TissueSensitiveDetector(const G4String& name)
	: G4VSensitiveDetector(name)
{}

void TissueSensitiveDetector::RegisterVolume(const G4String& volumeName, G4double mass)
{
	fMassByVolume[volumeName] = mass;
}

void TissueSensitiveDetector::Initialize(G4HCofThisEvent*)
{
	fEventEnergyByVolume.clear();
	fEventEnergyByParticleType.clear();
	fEventWeightedEquivalentEnergyDeposited = 0.0;

	auto* runAction = RunAction::Instance();
	if (runAction == nullptr) {
		return;
	}

	for (const auto& entry : fMassByVolume) {
		runAction->SetVolumeMass(entry.first, entry.second);
	}
}

G4bool TissueSensitiveDetector::ProcessHits(G4Step* step, G4TouchableHistory*)
{
	const G4double energyDeposited = step->GetTotalEnergyDeposit();
	const G4double energy = step->GetPreStepPoint()->GetKineticEnergy();
	if (energyDeposited <= 0.0) {
		return false;
	}

	const auto* logicalVolume = step->GetPreStepPoint()->GetTouchableHandle()->GetVolume()->GetLogicalVolume();
	const G4String& volumeName = logicalVolume->GetName();

	if (fMassByVolume.find(volumeName) == fMassByVolume.end()) {
		return false;
	}

	fEventEnergyByVolume[volumeName] += energyDeposited;
	if (volumeName == "organ") {
		const G4String particleType = step->GetTrack()->GetDefinition()->GetParticleName();
		fEventEnergyByParticleType[particleType] += energyDeposited;
		// Evaluate w_R at this interaction's own kinetic energy (important for
		// neutrons, whose w_R is energy-dependent) rather than deferring to an
		// event-level average, since neutron interactions are rare enough that
		// averaging across them would blur out real energy variation.
		const G4double weightingFactor = RunAction::RadiationWeightingFactor(particleType, energy);
		fEventWeightedEquivalentEnergyDeposited += energyDeposited * weightingFactor;
	}
	return true;
}

void TissueSensitiveDetector::EndOfEvent(G4HCofThisEvent*)
{
	auto* runAction = RunAction::Instance();
	const auto* currentEvent = G4RunManager::GetRunManager()->GetCurrentEvent();
	if (runAction == nullptr || currentEvent == nullptr) {
		return;
	}

	const G4int eventID = currentEvent->GetEventID();
	for (const auto& entry : fEventEnergyByVolume) {
		const auto& volumeName = entry.first;
		const G4double mass = fMassByVolume[volumeName];
		runAction->RecordDose(eventID, volumeName, entry.second, mass);
	}

	const auto organMass = fMassByVolume.find("organ");
	if (organMass != fMassByVolume.end()) {
		for (const auto& entry : fEventEnergyByParticleType) {
			runAction->RecordOrganParticleDose(eventID, entry.first, entry.second, organMass->second);
		}
		runAction->AddEquivalentDoseContribution(fEventWeightedEquivalentEnergyDeposited, organMass->second);
	}
}
