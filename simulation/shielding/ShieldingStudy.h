#pragma once

#include "G4String.hh"
#include "G4Types.hh"

class DetectorConstruction;
class G4RunManager;
class TransportScoring;
struct SimulationConfig;

enum class LayerOrder { SingleSlab, PdmsFirst, HdpeFirst };

struct AdditiveConfiguration {
	G4String id;
	G4String type;
	G4String material;
	G4double pdmsMassFraction;
	G4double hdpeMassFraction;
	G4double waterMassFraction;
	LayerOrder layerOrder = LayerOrder::SingleSlab;
};

void RunShieldingStudy(G4RunManager& runManager, DetectorConstruction& detector,
                       const TransportScoring& transport, SimulationConfig& config);
