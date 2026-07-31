#ifndef CONSTRUCTION_H
#define CONSTRUCTION_H

#include "G4LogicalVolume.hh"
#include "G4String.hh"
#include "G4ThreeVector.hh"
#include "G4Types.hh"
#include "G4VPhysicalVolume.hh"
#include "G4VUserDetectorConstruction.hh"

#include "SimulationConfig.h"

#include <memory>

class G4Material;

class DetectorConstruction : public G4VUserDetectorConstruction {
public:
	explicit DetectorConstruction(std::shared_ptr<SimulationConfig> config);
	~DetectorConstruction() override = default;

	G4VPhysicalVolume* Construct() override;
	void ConstructSDandField() override;

	void SetShieldMaterial(const G4String& material);
	void SetShieldThickness(G4double thickness);
	void SetShieldMaterialAndThickness(const G4String& material, G4double thickness);
	void SetShieldWidth(G4double width);
	void SetShieldHeight(G4double height);
	void SetShieldDistanceToDetector(G4double distance);

	void SetSkinThickness(G4double thickness);
	void SetOrganThickness(G4double thickness);
	void SetDetectorDimensions(G4double width, G4double height);
	void SetDetectorPosition(const G4ThreeVector& position);
	void SetDetectorMaterial(const G4String& material);

	const SimulationConfig& GetConfig() const;

	// Resolves (building it if necessary) the G4Material for a shield material
	// name, using the same lookup Construct() uses internally: NIST for
	// standard materials (HDPE -> G4_POLYETHYLENE, Polyimide -> G4_KAPTON,
	// etc.) and hardcoded elemental compositions for Silicone/TPU. Exposed
	// statically so callers like the areal-density sweep in sim.cpp can read
	// off ->GetDensity() without needing a constructed geometry.
	static G4Material* BuildShieldMaterial(const G4String& requested);

private:
	void MarkGeometryChanged();
	G4double OrganVolume() const;
	G4double SkinShellVolume() const;

	std::shared_ptr<SimulationConfig> fConfig;
	G4LogicalVolume* fSkinLogical;
	G4LogicalVolume* fOrganLogical;
	bool fGeometryConstructed;
};

#endif
