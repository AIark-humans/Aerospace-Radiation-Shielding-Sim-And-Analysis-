#ifndef EVENT_ACTION_HH
#define EVENT_ACTION_HH

#include "G4UserEventAction.hh"
#include "globals.hh"

class RunAction;
class G4Event;

class EventAction : public G4UserEventAction
{
public:
  explicit EventAction(RunAction* runAction);
  ~EventAction() override = default;

  void BeginOfEventAction(const G4Event* event) override;
  void EndOfEventAction(const G4Event* event) override;

  void RecordEntry(G4double initialKE);
  void RecordExit(G4double finalKE);
  void RecordStoppedInSlab();
  void AddEdep(G4double edep);
  void AddTrackLength(G4double length);

private:
  RunAction* fRunAction = nullptr;

  G4double fInitialKE = 0.0;
  G4double fFinalKE = 0.0;
  G4double fEdepInSlab = 0.0;
  G4double fTrackLengthInSlab = 0.0;

  G4bool fEntered = false;
  G4bool fExited = false;
  G4bool fStoppedInSlab = false;
};

#endif
