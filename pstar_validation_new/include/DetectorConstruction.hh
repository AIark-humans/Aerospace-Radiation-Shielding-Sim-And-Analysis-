#ifndef DETECTOR_CONSTRUCTION_HH
#define DETECTOR_CONSTRUCTION_HH

#include "G4VUserDetectorConstruction.hh"
#include "globals.hh"

class G4Box;
class G4LogicalVolume;
class G4VPhysicalVolume;
class G4Material;

class DetectorConstruction : public G4VUserDetectorConstruction
{
public:
  DetectorConstruction();
  ~DetectorConstruction() override = default;

  G4VPhysicalVolume* Construct() override;

  void SetThickness(G4double thickness);
  G4double GetThickness() const { return fThickness; }

  // Switches the slab material by NIST database name (e.g.
  // "G4_POLYETHYLENE", "G4_KAPTON") and flags the geometry as modified.
  void SetMaterialByName(const G4String& nistName);
  G4double GetSlabDensity() const; // g/cm^3

private:
  void RepositionGun();

  G4double fThickness;
  G4double fTransverseSize;

  G4Material* fWorldMaterial = nullptr;
  G4Material* fSlabMaterial = nullptr;

  G4LogicalVolume* fLogicWorld = nullptr;
  G4Box* fSolidSlab = nullptr;
  G4LogicalVolume* fLogicSlab = nullptr;
  G4VPhysicalVolume* fPhysSlab = nullptr;
};

#endif
