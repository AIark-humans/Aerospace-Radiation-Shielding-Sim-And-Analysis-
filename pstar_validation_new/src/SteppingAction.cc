#include "SteppingAction.hh"
#include "EventAction.hh"

#include "G4Step.hh"
#include "G4Track.hh"
#include "G4VPhysicalVolume.hh"
#include "G4SystemOfUnits.hh"

namespace {
constexpr const char* kSlabName = "Slab";

bool IsSlab(const G4VPhysicalVolume* vol)
{
  return vol != nullptr && vol->GetName() == kSlabName;
}
} // namespace

SteppingAction::SteppingAction(EventAction* eventAction)
  : fEventAction(eventAction)
{}

void SteppingAction::UserSteppingAction(const G4Step* step)
{
  G4Track* track = step->GetTrack();

  const G4VPhysicalVolume* preVol = step->GetPreStepPoint()->GetPhysicalVolume();
  const G4VPhysicalVolume* postVol = step->GetPostStepPoint()->GetPhysicalVolume();

  const bool preInSlab = IsSlab(preVol);
  const bool postInSlab = IsSlab(postVol);

  // Energy deposited by ANY track (primary or secondary) while inside the
  // slab contributes to the event's total energy deposit. A step is
  // attributed to the slab if it started there.
  if (preInSlab) {
    const G4double edep = step->GetTotalEnergyDeposit();
    if (edep > 0.0) {
      fEventAction->AddEdep(edep);
    }
  }

  // Everything below concerns only the primary proton.
  if (track->GetTrackID() != 1) return;

  if (preInSlab) {
    fEventAction->AddTrackLength(step->GetStepLength());
  }

  // First entry into the slab (world/vacuum -> slab boundary crossing).
  if (!preInSlab && postInSlab) {
    fEventAction->RecordEntry(step->GetPostStepPoint()->GetKineticEnergy());
  }

  // First exit from the slab (slab -> world boundary crossing).
  if (preInSlab && !postInSlab) {
    fEventAction->RecordExit(step->GetPostStepPoint()->GetKineticEnergy());
  }

  // Primary killed while still inside the slab: either it ranged out
  // (thickness too large relative to the proton's residual range) or it
  // was consumed by a nuclear inelastic interaction. Either way this
  // event is not usable as a transmission measurement for dE/dx.
  if (preInSlab && postInSlab && track->GetTrackStatus() == fStopAndKill) {
    fEventAction->RecordStoppedInSlab();
  }
}
