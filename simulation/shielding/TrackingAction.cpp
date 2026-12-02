#include "TrackingAction.h"

#include "G4Event.hh"
#include "G4ParticleDefinition.hh"
#include "G4RunManager.hh"
#include "G4Track.hh"

#include "TransportScoring.h"

TrackingAction::TrackingAction(TransportScoring& transport) : fTransport(transport)
{}

void TrackingAction::PostUserTrackingAction(const G4Track* track)
{
	if (track == nullptr || track->GetParentID() != 0) {
		return;
	}
	const auto* particle = track->GetDefinition();
	if (particle == nullptr || particle->GetParticleName() != "proton") {
		return;
	}
	const auto* event = G4RunManager::GetRunManager()->GetCurrentEvent();
	if (event != nullptr) {
		fTransport.FinalizePrimaryTrack(event->GetEventID(), *track);
	}
}
