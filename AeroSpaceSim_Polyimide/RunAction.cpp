#include "RunAction.h"

#include "G4Run.hh"
#include "G4SystemOfUnits.hh"

#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <utility>
#include <cmath>

RunAction* RunAction::fInstance = nullptr;

namespace {
	G4double SumMapValues(const std::map<G4String, G4double>& values)
	{
		G4double total = 0.0;
		for (const auto& entry : values) {
			total += entry.second;
		}
		return total;
	}
}

RunAction::RunAction(std::shared_ptr<SimulationConfig> config)
	: fConfig(std::move(config))
{
	fInstance = this;
}

RunAction* RunAction::Instance()
{
	return fInstance;
}

void RunAction::BeginOfRunAction(const G4Run*)
{
	fRecords.clear();
	fEnergyByVolume.clear();
	fDoseByVolume.clear();
	fMassByVolume.clear();
	fEnergyByParticleType.clear();
	fDoseByParticleType.clear();
	organEnergyDepositedSquared = 0.0;
	equivalentDoseSquared = 0.0;
	equivalent_dose = 0.0;
}

void RunAction::SetOutputCsvFilename(const G4String& filename)
{
	fConfig->run.outputCsvFilename = filename;
}

void RunAction::SetVolumeMass(const G4String& volumeName, G4double mass)
{
	if (mass > 0.0) {
		fMassByVolume[volumeName] = mass;
	}
}

void RunAction::RecordDose(G4int eventID, const G4String& volumeName, G4double energyDeposited, G4double mass)
{
	if (energyDeposited <= 0.0 || mass <= 0.0) {
		return;
	}

	const G4double dose = energyDeposited / mass;

	fRecords.push_back({eventID, volumeName, energyDeposited, mass, dose});
	fEnergyByVolume[volumeName] += energyDeposited;
	if (volumeName == "organ") {
		organEnergyDepositedSquared += energyDeposited * energyDeposited;
	}
	fDoseByVolume[volumeName] += dose;
	fMassByVolume[volumeName] = mass;

	
}

void RunAction::RecordOrganParticleDose(G4int, const G4String& particleType, G4double energyDeposited, G4double mass)
{
	if (energyDeposited <= 0.0 || mass <= 0.0 || particleType.empty()) {
		return;
	}

	const G4double dose = energyDeposited / mass;
	fEnergyByParticleType[particleType] += energyDeposited;
	fDoseByParticleType[particleType] += dose;
}

G4double RunAction::RadiationWeightingFactor(const G4String& particleType, G4double energy)
{
	G4double radiationWeightingFactor = 1.0; // Default for photons and electrons
	if (particleType == "proton") {
		radiationWeightingFactor = 2.0; // For protons
	} else if (particleType == "neutron") {
		const G4double energyMeV = energy / MeV; // ICRP-103 fit is defined in terms of energy expressed in MeV
		if (energyMeV < 1.0) {
			radiationWeightingFactor = 2.5 + 18.2 * std::exp(-std::pow(std::log(energyMeV), 2) / 6.0); // For neutrons with energy < 1 MeV
		} else if (energyMeV <= 50.0) {
			radiationWeightingFactor = 5.0 + 17.0 * std::exp(-std::pow(std::log(2 * energyMeV), 2) / 6.0); // For neutrons with energy between 1 MeV and 50 MeV
		} else {
			radiationWeightingFactor = 5.0 + 3.25 * std::exp(-std::pow(std::log(0.04 * energyMeV), 2) / 6.0); // For neutrons with energy > 50 MeV
		}
	}

	return radiationWeightingFactor;
}

void RunAction::AddEquivalentDoseContribution(G4double weightedEnergyDeposited, G4double mass)
{
	// weightedEnergyDeposited is expected to already be sum_i(energyDeposited_i * w_R(energy_i)),
	// accumulated per-interaction by the caller (e.g. one term per step), so the
	// energy-dependent w_R for neutrons is evaluated at each interaction's own
	// energy rather than at some averaged event/organ energy.
	if (weightedEnergyDeposited <= 0.0 || mass <= 0.0) {
		return;
	}

	const G4double eventDose = weightedEnergyDeposited / mass;
	equivalent_dose += eventDose;
	equivalentDoseSquared += eventDose * eventDose;
}

void RunAction::EndOfRunAction(const G4Run*)
{
}

RunSummary RunAction::GetRunSummary() const
{
	RunSummary summary;

	const auto skinEnergy = fEnergyByVolume.find("skin");
	if (skinEnergy != fEnergyByVolume.end()) {
		summary.skinEnergyDeposited = skinEnergy->second;
	}

	const auto organEnergy = fEnergyByVolume.find("organ");
	if (organEnergy != fEnergyByVolume.end()) {
		summary.organEnergyDeposited = organEnergy->second;
	}

	const G4double organParticleEnergy = SumMapValues(fEnergyByParticleType);
	if (organParticleEnergy > 0.0) {
		summary.organEnergyDeposited = organParticleEnergy;
	}

	const auto skinMass = fMassByVolume.find("skin");
	if (skinMass != fMassByVolume.end()) {
		summary.skinMass = skinMass->second;
	}

	const auto organMass = fMassByVolume.find("organ");
	if (organMass != fMassByVolume.end()) {
		summary.organMass = organMass->second;
	}

	summary.organEnergyDepositedSquared = organEnergyDepositedSquared;
	summary.equivalentDose = equivalent_dose;
	summary.equivalentDoseSquared = equivalentDoseSquared;

	for (const auto& record : fRecords) {
		if (record.volumeName == "skin") {
			++summary.scoredSkinEvents;
		} else if (record.volumeName == "organ") {
			++summary.scoredOrganEvents;
		}
	}

	summary.detectorEnergyDeposited = summary.skinEnergyDeposited + summary.organEnergyDeposited;
	summary.detectorMass = summary.skinMass + summary.organMass;

	if (summary.skinMass > 0.0) {
		summary.skinDose = summary.skinEnergyDeposited / summary.skinMass;
	}
	if (summary.organMass > 0.0) {
		summary.organDose = summary.organEnergyDeposited / summary.organMass;
	}
	if (summary.detectorMass > 0.0) {
		summary.detectorDose = summary.detectorEnergyDeposited / summary.detectorMass;
	}

	const auto protonDose = fDoseByParticleType.find("proton");
	if (protonDose != fDoseByParticleType.end()) {
		summary.protonDoseOrgan = protonDose->second;
	}

	const auto neutronDose = fDoseByParticleType.find("neutron");
	if (neutronDose != fDoseByParticleType.end()) {
		summary.neutronDoseOrgan = neutronDose->second;
	}

	const auto gammaDose = fDoseByParticleType.find("gamma");
	if (gammaDose != fDoseByParticleType.end()) {
		summary.gammaDoseOrgan = gammaDose->second;
	}

	return summary;
}
