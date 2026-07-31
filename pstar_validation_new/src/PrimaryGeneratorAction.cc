#include "PrimaryGeneratorAction.hh"

#include "G4ParticleTable.hh"
#include "G4ParticleDefinition.hh"
#include "G4Event.hh"
#include "G4SystemOfUnits.hh"
#include "G4ThreeVector.hh"

std::atomic<G4double> PrimaryGeneratorAction::fSharedEnergyMeV{100.0};

// Default: 50 cm upstream of the world origin. Only relevant before the
// first DetectorConstruction::SetThickness() call -- every subsequent
// call repositions the gun just upstream of the slab's current front
// face, which is what keeps this valid once the adaptive search grows
// the slab well beyond a few cm while hunting for a CSDA-range-sized
// thickness.
std::atomic<G4double> PrimaryGeneratorAction::fSharedGunZ{-50.0 * cm};

PrimaryGeneratorAction::PrimaryGeneratorAction()
  : G4VUserPrimaryGeneratorAction()
{
  fParticleGun = new G4ParticleGun(1);

  G4ParticleDefinition* proton =
      G4ParticleTable::GetParticleTable()->FindParticle("proton");
  fParticleGun->SetParticleDefinition(proton);
  fParticleGun->SetParticleMomentumDirection(G4ThreeVector(0.0, 0.0, 1.0));
  fParticleGun->SetParticlePosition(G4ThreeVector(0.0, 0.0, fSharedGunZ.load()));
}

PrimaryGeneratorAction::~PrimaryGeneratorAction()
{
  delete fParticleGun;
}

void PrimaryGeneratorAction::GeneratePrimaries(G4Event* event)
{
  fParticleGun->SetParticleEnergy(fSharedEnergyMeV.load() * MeV);
  fParticleGun->SetParticlePosition(G4ThreeVector(0.0, 0.0, fSharedGunZ.load()));
  fParticleGun->GeneratePrimaryVertex(event);
}
