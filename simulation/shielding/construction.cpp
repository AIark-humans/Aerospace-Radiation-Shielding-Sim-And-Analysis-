#include "construction.h"
#include "ElectronicsBoard.h"
#include "G4Box.hh"
#include "G4Colour.hh"
#include "G4Element.hh"
#include "G4Material.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4RunManager.hh"
#include "G4SDManager.hh"
#include "G4SystemOfUnits.hh"
#include "G4VisAttributes.hh"
#include "UpsetDetector.h"

#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>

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
		if (auto* existing = G4Material::GetMaterial(requested, false)) {
			return existing;
		}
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

	void ValidateMassFraction(G4double fraction, const char* label)
	{
		if (!std::isfinite(fraction) || fraction < 0.0 || fraction > 1.0) {
			throw std::invalid_argument(
				std::string(label) + " mass fraction must be between 0 and 1.");
		}
	}

	G4String FractionMaterialName(const char* prefix, G4double fraction)
	{
		std::ostringstream name;
		name << prefix << "_w" << std::fixed << std::setprecision(6) << fraction;
		return name.str();
	}

	void PlaceShieldSlab(G4LogicalVolume* world, const ShieldConfig& shield, const ShieldLayer& layer,
	                     G4double centerZ, const char* solidName, G4int copyNumber)
	{
		auto* material = FindShieldMaterial(G4NistManager::Instance(), layer.material);
		auto* solid = new G4Box(solidName, 0.5 * shield.width, 0.5 * shield.height, 0.5 * layer.thickness);
		auto* logical = new G4LogicalVolume(solid, material, kShieldVolumeName);
		new G4PVPlacement(nullptr, {0, 0, centerZ}, logical, kShieldVolumeName, world, false, copyNumber, true);

		G4VisAttributes style(G4Colour(0.49, 0.69, 0.88));
		style.SetForceWireframe(true);
		style.SetLineWidth(2.0);
		logical->SetVisAttributes(style);
	}

	void PlaceShield(G4LogicalVolume* world, const ShieldConfig& shield, G4double downstreamFaceZ)
	{
		if (!shield.layered) {
			if (shield.thickness > 0.0) {
				const auto centerZ = downstreamFaceZ - 0.5 * shield.thickness;
				PlaceShieldSlab(world, shield, {shield.material, shield.thickness}, centerZ, "shieldSolid", 0);
			}
			return;
		}

		const auto& upstream = shield.upstream;
		const auto& downstream = shield.downstream;
		if (upstream.thickness <= 0.0 || downstream.thickness <= 0.0) {
			throw std::runtime_error("Multilayer shield thicknesses must both be positive.");
		}
		const auto totalThickness = upstream.thickness + downstream.thickness;
		const auto upstreamFaceZ = downstreamFaceZ - totalThickness;
		const auto layerInterfaceZ = upstreamFaceZ + upstream.thickness;
		PlaceShieldSlab(world, shield, upstream, upstreamFaceZ + 0.5 * upstream.thickness, "shieldLayerSolid", 0);
		PlaceShieldSlab(world, shield, downstream, layerInterfaceZ + 0.5 * downstream.thickness, "shieldLayerSolid", 1);
	}
}

DetectorConstruction::DetectorConstruction(SimulationConfig& config, TransportScoring& transport)
	: fConfig(config), fTransport(transport)
{}

G4Material* DetectorConstruction::BuildShieldMaterial(const G4String& requested)
{
	return FindShieldMaterial(G4NistManager::Instance(), requested);
}

G4Material* DetectorConstruction::BuildPDMSHDPEComposite(
	G4double hdpeMassFraction, const G4String& requestedName)
{
	ValidateMassFraction(hdpeMassFraction, "HDPE");
	auto* nist = G4NistManager::Instance();
	auto* pdms = BuildSilicone(nist);
	auto* hdpe = nist->FindOrBuildMaterial("G4_POLYETHYLENE");
	if (hdpeMassFraction <= 0.0) {
		return pdms;
	}
	if (hdpeMassFraction >= 1.0) {
		return hdpe;
	}

	const G4String materialName = requestedName.empty()
		? FractionMaterialName("PDMS_HDPE", hdpeMassFraction)
		: requestedName;
	if (auto* existing = G4Material::GetMaterial(materialName, false)) {
		return existing;
	}

	const G4double pdmsMassFraction = 1.0 - hdpeMassFraction;
	const G4double density = 1.0
		/ (hdpeMassFraction / hdpe->GetDensity()
		   + pdmsMassFraction / pdms->GetDensity());
	auto* composite = new G4Material(materialName, density, 2);
	composite->AddMaterial(pdms, pdmsMassFraction);
	composite->AddMaterial(hdpe, hdpeMassFraction);
	return composite;
}

G4Material* DetectorConstruction::BuildHydratedPDMS(
	G4double waterMassFraction, const G4String& requestedName)
{
	ValidateMassFraction(waterMassFraction, "Water");
	auto* nist = G4NistManager::Instance();
	auto* pdms = BuildSilicone(nist);
	auto* water = nist->FindOrBuildMaterial("G4_WATER");
	if (waterMassFraction <= 0.0) {
		return pdms;
	}
	if (waterMassFraction >= 1.0) {
		return water;
	}

	const G4String materialName = requestedName.empty()
		? FractionMaterialName("Hydrated_PDMS", waterMassFraction)
		: requestedName;
	if (auto* existing = G4Material::GetMaterial(materialName, false)) {
		return existing;
	}

	const G4double pdmsMassFraction = 1.0 - waterMassFraction;
	const G4double density = 1.0
		/ (waterMassFraction / water->GetDensity()
		   + pdmsMassFraction / pdms->GetDensity());
	auto* hydratedPDMS = new G4Material(materialName, density, 2);
	hydratedPDMS->AddMaterial(pdms, pdmsMassFraction);
	hydratedPDMS->AddMaterial(water, waterMassFraction);
	return hydratedPDMS;
}

G4VPhysicalVolume* DetectorConstruction::Construct()
{
	auto* vacuum = G4NistManager::Instance()->FindOrBuildMaterial("G4_Galactic");
	auto* worldSolid = new G4Box("solidWorld", kWorldHalfLength, kWorldHalfLength, kWorldHalfLength);
	auto* world = new G4LogicalVolume(worldSolid, vacuum, "logicWorld");
	world->SetVisAttributes(G4VisAttributes::GetInvisible());
	auto* worldPlacement = new G4PVPlacement(nullptr, {}, world, "physWorld", nullptr, false, 0, true);

	PlaceShield(world, fConfig.shield, DownstreamShieldFaceZ());
	fSensitiveCells = ElectronicsBoard::Place(world, {});
	fGeometryConstructed = true;
	return worldPlacement;
}

void DetectorConstruction::ConstructSDandField()
{
	if (fSensitiveCells.empty()) {
		throw std::runtime_error("The PCB was built without sensitive cells.");
	}
	if (fUpsetDetector == nullptr) {
		fUpsetDetector = new UpsetDetector(fConfig.electronics, fTransport);
		G4SDManager::GetSDMpointer()->AddNewDetector(fUpsetDetector);
	}
	for (auto* cell : fSensitiveCells) {
		SetSensitiveDetector(cell, fUpsetDetector);
	}
}

G4double DetectorConstruction::DownstreamShieldFaceZ() const
{
	return ElectronicsBoard::FrontZ() - fConfig.shield.distanceToDetector;
}

UpsetDetector& DetectorConstruction::GetUpsetDetector() const
{
	if (fUpsetDetector == nullptr) {
		throw std::runtime_error("The PCB upset detector has not been initialized.");
	}
	return *fUpsetDetector;
}

void DetectorConstruction::SetShieldMaterialAndThickness(const G4String& material, G4double thickness)
{
	auto& shield = fConfig.shield;
	const bool presenceChanged = (shield.thickness > 0.0) != (thickness > 0.0);
	const bool materialsChanged = shield.layered || shield.material != material || presenceChanged;
	const bool thicknessChanged = shield.thickness != thickness;

	shield.layered = false;
	shield.material = material;
	shield.thickness = thickness;
	shield.upstream = {};
	shield.downstream = {};
	if (materialsChanged || thicknessChanged) {
		MarkGeometryChanged(materialsChanged);
	}
}

void DetectorConstruction::SetShieldLayers(
	const G4String& configurationName, const ShieldLayer& upstream, const ShieldLayer& downstream)
{
	auto& shield = fConfig.shield;
	const bool materialsChanged = !shield.layered
		|| shield.upstream.material != upstream.material || shield.downstream.material != downstream.material;
	const bool thicknessChanged = shield.upstream.thickness != upstream.thickness
		|| shield.downstream.thickness != downstream.thickness;

	shield.layered = true;
	shield.material = configurationName;
	shield.upstream = upstream;
	shield.downstream = downstream;
	shield.thickness = upstream.thickness + downstream.thickness;
	if (materialsChanged || thicknessChanged) {
		MarkGeometryChanged(materialsChanged);
	}
}

void DetectorConstruction::MarkGeometryChanged(bool materialsChanged)
{
	if (!fGeometryConstructed) {
		return;
	}

	auto* runManager = G4RunManager::GetRunManager();
	if (runManager != nullptr) {
		runManager->ReinitializeGeometry(true);
		if (materialsChanged) {
			// Option 4 rebuilds Mott scattering tables for the active materials.
			// A previously used material can return without creating a new cut couple.
			runManager->PhysicsHasBeenModified();
		}
	}
}
