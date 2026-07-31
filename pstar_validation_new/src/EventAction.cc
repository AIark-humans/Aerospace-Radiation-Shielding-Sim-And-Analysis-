#include "EventAction.hh"
#include "RunAction.hh"

#include "G4Event.hh"
#include "G4SystemOfUnits.hh"

EventAction::EventAction(RunAction* runAction) : fRunAction(runAction) {}

void EventAction::BeginOfEventAction(const G4Event* /*event*/)
{
  fInitialKE = 0.0;
  fFinalKE = 0.0;
  fEdepInSlab = 0.0;
  fTrackLengthInSlab = 0.0;
  fEntered = false;
  fExited = false;
  fStoppedInSlab = false;
}

void EventAction::RecordEntry(G4double initialKE)
{
  if (fEntered) return; // keep the first crossing only
  fInitialKE = initialKE;
  fEntered = true;
}

void EventAction::RecordExit(G4double finalKE)
{
  if (fExited) return; // keep the first crossing only
  fFinalKE = finalKE;
  fExited = true;
}

void EventAction::RecordStoppedInSlab()
{
  fStoppedInSlab = true;
  fFinalKE = 0.0;
}

void EventAction::AddEdep(G4double edep)
{
  fEdepInSlab += edep;
}

void EventAction::AddTrackLength(G4double length)
{
  fTrackLengthInSlab += length;
}

void EventAction::EndOfEventAction(const G4Event* /*event*/)
{
  if (!fEntered) {
    // Primary never reached the slab (should not happen with this
    // geometry/beam setup) -- nothing to record.
    return;
  }

  if (fStoppedInSlab) {
    // fTrackLengthInSlab already holds the full path length the primary
    // traveled inside the slab, up to and including the step that killed
    // it -- SteppingAction accumulates it before checking the stop
    // condition -- so this is the simulated, CSDA-analogous range for
    // this event.
    //
    // Caveat: "stopped" here just means fStopAndKill on the primary. It
    // does not distinguish a proton that stopped by ionization (the
    // process CSDA range assumes exclusively) from one consumed by a
    // nuclear inelastic reaction. The latter is a small effect at these
    // energies but not exactly zero, so the resulting mean range carries
    // a slight low bias relative to the pure-electromagnetic PSTAR
    // definition -- worth a sentence in the paper, not a blocker.
    fRunAction->AddStoppedEvent(fTrackLengthInSlab / mm);
    return;
  }

  if (!fExited) {
    // Entered but the run ended (or track was otherwise lost) without an
    // exit or stop being registered -- treat conservatively as unusable.
    return;
  }

  const G4double deltaE = (fInitialKE - fFinalKE) / MeV;
  fRunAction->AddValidEvent(deltaE, fEdepInSlab / MeV, fTrackLengthInSlab / mm);
}
