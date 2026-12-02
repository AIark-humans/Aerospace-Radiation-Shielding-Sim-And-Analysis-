#ifndef SIMULATION_CONFIG_H
#define SIMULATION_CONFIG_H

#include "G4String.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"
#include "G4Types.hh"

#include <optional>

inline constexpr G4double kWorldHalfLength = 0.5 * m;
inline constexpr G4double kArealDensityUnit = g / cm2;

enum class Study { Sweep, Reference, Additives, Stopping, Electronics };

const char* StudyName(Study study);

struct ShieldLayer {
	G4String material;
	G4double thickness = 0.0;
};

struct ShieldConfig {
	bool layered = false;
	G4String material = "HDPE";
	G4double thickness = 1.0 * cm;
	ShieldLayer upstream;
	ShieldLayer downstream;
	G4double width = 90 * mm;
	G4double height = 65 * mm;
	G4double distanceToDetector = 2 * mm;
};

struct BeamConfig {
	G4String particleType = "proton";
	G4double energy = 100.0 * MeV;
	G4ThreeVector position = G4ThreeVector(0.0, 0.0, -20.0 * cm);
	G4ThreeVector direction = G4ThreeVector(0.0, 0.0, 1.0);
	G4double radius = 0.0;
	bool sampleShieldFace = true;
};

struct ElectronicsConfig {
	G4String beamTarget = "board";
	G4double criticalChargeFc = 0.20;
	G4double collectionWindow = 0.1 * ns;
	G4int replayEvent = -1;
	G4String replayScenario;

	bool Replaying() const { return replayEvent >= 0; }
	G4int HistoryId(G4int eventId) const { return Replaying() ? replayEvent : eventId; }
};

struct RunConfig {
	G4int numberOfEvents = 10000;
	G4String outputCsvFilename;
	long randomSeed = 12345;
	Study study = Study::Sweep;
	G4String sweepMaterial;
	std::optional<G4double> selectedEnergy;
	std::optional<G4double> sweepArealDensity;
	G4String additiveConfiguration = "all";
	G4String additiveConfigurationId;
	std::optional<G4double> additiveMassFraction;
	G4double stoppingMinArealDensity = 0.1;
	G4double stoppingMaxArealDensity = 3.5;
	bool interactive = false;
	G4String visualizationMacro;
};

struct SimulationConfig {
	ShieldConfig shield;
	BeamConfig beam;
	ElectronicsConfig electronics;
	RunConfig run;
};

#endif
