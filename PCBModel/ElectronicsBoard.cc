#include "ElectronicsBoard.hh"

#include "G4Box.hh"
#include "G4Colour.hh"
#include "G4LogicalVolume.hh"
#include "G4Material.hh"
#include "G4NistManager.hh"
#include "G4PVPlacement.hh"
#include "G4PVReplica.hh"
#include "G4ProductionCuts.hh"
#include "G4Region.hh"
#include "G4RegionStore.hh"
#include "G4SubtractionSolid.hh"
#include "G4SystemOfUnits.hh"
#include "G4Tubs.hh"
#include "G4VisAttributes.hh"

#include <iterator>
#include <stdexcept>

namespace {
	constexpr G4double kWidth = 80 * mm;
	constexpr G4double kHeight = 55 * mm;
	constexpr G4double kThickness = 1.60 * mm;
	constexpr G4double kBoardTop = -kThickness / 2;
	constexpr G4double kMask = 15 * um;
	constexpr G4double kOuterCopper = 35 * um;
	constexpr G4double kInnerCopper = 18 * um;
	constexpr G4double kPrepreg = 0.150 * mm;
	constexpr G4double kCore = kThickness - 2 * (kMask + kOuterCopper + kInnerCopper + kPrepreg);
	constexpr G4double kMountingHoleRadius = 1.6 * mm;
	constexpr G4double kSolderHeight = 0.08 * mm;
	constexpr G4double kConnectorBase = 0.60 * mm;
	constexpr G4double kConnectorWalls = 2.00 * mm;

	const G4ThreeVector kMountingHoles[] = {
		{-35 * mm, -23 * mm, 0}, {-35 * mm, 23 * mm, 0},
		{35 * mm, -23 * mm, 0}, {35 * mm, 23 * mm, 0},
	};

	const G4Colour kCopperColour(0.91, 0.61, 0.25);
	const G4Colour kLaminateColour(0.07, 0.35, 0.24);
	const G4Colour kMaskColour(0.09, 0.50, 0.30, 0.46);
	const G4Colour kSolderColour(0.72, 0.78, 0.80);

	struct BoardMaterials {
		G4Material* epoxy;
		G4Material* laminate;
		G4Material* package;
		G4Material* copper;
		G4Material* silicon;
		G4Material* solder;
		G4Material* ceramic;
		G4Material* connector;
	};

	BoardMaterials BuildMaterials()
	{
		auto* nist = G4NistManager::Instance();
		auto* copper = nist->FindOrBuildMaterial("G4_Cu");
		auto* alumina = nist->FindOrBuildMaterial("G4_ALUMINUM_OXIDE");
		auto* silica = nist->FindOrBuildMaterial("G4_SILICON_DIOXIDE");
		auto* epoxy = G4Material::GetMaterial("PCB_Epoxy", false);
		if (epoxy == nullptr) {
			epoxy = new G4Material("PCB_Epoxy", 1.20 * g / cm3, 3);
			epoxy->AddElement(nist->FindOrBuildElement("C"), 21);
			epoxy->AddElement(nist->FindOrBuildElement("H"), 24);
			epoxy->AddElement(nist->FindOrBuildElement("O"), 4);
		}
		auto* laminate = G4Material::GetMaterial("PCB_FR4", false);
		if (laminate == nullptr) {
			laminate = new G4Material("PCB_FR4", 1.85 * g / cm3, 5);
			// 40% epoxy and 60% simplified E-glass by mass.
			laminate->AddMaterial(epoxy, 0.40);
			laminate->AddMaterial(silica, 0.33);
			laminate->AddMaterial(alumina, 0.09);
			laminate->AddMaterial(nist->FindOrBuildMaterial("G4_CALCIUM_OXIDE"), 0.132);
			laminate->AddMaterial(nist->FindOrBuildMaterial("G4_BORON_OXIDE"), 0.048);
		}
		auto* package = G4Material::GetMaterial("PCB_MoldCompound", false);
		if (package == nullptr) {
			package = new G4Material("PCB_MoldCompound", 1.85 * g / cm3, 2);
			package->AddMaterial(silica, 0.75);
			package->AddMaterial(epoxy, 0.25);
		}
		auto* solder = G4Material::GetMaterial("PCB_SAC305", false);
		if (solder == nullptr) {
			solder = new G4Material("PCB_SAC305", 7.38 * g / cm3, 3);
			solder->AddMaterial(nist->FindOrBuildMaterial("G4_Sn"), 0.965);
			solder->AddMaterial(nist->FindOrBuildMaterial("G4_Ag"), 0.030);
			solder->AddMaterial(copper, 0.005);
		}
		return {epoxy, laminate, package, copper, nist->FindOrBuildMaterial("G4_Si"),
		        solder, alumina, nist->FindOrBuildMaterial("G4_NYLON-6-6")};
	}

	G4LogicalVolume* MakeVolume(const G4String& name, G4VSolid* solid, G4Material* material,
	                           const G4Colour& colour, bool visible = true)
	{
		auto* volume = new G4LogicalVolume(solid, material, name);
		G4VisAttributes style(colour);
		style.SetVisibility(visible);
		style.SetForceSolid(true);
		volume->SetVisAttributes(style);
		return volume;
	}

	G4LogicalVolume* PlaceBox(G4LogicalVolume* mother, const G4String& name, G4Material* material,
	                         const G4ThreeVector& size, const G4ThreeVector& position,
	                         const G4Colour& colour, G4int copyNumber = 0)
	{
		auto* solid = new G4Box(name, size.x() / 2, size.y() / 2, size.z() / 2);
		auto* volume = MakeVolume(name, solid, material, colour);
		new G4PVPlacement(nullptr, position, volume, name, mother, false, copyNumber, true);
		return volume;
	}

	struct CopperRectangle {
		G4double x;
		G4double y;
		G4double width;
		G4double height;
	};

	void PlaceCopper(G4LogicalVolume* layer, G4Material* copper, const G4String& name,
	                 const CopperRectangle* first, const CopperRectangle* end)
	{
		for (auto* trace = first; trace != end; ++trace) {
			PlaceBox(layer, name, copper, {trace->width, trace->height, kOuterCopper},
			         {trace->x, trace->y, 0}, kCopperColour, static_cast<G4int>(trace - first));
		}
		auto* ring = MakeVolume(name + "MountPad",
			new G4Tubs(name + "MountPad", kMountingHoleRadius, 2.25 * mm, kOuterCopper / 2, 0, CLHEP::twopi),
			copper, kCopperColour);
		G4int copy = 0;
		for (const auto& hole : kMountingHoles) {
			new G4PVPlacement(nullptr, hole, ring, ring->GetName(), layer, false, copy++, true);
		}
	}

	void PlaceStack(G4LogicalVolume* board, const BoardMaterials& materials)
	{
		auto* drill = new G4Tubs("pcbMountingDrill", 0, kMountingHoleRadius, kThickness, 0, CLHEP::twopi);
		G4double z = kBoardTop;
		auto addLayer = [&](const G4String& name, G4double thickness, G4Material* material,
		                    const G4Colour& colour, bool visible = true) {
			G4VSolid* solid = new G4Box(name, kWidth / 2, kHeight / 2, thickness / 2);
			for (const auto& hole : kMountingHoles) {
				solid = new G4SubtractionSolid(name + "Drilled", solid, drill, nullptr, hole);
			}
			auto* layer = MakeVolume(name, solid, material, colour, visible);
			new G4PVPlacement(nullptr, {0, 0, z + thickness / 2}, layer, name, board, false, 0, true);
			z += thickness;
			return layer;
		};

		// Hide the mask, copper planes and trace fillers in the default view so
		// adjacent faces do not compete for the same pixels in OpenGL.
		addLayer("pcbMaskTop", kMask, materials.epoxy, kMaskColour, false);
		auto* top = addLayer("pcbTopSignalLayer", kOuterCopper, materials.epoxy, kLaminateColour, false);
		addLayer("pcbUpperPrepreg", kPrepreg, materials.laminate, kLaminateColour);
		addLayer("pcbPowerPlane", kInnerCopper, materials.copper, kCopperColour, false);
		addLayer("pcbCore", kCore, materials.laminate, kLaminateColour);
		addLayer("pcbGroundPlane", kInnerCopper, materials.copper, kCopperColour, false);
		addLayer("pcbLowerPrepreg", kPrepreg, materials.laminate, kLaminateColour);
		auto* bottom = addLayer("pcbBottomSignalLayer", kOuterCopper, materials.epoxy, kLaminateColour, false);
		addLayer("pcbMaskBottom", kMask, materials.epoxy, kMaskColour, false);

		const CopperRectangle topCopper[] = {
			{-17.0 * mm, -3.5 * mm, 18 * mm, 0.55 * mm},
			{-17.0 * mm, -1.25 * mm, 18 * mm, 0.55 * mm},
			{-17.0 * mm, 1.0 * mm, 18 * mm, 0.55 * mm},
			{-17.0 * mm, 3.25 * mm, 18 * mm, 0.55 * mm},
			{-17.0 * mm, 5.5 * mm, 18 * mm, 0.55 * mm},
			{8.0 * mm, 5.5 * mm, 7 * mm, 0.45 * mm},
			{8.0 * mm, 7.25 * mm, 7 * mm, 0.45 * mm},
			{9.5 * mm, -3.5 * mm, 10 * mm, 0.55 * mm},
			{14.0 * mm, -8.025 * mm, 0.55 * mm, 8.5 * mm},
			{25.05 * mm, 9.0 * mm, 10.1 * mm, 0.55 * mm},
			{25.05 * mm, 11.0 * mm, 10.1 * mm, 0.55 * mm},
			{-12 * mm, 15 * mm, 20 * mm, 0.8 * mm},
			{-11 * mm, 18 * mm, 18 * mm, 0.8 * mm},
			{-8 * mm, -16 * mm, 24 * mm, 0.8 * mm},
			{20 * mm, -18 * mm, 22 * mm, 0.8 * mm},
			{31 * mm, 9 * mm, 1.8 * mm, 1.2 * mm},
			{31 * mm, 11 * mm, 1.8 * mm, 1.2 * mm},
			{29 * mm, 16 * mm, 2.0 * mm, 2.0 * mm},
			{32 * mm, 16 * mm, 2.0 * mm, 2.0 * mm},
		};
		const CopperRectangle bottomCopper[] = {
			{-16 * mm, 0, 33 * mm, 25 * mm},
			{17 * mm, -5 * mm, 25 * mm, 2 * mm},
			{17 * mm, -9 * mm, 25 * mm, 2 * mm},
			{17 * mm, -13 * mm, 25 * mm, 2 * mm},
			{17 * mm, 9 * mm, 25 * mm, 10 * mm},
		};
		PlaceCopper(top, materials.copper, "pcbTopCopper", std::begin(topCopper), std::end(topCopper));
		PlaceCopper(bottom, materials.copper, "pcbBottomCopper", std::begin(bottomCopper), std::end(bottomCopper));
	}

	struct Package {
		const char* name;
		G4ThreeVector position;
		G4ThreeVector size;
		G4ThreeVector dieSize;
		G4int pinsPerSide;
		G4int cellColumns;
		G4int cellRows;
	};

	const Package kPackages[] = {
		{ElectronicsBoard::kDigitalDevices[0], {-2 * mm, 1 * mm, 0},
		 {14 * mm, 14 * mm, 1.25 * mm}, {6 * mm, 6 * mm, 0.30 * mm}, 5, 200, 200},
		{ElectronicsBoard::kDigitalDevices[1], {16 * mm, 9 * mm, 0},
		 {10 * mm, 8 * mm, 1.00 * mm}, {5 * mm, 4 * mm, 0.25 * mm}, 4, 500, 400},
		{"regulator", {14 * mm, -12 * mm, 0},
		 {6 * mm, 6 * mm, 0.90 * mm}, {3 * mm, 3 * mm, 0.23 * mm}, 3, 0, 0},
	};

	G4LogicalVolume* PlacePackage(G4LogicalVolume* board, const BoardMaterials& materials,
	                             const Package& part)
	{
		const G4String name = part.name;
		const G4double base = kBoardTop - kSolderHeight;
		const G4double halfThickness = part.size.z() / 2;
		auto* body = PlaceBox(board, name + "_package", materials.package, part.size,
		                      part.position + G4ThreeVector(0, 0, base - halfThickness),
		                      G4Colour(0.14, 0.18, 0.24, 0.48));
		const G4double paddleThickness = 0.12 * mm;
		PlaceBox(body, name + "_die_paddle", materials.copper,
		         {part.dieSize.x() + 1 * mm, part.dieSize.y() + 1 * mm, paddleThickness},
		         {0, 0, halfThickness - paddleThickness / 2}, kCopperColour);
		const G4double pitch = 0.65 * part.size.y() / (part.pinsPerSide - 1);
		for (G4int side : {-1, 1}) {
			for (G4int pin = 0; pin < part.pinsPerSide; ++pin) {
				const G4double x = side * (part.size.x() / 2 - 0.2 * mm);
				const G4double y = (pin - (part.pinsPerSide - 1) / 2.0) * pitch;
				PlaceBox(board, name + "_solder", materials.solder, {1.25 * mm, 1 * mm, kSolderHeight},
				         part.position + G4ThreeVector(x, y, kBoardTop - kSolderHeight / 2), kSolderColour);
			}
		}
		return PlaceBox(body, name + "_die", materials.silicon, part.dieSize,
		                {0, 0, halfThickness - paddleThickness - part.dieSize.z() / 2},
		                G4Colour(0.62, 0.65, 0.98));
	}

	G4LogicalVolume* PlaceSensitiveCells(G4LogicalVolume* die, const Package& part, G4int device)
	{
		constexpr G4double pitch = 10 * um;
		constexpr G4double cellWidth = 4 * um;
		constexpr G4double cellDepth = 2 * um;
		constexpr G4double surfaceSilicon = 0.2 * um;
		constexpr G4double transportDepth = 10 * um;
		const G4String prefix = G4String(part.name) + "_";
		const G4double arrayWidth = part.cellColumns * pitch;
		const G4double arrayHeight = part.cellRows * pitch;
		auto* silicon = die->GetMaterial();
		const G4Colour colour(0.62, 0.65, 0.98);
		auto* transportLayer = PlaceBox(die, prefix + "surface_silicon", silicon,
		                                {arrayWidth, arrayHeight, transportDepth},
		                                {0, 0, -part.dieSize.z() / 2 + transportDepth / 2}, colour);
		G4VisAttributes hidden(false);
		hidden.SetDaughtersInvisible(true);
		transportLayer->SetVisAttributes(hidden);
		auto* array = PlaceBox(transportLayer, prefix + "array", silicon,
		                       {arrayWidth, arrayHeight, cellDepth},
		                       {0, 0, -transportDepth / 2 + surfaceSilicon + cellDepth / 2}, colour);

		// Replicas create one addressable cell at each row and column without
		// thousands of explicit placements. All four volumes are silicon.
		auto* row = new G4LogicalVolume(
			new G4Box(prefix + "row", arrayWidth / 2, pitch / 2, cellDepth / 2), silicon, prefix + "row");
		new G4PVReplica(prefix + "row", row, array, kYAxis, part.cellRows, pitch);
		auto* column = new G4LogicalVolume(
			new G4Box(prefix + "column", pitch / 2, pitch / 2, cellDepth / 2), silicon, prefix + "column");
		new G4PVReplica(prefix + "column", column, row, kXAxis, part.cellColumns, pitch);
		auto* cell = PlaceBox(column, prefix + "cell", silicon, {cellWidth, cellWidth, cellDepth},
		                      {}, G4Colour(0.98, 0.64, 0.26), device);
		auto* region = G4RegionStore::GetInstance()->FindOrCreateRegion(prefix + "cell_region");
		if (region->GetProductionCuts() == nullptr) {
			auto* cuts = new G4ProductionCuts();
			cuts->SetProductionCut(0.1 * um);
			region->SetProductionCuts(cuts);
		}
		region->AddRootLogicalVolume(transportLayer);
		return cell;
	}

	void PlacePassives(G4LogicalVolume* board, const BoardMaterials& materials)
	{
		const struct {
			const char* name;
			G4double x;
			G4double y;
			G4double thickness;
			G4Colour colour;
		} parts[] = {
			{"C1", -14 * mm, 12 * mm, 1.2 * mm, {0.74, 0.57, 0.37}},
			{"C2", 21 * mm, -11 * mm, 1.2 * mm, {0.74, 0.57, 0.37}},
			{"C3", 21 * mm, -14 * mm, 1.2 * mm, {0.74, 0.57, 0.37}},
			{"R1", -13 * mm, -10 * mm, 0.6 * mm, {0.16, 0.20, 0.23}},
			{"R2", -13 * mm, -13 * mm, 0.6 * mm, {0.16, 0.20, 0.23}},
			{"R3", 23 * mm, 4 * mm, 0.6 * mm, {0.16, 0.20, 0.23}},
		};
		for (const auto& part : parts) {
			const G4String name = part.name;
			const G4double z = kBoardTop - part.thickness / 2;
			PlaceBox(board, name, materials.ceramic, {2 * mm, 1.6 * mm, part.thickness},
			         {part.x, part.y, z}, part.colour);
			for (G4int side : {-1, 1}) {
				PlaceBox(board, name + "_terminal", materials.solder, {0.6 * mm, 1.6 * mm, part.thickness},
				         {part.x + side * 1.3 * mm, part.y, z}, kSolderColour);
			}
		}
	}

	void PlaceConnector(G4LogicalVolume* board, const BoardMaterials& materials)
	{
		const G4Colour housing(0.78, 0.75, 0.63);
		const G4double x = -28 * mm;
		const G4double y = 1 * mm;
		const G4double floor = kBoardTop - kConnectorBase;
		const G4double wallZ = floor - kConnectorWalls / 2;
		PlaceBox(board, "J1_base", materials.connector, {7 * mm, 20 * mm, kConnectorBase},
		         {x, y, kBoardTop - kConnectorBase / 2}, housing);
		for (G4int side : {-1, 1}) {
			PlaceBox(board, "J1_rail", materials.connector, {1 * mm, 20 * mm, kConnectorWalls},
			         {x + side * 3 * mm, y, wallZ}, housing);
			PlaceBox(board, "J1_end", materials.connector, {5 * mm, 1 * mm, kConnectorWalls},
			         {x, y + side * 9.5 * mm, wallZ}, housing);
		}
		for (G4int pin = 0; pin < 7; ++pin) {
			PlaceBox(board, "J1_pin", materials.copper, {0.75 * mm, 0.75 * mm, 1.6 * mm},
			         {x, y + (pin - 3) * 2.5 * mm, floor - 0.8 * mm}, kCopperColour, pin);
		}
	}
}

G4double ElectronicsBoard::FrontZ()
{
	return kBoardTop - kConnectorBase - kConnectorWalls;
}

G4ThreeVector ElectronicsBoard::BeamTarget(const G4String& device)
{
	if (device == "board") {
		return {};
	}
	for (const auto& part : kPackages) {
		if (part.cellRows > 0 && device == part.name) {
			return part.position;
		}
	}
	throw std::invalid_argument("--beam-target must be board, mcu, or memory.");
}

std::vector<G4LogicalVolume*> ElectronicsBoard::Place(G4LogicalVolume* world,
                                                     const G4ThreeVector& position)
{
	const auto materials = BuildMaterials();
	auto* envelopeSolid = new G4Box("pcbAssembly", kWidth / 2, kHeight / 2, -FrontZ());
	auto* envelope = new G4LogicalVolume(envelopeSolid, world->GetMaterial(), "pcbAssembly");
	envelope->SetVisAttributes(G4VisAttributes::GetInvisible());
	// Build in board coordinates, with the origin at the center of the laminate.
	// The vacuum assembly is only a grouping volume for transport and visualization.
	new G4PVPlacement(nullptr, position, envelope, "pcbAssembly", world, false, 0, true);
	PlaceStack(envelope, materials);
	PlaceConnector(envelope, materials);
	PlacePassives(envelope, materials);
	std::vector<G4LogicalVolume*> cells;
	for (const auto& part : kPackages) {
		auto* die = PlacePackage(envelope, materials, part);
		if (part.cellRows > 0) {
			cells.push_back(PlaceSensitiveCells(die, part, static_cast<G4int>(cells.size())));
		}
	}
	return cells;
}
