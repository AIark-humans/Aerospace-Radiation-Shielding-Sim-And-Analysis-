#ifndef PRIMARY_GENERATOR_ACTION_HH
#define PRIMARY_GENERATOR_ACTION_HH

#include "G4VUserPrimaryGeneratorAction.hh"
#include "G4ParticleGun.hh"
#include "globals.hh"

#include <atomic>

class G4Event;

class PrimaryGeneratorAction : public G4VUserPrimaryGeneratorAction
{
public:
  PrimaryGeneratorAction();
  ~PrimaryGeneratorAction() override;

  void GeneratePrimaries(G4Event* event) override;

  // Shared across all worker threads (MT-safe) so main()'s energy sweep
  // can retune the beam without rebuilding user actions.
  static void SetBeamEnergyMeV(G4double e) { fSharedEnergyMeV.store(e); }

  // Shared gun z-position (Geant4 internal length units). Must stay
  // upstream of the slab's current front face. DetectorConstruction
  // keeps this in sync automatically whenever the slab thickness
  // changes, so callers normally never touch this directly.
  static void SetGunZ(G4double z) { fSharedGunZ.store(z); }
  static G4double GetGunZ() { return fSharedGunZ.load(); }

private:
  G4ParticleGun* fParticleGun = nullptr;

  static std::atomic<G4double> fSharedEnergyMeV;
  static std::atomic<G4double> fSharedGunZ;
};

#endif
