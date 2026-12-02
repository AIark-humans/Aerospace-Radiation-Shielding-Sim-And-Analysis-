#ifndef CONSTRUCTION_H
#define CONSTRUCTION_H

#include "G4LogicalVolume.hh"
#include "G4String.hh"
#include "G4ThreeVector.hh"
#include "G4Types.hh"
#include "G4VPhysicalVolume.hh"
#include "G4VUserDetectorConstruction.hh"

#include "SimulationConfig.h"

#include <vector>

class G4Material;
class TransportScoring;
class UpsetDetector;

inline constexpr char kShieldVolumeName[] = "shield";

class DetectorConstruction : public G4VUserDetectorConstruction {
public:
	DetectorConstruction(SimulationConfig& config, TransportScoring& transport);

	G4VPhysicalVolume* Construct() override;
	void ConstructSDandField() override;

	void SetShieldMaterialAndThickness(const G4String& material, G4double thickness);
	void SetShieldLayers(const G4String& configurationName,
	                     const ShieldLayer& upstream, const ShieldLayer& downstream);
	G4double DownstreamShieldFaceZ() const;
	UpsetDetector& GetUpsetDetector() const;

	// The study uses the same material density for thickness and transport.
	static G4Material* BuildShieldMaterial(const G4String& requested);
	static G4Material* BuildPDMSHDPEComposite(
		G4double hdpeMassFraction, const G4String& materialName = "");
	static G4Material* BuildHydratedPDMS(
		G4double waterMassFraction, const G4String& materialName = "");

private:
	void MarkGeometryChanged(bool materialsChanged);
	SimulationConfig& fConfig;
	TransportScoring& fTransport;
	std::vector<G4LogicalVolume*> fSensitiveCells;
	UpsetDetector* fUpsetDetector = nullptr;
	bool fGeometryConstructed = false;
};

#endif
