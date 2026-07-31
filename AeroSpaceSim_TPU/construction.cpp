#include "construction.h"
#include "G4Box.hh"
#include "G4Colour.hh"
#include "G4Element.hh"
#include "G4Material.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4Region.hh"
#include "G4RegionStore.hh"
#include "G4RunManager.hh"
#include "G4SDManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4VisAttributes.hh"
#include "TissueSensitiveDetector.h"

#include <utility>

namespace {
	G4Material* BuildSilicone(G4NistManager* nist)
	{
		G4Material* material = G4Material::GetMaterial("Silicone", false);
		if (material != nullptr) {
			return material;
		}

		material = new G4Material("Silicone", 1.03 * g / cm3, 4);
		material->AddElement(nist->FindOrBuildElement("C"), 2);
		material->AddElement(nist->FindOrBuildElement("H"), 6);
		material->AddElement(nist->FindOrBuildElement("O"), 1);
		material->AddElement(nist->FindOrBuildElement("Si"), 1);
		return material;
	}

	G4Material* BuildTPU(G4NistManager* nist)
	{
		G4Material* material = G4Material::GetMaterial("TPU", false);
		if (material != nullptr) {
			return material;
		}

		material = new G4Material("TPU", 1.20 * g / cm3, 4);
		material->AddElement(nist->FindOrBuildElement("C"), 3);
		material->AddElement(nist->FindOrBuildElement("H"), 7);
		material->AddElement(nist->FindOrBuildElement("N"), 1);
		material->AddElement(nist->FindOrBuildElement("O"), 2);
		return material;
	}

	G4Material* FindShieldMaterial(G4NistManager* nist, const G4String& requested)
	{
		if (requested == "HDPE") {
			return nist->FindOrBuildMaterial("G4_POLYETHYLENE");
		}
		if (requested == "Polyimide") {
			return nist->FindOrBuildMaterial("G4_KAPTON");
		}
		if (requested == "Silicone") {
			return BuildSilicone(nist);
		}
		if (requested == "TPU") {
			return BuildTPU(nist);
		}

		return nist->FindOrBuildMaterial(requested);
	}

	G4Material* FindMaterialOrFallback(G4NistManager* nist, const G4String& requested)
	{
		G4Material* material = nist->FindOrBuildMaterial(requested, true, false);
		if (material != nullptr) {
			return material;
		}

		material = nist->FindOrBuildMaterial("G4_TISSUE_SOFT_ICRP", true, false);
		if (material != nullptr) {
			return material;
		}

		return nist->FindOrBuildMaterial("G4_TISSUE_SOFT_ICRU-4", true, false);
	}

	void AssignRegion(const G4String& regionName, G4LogicalVolume* logicalVolume)
	{
		auto* region = G4RegionStore::GetInstance()->FindOrCreateRegion(regionName);
		while (region->GetNumberOfRootVolumes() > 0) {
			auto root = region->GetRootLogicalVolumeIterator();
			region->RemoveRootLogicalVolume(*root, false);
		}

		region->ClearMap();
		region->AddRootLogicalVolume(logicalVolume);
	}
}

DetectorConstruction::DetectorConstruction(std::shared_ptr<SimulationConfig> config)
	: fConfig(std::move(config)),
	  fSkinLogical(nullptr),
	  fOrganLogical(nullptr),
	  fGeometryConstructed(false)
{}

G4Material* DetectorConstruction::BuildShieldMaterial(const G4String& requested)
{
	return FindShieldMaterial(G4NistManager::Instance(), requested);
}

G4VPhysicalVolume* DetectorConstruction::Construct()
{
	fSkinLogical = nullptr;
	fOrganLogical = nullptr;

	G4NistManager* nist = G4NistManager::Instance();
	G4Material* worldMaterial = nist->FindOrBuildMaterial("G4_Galactic");
	G4Material* shieldMaterial = FindShieldMaterial(nist, fConfig->shield.material);
	G4Material* detectorMaterial = FindMaterialOrFallback(nist, fConfig->detector.material);

	const G4double organHalfX = 0.5 * fConfig->detector.width;
	const G4double organHalfY = 0.5 * fConfig->detector.height;
	const G4double organHalfZ = 0.5 * fConfig->detector.organThickness;
	const G4double skinThickness = fConfig->detector.skinThickness;
	const G4double outerHalfX = organHalfX + skinThickness;
	const G4double outerHalfY = organHalfY + skinThickness;
	const G4double outerHalfZ = organHalfZ + skinThickness;

	G4Box* solidWorld = new G4Box("solidWorld", 0.5 * m, 0.5 * m, 0.5 * m);
	G4LogicalVolume* logicWorld = new G4LogicalVolume(solidWorld, worldMaterial, "logicWorld");
	G4VPhysicalVolume* physWorld = new G4PVPlacement(nullptr, G4ThreeVector(), logicWorld, "physWorld", nullptr, false, 0, true);

	G4Box* shieldSolid = new G4Box("shieldSolid",
	                               0.5 * fConfig->shield.width,
	                               0.5 * fConfig->shield.height,
	                               0.5 * fConfig->shield.thickness);
	G4LogicalVolume* shieldLogical = new G4LogicalVolume(shieldSolid, shieldMaterial, "shield");

	const G4double detectorFrontZ = fConfig->detector.position.z() - outerHalfZ;
	const G4double shieldCenterZ = detectorFrontZ - fConfig->shield.distanceToDetector - 0.5 * fConfig->shield.thickness;
	new G4PVPlacement(nullptr,
	                  G4ThreeVector(fConfig->detector.position.x(), fConfig->detector.position.y(), shieldCenterZ),
	                  shieldLogical,
	                  "shield",
	                  logicWorld,
	                  false,
	                  0,
	                  true);

	G4Box* skinSolid = new G4Box("skinSolid", outerHalfX, outerHalfY, outerHalfZ);
	fSkinLogical = new G4LogicalVolume(skinSolid, detectorMaterial, "skin");
	new G4PVPlacement(nullptr,
	                  fConfig->detector.position,
	                  fSkinLogical,
	                  "skin",
	                  logicWorld,
	                  false,
	                  0,
	                  true);

	G4Box* organSolid = new G4Box("organSolid", organHalfX, organHalfY, organHalfZ);
	fOrganLogical = new G4LogicalVolume(organSolid, nist->FindOrBuildMaterial("G4_TISSUE_SOFT_ICRP"), "organ");
	new G4PVPlacement(nullptr,
	                  G4ThreeVector(),
	                  fOrganLogical,
	                  "organ",
	                  fSkinLogical,
	                  false,
	                  0,
	                  true);

	AssignRegion("skinRegion", fSkinLogical);
	AssignRegion("organRegion", fOrganLogical);

	auto shieldVis = new G4VisAttributes(G4Colour(0.70, 0.70, 0.75, 0.45));
	shieldVis->SetForceSolid(true);
	shieldLogical->SetVisAttributes(shieldVis);

	auto skinVis = new G4VisAttributes(G4Colour(0.95, 0.62, 0.45, 0.35));
	skinVis->SetForceSolid(true);
	fSkinLogical->SetVisAttributes(skinVis);

	auto organVis = new G4VisAttributes(G4Colour(0.85, 0.15, 0.18, 0.65));
	organVis->SetForceSolid(true);
	fOrganLogical->SetVisAttributes(organVis);

	fGeometryConstructed = true;
	return physWorld;
}

void DetectorConstruction::ConstructSDandField()
{
	if (fSkinLogical == nullptr || fOrganLogical == nullptr) {
		return;
	}

	auto sdManager = G4SDManager::GetSDMpointer();
	auto tissueSD = dynamic_cast<TissueSensitiveDetector*>(sdManager->FindSensitiveDetector("tissueSD", false));
	if (tissueSD == nullptr) {
		tissueSD = new TissueSensitiveDetector("tissueSD");
		sdManager->AddNewDetector(tissueSD);
	}

	const G4double density = fOrganLogical->GetMaterial()->GetDensity();

	tissueSD->RegisterVolume("skin", SkinShellVolume() * density);
	tissueSD->RegisterVolume("organ", OrganVolume() * density);

	SetSensitiveDetector(fSkinLogical, tissueSD);
	SetSensitiveDetector(fOrganLogical, tissueSD);
}

void DetectorConstruction::SetShieldMaterial(const G4String& material)
{
	if (fConfig->shield.material == material) {
		return;
	}

	fConfig->shield.material = material;
	MarkGeometryChanged();
}

void DetectorConstruction::SetShieldThickness(G4double thickness)
{
	if (fConfig->shield.thickness == thickness) {
		return;
	}

	fConfig->shield.thickness = thickness;
	MarkGeometryChanged();
}

void DetectorConstruction::SetShieldMaterialAndThickness(const G4String& material, G4double thickness)
{
	const bool changed = fConfig->shield.material != material || fConfig->shield.thickness != thickness;
	fConfig->shield.material = material;
	fConfig->shield.thickness = thickness;

	if (changed) {
		MarkGeometryChanged();
	}
}

void DetectorConstruction::SetShieldWidth(G4double width)
{
	if (fConfig->shield.width == width) {
		return;
	}

	fConfig->shield.width = width;
	MarkGeometryChanged();
}

void DetectorConstruction::SetShieldHeight(G4double height)
{
	if (fConfig->shield.height == height) {
		return;
	}

	fConfig->shield.height = height;
	MarkGeometryChanged();
}

void DetectorConstruction::SetShieldDistanceToDetector(G4double distance)
{
	if (fConfig->shield.distanceToDetector == distance) {
		return;
	}

	fConfig->shield.distanceToDetector = distance;
	MarkGeometryChanged();
}

void DetectorConstruction::SetSkinThickness(G4double thickness)
{
	if (fConfig->detector.skinThickness == thickness) {
		return;
	}

	fConfig->detector.skinThickness = thickness;
	MarkGeometryChanged();
}

void DetectorConstruction::SetOrganThickness(G4double thickness)
{
	if (fConfig->detector.organThickness == thickness) {
		return;
	}

	fConfig->detector.organThickness = thickness;
	MarkGeometryChanged();
}

void DetectorConstruction::SetDetectorDimensions(G4double width, G4double height)
{
	if (fConfig->detector.width == width && fConfig->detector.height == height) {
		return;
	}

	fConfig->detector.width = width;
	fConfig->detector.height = height;
	MarkGeometryChanged();
}

void DetectorConstruction::SetDetectorPosition(const G4ThreeVector& position)
{
	if (fConfig->detector.position == position) {
		return;
	}

	fConfig->detector.position = position;
	MarkGeometryChanged();
}

void DetectorConstruction::SetDetectorMaterial(const G4String& material)
{
	if (fConfig->detector.material == material) {
		return;
	}

	fConfig->detector.material = material;
	MarkGeometryChanged();
}

const SimulationConfig& DetectorConstruction::GetConfig() const
{
	return *fConfig;
}

void DetectorConstruction::MarkGeometryChanged()
{
	if (!fGeometryConstructed) {
		return;
	}

	auto* runManager = G4RunManager::GetRunManager();
	if (runManager != nullptr) {
		runManager->ReinitializeGeometry();
	}
}

G4double DetectorConstruction::OrganVolume() const
{
	return fConfig->detector.width * fConfig->detector.height * fConfig->detector.organThickness;
}

G4double DetectorConstruction::SkinShellVolume() const
{
	const G4double outerWidth = fConfig->detector.width + 2.0 * fConfig->detector.skinThickness;
	const G4double outerHeight = fConfig->detector.height + 2.0 * fConfig->detector.skinThickness;
	const G4double outerThickness = fConfig->detector.organThickness + 2.0 * fConfig->detector.skinThickness;
	return outerWidth * outerHeight * outerThickness - OrganVolume();
}
