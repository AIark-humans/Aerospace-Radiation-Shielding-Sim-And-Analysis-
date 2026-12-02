#include "SteppingAction.h"

#include "G4Event.hh"
#include "G4RunManager.hh"
#include "G4Step.hh"
#include "G4Track.hh"
#include "G4VPhysicalVolume.hh"

#include "TransportScoring.h"
#include "construction.h"

#include <cmath>

namespace {
	bool IsShieldVolume(const G4VPhysicalVolume* volume)
	{
		return volume != nullptr && volume->GetName() == kShieldVolumeName;
	}

	bool StopsHere(const G4Track& track, const G4StepPoint& post)
	{
		const auto status = track.GetTrackStatus();
		return status == fStopButAlive || status == fStopAndKill
			|| status == fKillTrackAndSecondaries || post.GetKineticEnergy() <= 0.0;
	}
}

SteppingAction::SteppingAction(const DetectorConstruction& detector, TransportScoring& transport)
	: fDetector(detector), fTransport(transport)
{}

void SteppingAction::UserSteppingAction(const G4Step* step)
{
	if (step == nullptr) {
		return;
	}
	const auto* pre = step->GetPreStepPoint();
	const auto* post = step->GetPostStepPoint();
	const auto* track = step->GetTrack();
	if (pre == nullptr || post == nullptr || track == nullptr
	    || !IsShieldVolume(pre->GetPhysicalVolume())) {
		return;
	}

	const auto* event = G4RunManager::GetRunManager()->GetCurrentEvent();
	const auto* particle = track->GetDefinition();
	if (event == nullptr || particle == nullptr) {
		return;
	}
	const auto eventId = event->GetEventID();
	const bool primaryProton = track->GetParentID() == 0 && particle->GetParticleName() == "proton";
	const bool atBoundary = post->GetStepStatus() == fGeomBoundary;

	if (primaryProton) {
		fTransport.RecordPrimaryShieldStep(eventId, *step);
		if (!atBoundary && StopsHere(*track, *post)) {
			fTransport.RecordPrimaryStopped(eventId, track->GetTrackID(), post->GetPosition().z());
		}
	}

	// The boundary between two shield layers is inside the shield.
	if (!atBoundary || IsShieldVolume(post->GetPhysicalVolume())) {
		return;
	}

	constexpr G4double boundaryTolerance = 1.0e-6 * mm;
	const auto distanceFromDownstreamFace = std::abs(post->GetPosition().z() - fDetector.DownstreamShieldFaceZ());
	if (distanceFromDownstreamFace <= boundaryTolerance && track->GetMomentumDirection().z() > 0.0) {
		fTransport.RecordDownstreamCrossing(eventId, *track, post->GetKineticEnergy());
	} else if (primaryProton) {
		fTransport.RecordPrimaryOtherExit(eventId, track->GetTrackID());
	}
}
