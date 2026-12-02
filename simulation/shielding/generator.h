#ifndef GENERATOR_H
#define GENERATOR_H

#include "G4ParticleGun.hh"
#include "G4String.hh"
#include "G4ThreeVector.hh"
#include "G4Types.hh"
#include "G4VUserPrimaryGeneratorAction.hh"

#include "SimulationConfig.h"

class PrimaryGenerator : public G4VUserPrimaryGeneratorAction {
public:
	explicit PrimaryGenerator(const SimulationConfig& config);

	void GeneratePrimaries(G4Event*) override;

private:
	G4ThreeVector SampleBeamPosition() const;
	void ConfigureParticleGun();

	const SimulationConfig& fConfig;
	G4ParticleGun fGun;
};

#endif
