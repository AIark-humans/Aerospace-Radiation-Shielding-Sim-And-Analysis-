#include "PcbConstruction.hh"

#include "ElectronicsBoard.hh"
#include "SimulationConfig.hh"
#include "detector.hh"

#include "G4Box.hh"
#include "G4Colour.hh"
#include "G4Element.hh"
#include "G4LogicalVolume.hh"
#include "G4Material.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4RunManager.hh"
#include "G4SDManager.hh"
#include "G4VisAttributes.hh"

#include <stdexcept>
#include <string>

namespace {
    G4Material* BuildSilicone(G4NistManager& nist)
    {
        auto* material = new G4Material("Silicone", 1.03 * g / cm3, 4);
        material->AddElement(nist.FindOrBuildElement("C"), 2);
        material->AddElement(nist.FindOrBuildElement("H"), 6);
        material->AddElement(nist.FindOrBuildElement("O"), 1);
        material->AddElement(nist.FindOrBuildElement("Si"), 1);
        return material;
    }

    G4Material* BuildTPU(G4NistManager& nist)
    {
        auto* material = new G4Material("TPU", 1.20 * g / cm3, 4);
        material->AddElement(nist.FindOrBuildElement("C"), 3);
        material->AddElement(nist.FindOrBuildElement("H"), 7);
        material->AddElement(nist.FindOrBuildElement("N"), 1);
        material->AddElement(nist.FindOrBuildElement("O"), 2);
        return material;
    }

    void PlaceShieldLayer(G4LogicalVolume* world, const ShieldConfig& shield,
                          G4Material* material, const G4String& name, G4int copy,
                          G4double thickness, G4double centerZ, const G4Colour& colour)
    {
        auto* solid = new G4Box(name + "Solid", shield.width / 2, shield.height / 2, thickness / 2);
        auto* logical = new G4LogicalVolume(solid, material, name);
        new G4PVPlacement(nullptr, {0, 0, centerZ}, logical, name, world, false, copy, true);

        G4VisAttributes style(colour);
        style.SetForceWireframe(true);
        style.SetLineWidth(2.0);
        logical->SetVisAttributes(style);
    }
}

DetectorConstruction::DetectorConstruction(SimulationConfig& config)
    : fConfig(config)
{}

G4Material* DetectorConstruction::BuildShieldMaterial(const G4String& material)
{
    if (auto* existing = G4Material::GetMaterial(material, false)) {
        return existing;
    }
    auto& nist = *G4NistManager::Instance();
    if (material == "Silicone") {
        return BuildSilicone(nist);
    }
    if (material == "TPU") {
        return BuildTPU(nist);
    }
    G4String nistName = material;
    if (material == "HDPE") {
        nistName = "G4_POLYETHYLENE";
    } else if (material == "Polyimide") {
        nistName = "G4_KAPTON";
    }
    if (auto* result = nist.FindOrBuildMaterial(nistName)) {
        return result;
    }
    throw std::invalid_argument("Unknown shield material: " + std::string(material));
}

G4double DetectorConstruction::ShieldArealDensity(const ShieldConfig& shield)
{
    if (shield.thickness == 0.0) {
        return 0.0;
    }
    if (shield.material == kDummyShield) {
        G4double densitySum = 0.0;
        for (const auto* material : kDummyLayerMaterials) {
            densitySum += BuildShieldMaterial(material)->GetDensity();
        }
        return (shield.thickness / kDummyLayerMaterials.size()) * densitySum;
    }
    return shield.thickness * BuildShieldMaterial(shield.material)->GetDensity();
}

G4VPhysicalVolume* DetectorConstruction::Construct()
{
    auto* worldMaterial = G4NistManager::Instance()->FindOrBuildMaterial("G4_Galactic");
    auto* worldSolid = new G4Box("solidWorld", kWorldHalfLength, kWorldHalfLength, kWorldHalfLength);
    auto* world = new G4LogicalVolume(worldSolid, worldMaterial, "logicWorld");
    world->SetVisAttributes(G4VisAttributes::GetInvisible());
    auto* placement = new G4PVPlacement(nullptr, {}, world, "physWorld", nullptr, false, 0, true);

    const auto& shield = fConfig.shield;
    const auto downstreamFaceZ = ElectronicsBoard::FrontZ() - shield.distanceToDetector;
    if (shield.thickness > 0.0 && shield.material == kDummyShield) {
        const std::array<G4Colour, kDummyLayerMaterials.size()> colours{
            G4Colour(0.49, 0.69, 0.88), G4Colour(0.94, 0.73, 0.35), G4Colour(0.65, 0.79, 0.75)
        };
        const auto layerThickness = shield.thickness / kDummyLayerMaterials.size();
        const auto frontZ = downstreamFaceZ - shield.thickness;
        for (std::size_t i = 0; i < kDummyLayerMaterials.size(); ++i) {
            const auto layerName = G4String("dummyShieldLayer") + std::to_string(i + 1);
            PlaceShieldLayer(world, shield, BuildShieldMaterial(kDummyLayerMaterials[i]),
                             layerName, static_cast<G4int>(i + 1), layerThickness,
                             frontZ + (i + 0.5) * layerThickness, colours[i]);
        }
    } else if (shield.thickness > 0.0) {
        PlaceShieldLayer(world, shield, BuildShieldMaterial(shield.material), "shield", 0,
                         shield.thickness, downstreamFaceZ - shield.thickness / 2,
                         G4Colour(0.49, 0.69, 0.88));
    }

    fSensitiveCells = ElectronicsBoard::Place(world, {});
    return placement;
}

void DetectorConstruction::ConstructSDandField()
{
    if (fSensitiveCells.empty()) {
        throw std::runtime_error("The PCB was built without sensitive cells.");
    }
    if (fUpsetDetector == nullptr) {
        fUpsetDetector = new UpsetDetector(fConfig.electronics);
        G4SDManager::GetSDMpointer()->AddNewDetector(fUpsetDetector);
    }
    for (auto* cell : fSensitiveCells) {
        SetSensitiveDetector(cell, fUpsetDetector);
    }
}

void DetectorConstruction::SetShieldMaterialAndThickness(const G4String& material, G4double thickness)
{
    if (fConfig.shield.material == material && fConfig.shield.thickness == thickness) {
        return;
    }
    fConfig.shield.material = material;
    fConfig.shield.thickness = thickness;
    if (fUpsetDetector != nullptr) {
        G4RunManager::GetRunManager()->ReinitializeGeometry(true);
    }
}

UpsetDetector& DetectorConstruction::GetUpsetDetector() const
{
    if (fUpsetDetector == nullptr) {
        throw std::runtime_error("The PCB upset detector has not been initialized.");
    }
    return *fUpsetDetector;
}
