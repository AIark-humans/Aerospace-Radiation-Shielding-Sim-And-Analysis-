#ifndef ELECTRONICS_BOARD_H
#define ELECTRONICS_BOARD_H

#include "G4ThreeVector.hh"
#include "G4String.hh"
#include "G4Types.hh"

#include <array>
#include <vector>

class G4LogicalVolume;

namespace ElectronicsBoard {
	inline constexpr std::array<const char*, 2> kDigitalDevices = {"mcu", "memory"};

	G4double FrontZ();
	G4ThreeVector BeamTarget(const G4String& device);
	// Each returned volume is the sensitive silicon repeated within one device.
	std::vector<G4LogicalVolume*> Place(G4LogicalVolume* world, const G4ThreeVector& position);
}

#endif
