#include "DetectorConstruction.hh"
#include "PrimaryGeneratorAction.hh"

#include "G4Box.hh"
#include "G4LogicalVolume.hh"
#include "G4PVPlacement.hh"
#include "G4NistManager.hh"
#include "G4Material.hh"
#include "G4RunManager.hh"
#include "G4VisAttributes.hh"
#include "G4Colour.hh"
#include "G4ThreeVector.hh"
#include "G4SystemOfUnits.hh"
#include "G4Exception.hh"

namespace {
// World is sized generously and independent of the slab thickness so that
// BOTH adaptive searches used by main.cc -- the thin-target search for
// stopping power, and the much larger thick-target search for CSDA range
// -- can never push the slab boundary outside the world. 500 MeV protons
// in a low-density polymer can require well over a meter of material to
// fully stop, hence the generous 4 m half-length here. If you push the
// range search's thickness cap above ~7.5 m total, enlarge this too.
constexpr G4double kWorldHalfZ = 4.0 * m;

// How far upstream of the slab's current front face the gun sits.
constexpr G4double kGunMarginZ = 5.0 * cm;
} // namespace

DetectorConstruction::DetectorConstruction()
  : fThickness(1.0 * mm), fTransverseSize(1.0 * m)
{}

G4double DetectorConstruction::GetSlabDensity() const
{
  return fSlabMaterial ? fSlabMaterial->GetDensity() / (g / cm3) : 0.0;
}

G4VPhysicalVolume* DetectorConstruction::Construct()
{
  G4NistManager* nist = G4NistManager::Instance();

  fWorldMaterial = nist->FindOrBuildMaterial("G4_Galactic");
  if (fSlabMaterial == nullptr) {
    fSlabMaterial = nist->FindOrBuildMaterial("G4_POLYETHYLENE");
  }

  const G4double worldZ = 2.0 * kWorldHalfZ;
  const G4double worldXY = fTransverseSize * 1.1;

  auto* solidWorld = new G4Box("World", worldXY / 2, worldXY / 2, worldZ / 2);
  fLogicWorld = new G4LogicalVolume(solidWorld, fWorldMaterial, "World");
  auto* physWorld = new G4PVPlacement(nullptr, G4ThreeVector(), fLogicWorld,
                                       "World", nullptr, false, 0, true);

  fSolidSlab = new G4Box("Slab", fTransverseSize / 2, fTransverseSize / 2,
                          fThickness / 2);
  fLogicSlab = new G4LogicalVolume(fSolidSlab, fSlabMaterial, "Slab");
  fPhysSlab = new G4PVPlacement(nullptr, G4ThreeVector(0, 0, 0), fLogicSlab,
                                 "Slab", fLogicWorld, false, 0, true);

  // Cosmetic only (harmless if run without visualization).
  auto* worldVis = new G4VisAttributes(G4Colour(1, 1, 1));
  worldVis->SetVisibility(false);
  fLogicWorld->SetVisAttributes(worldVis);

  auto* slabVis = new G4VisAttributes(G4Colour(0.1, 0.6, 0.9, 0.4));
  slabVis->SetForceSolid(true);
  fLogicSlab->SetVisAttributes(slabVis);

  RepositionGun();

  return physWorld;
}

void DetectorConstruction::SetThickness(G4double thickness)
{
  fThickness = thickness;

  if (fSolidSlab != nullptr) {
    fSolidSlab->SetZHalfLength(fThickness / 2);
    G4RunManager::GetRunManager()->GeometryHasBeenModified();
  }

  RepositionGun();
}

void DetectorConstruction::SetMaterialByName(const G4String& nistName)
{
  G4Material* mat = G4NistManager::Instance()->FindOrBuildMaterial(nistName);
  if (mat == nullptr) {
    G4Exception("DetectorConstruction::SetMaterialByName", "MatNotFound",
                FatalException, ("Unknown NIST material: " + nistName).c_str());
    return;
  }
  fSlabMaterial = mat;

  if (fLogicSlab != nullptr) {
    fLogicSlab->SetMaterial(mat);
    G4RunManager::GetRunManager()->GeometryHasBeenModified();
  }
}

void DetectorConstruction::RepositionGun()
{
  // Keep the beam origin comfortably upstream of the slab's front face
  // no matter how thick the slab currently is. A fixed gun position (as
  // in the original single-purpose stopping-power app) is fine while the
  // slab stays a few cm thick, but breaks as soon as the adaptive search
  // grows it to the tens or hundreds of cm needed for a CSDA range
  // measurement -- the gun would end up buried inside the slab.
  const G4double gunZ = -(fThickness / 2.0) - kGunMarginZ;
  PrimaryGeneratorAction::SetGunZ(gunZ);
}
