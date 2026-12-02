#ifndef STEPPING_ACTION_H
#define STEPPING_ACTION_H

#include "G4UserSteppingAction.hh"

class DetectorConstruction;
class G4Step;
class TransportScoring;

class SteppingAction : public G4UserSteppingAction {
public:
	SteppingAction(const DetectorConstruction& detector, TransportScoring& transport);

	void UserSteppingAction(const G4Step* step) override;

private:
	const DetectorConstruction& fDetector;
	TransportScoring& fTransport;
};

#endif
