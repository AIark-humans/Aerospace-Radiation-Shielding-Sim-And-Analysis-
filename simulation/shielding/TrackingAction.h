#ifndef TRACKING_ACTION_H
#define TRACKING_ACTION_H

#include "G4UserTrackingAction.hh"

class G4Track;
class TransportScoring;

class TrackingAction : public G4UserTrackingAction {
public:
	explicit TrackingAction(TransportScoring& transport);

	void PostUserTrackingAction(const G4Track* track) override;

private:
	TransportScoring& fTransport;
};

#endif
