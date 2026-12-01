#ifndef RUN_ACTION_H
#define RUN_ACTION_H

#include "G4String.hh"
#include "G4Types.hh"
#include "G4UserRunAction.hh"

#include "SimulationConfig.h"

#include <map>
#include <memory>
#include <vector>

struct DoseRecord {
	G4int eventID;
	G4String volumeName;
	G4double energyDeposited;
	G4double mass;
	G4double dose;
};

struct RunSummary {
	G4double skinEnergyDeposited = 0.0;
	G4double organEnergyDeposited = 0.0;
	G4double organEnergyDepositedSquared = 0.0;
	G4double detectorEnergyDeposited = 0.0;
	G4double skinDose = 0.0;
	G4double organDose = 0.0;
	G4double detectorDose = 0.0;
	G4double skinMass = 0.0;
	G4double organMass = 0.0;
	G4double detectorMass = 0.0;
	G4int scoredSkinEvents = 0;
	G4int scoredOrganEvents = 0;
	G4double protonDoseOrgan = 0.0;
	G4double neutronDoseOrgan = 0.0;
	G4double gammaDoseOrgan = 0.0;
	G4double equivalentDose = 0.0;
	G4double equivalentDoseSquared = 0.0;
};

class RunAction : public G4UserRunAction {
public:
	explicit RunAction(std::shared_ptr<SimulationConfig> config);
	~RunAction() override = default;

	void BeginOfRunAction(const G4Run*) override;
	void EndOfRunAction(const G4Run*) override;

	void SetOutputCsvFilename(const G4String& filename);
	void SetVolumeMass(const G4String& volumeName, G4double mass);
	void RecordDose(G4int eventID, const G4String& volumeName, G4double energyDeposited, G4double mass);
	void RecordOrganParticleDose(G4int eventID, const G4String& particleType, G4double energyDeposited, G4double mass);
	void AddEquivalentDoseContribution(G4double weightedEnergyDeposited, G4double mass);
	RunSummary GetRunSummary() const;

	// Radiation weighting factor w_R for a single interaction, per ICRP-103.
	// Exposed as static/stateless so callers (e.g. the sensitive detector) can
	// apply it per-step, using that step's own particle energy, rather than an
	// event-averaged energy.
	static G4double RadiationWeightingFactor(const G4String& particleType, G4double energy);

	static RunAction* Instance();

private:
	std::shared_ptr<SimulationConfig> fConfig;
	std::vector<DoseRecord> fRecords;
	std::map<G4String, G4double> fEnergyByVolume;
	std::map<G4String, G4double> fDoseByVolume;
	std::map<G4String, G4double> fMassByVolume;
	std::map<G4String, G4double> fEnergyByParticleType;
	std::map<G4String, G4double> fDoseByParticleType;
	G4double organEnergyDepositedSquared = 0.0;
	G4double equivalent_dose = 0.0;
	G4double equivalentDoseSquared = 0.0;
	static RunAction* fInstance;
};

#endif
