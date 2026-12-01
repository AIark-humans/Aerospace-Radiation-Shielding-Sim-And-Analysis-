#ifndef MATERIAL_TEST_GENERATOR_HH
#define MATERIAL_TEST_GENERATOR_HH

#include "G4ThreeVector.hh"
#include "G4VUserPrimaryGeneratorAction.hh"

#include <memory>

class G4ParticleGun;
struct SimulationConfig;

class PrimaryGenerator : public G4VUserPrimaryGeneratorAction {
public:
    explicit PrimaryGenerator(const SimulationConfig& config);
    ~PrimaryGenerator() override;

    void GeneratePrimaries(G4Event* event) override;

private:
    G4ThreeVector SampleBeamPosition() const;

    const SimulationConfig& fConfig;
    std::unique_ptr<G4ParticleGun> fParticleGun;
};

#endif
