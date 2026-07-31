#ifndef RUN_ACTION_HH
#define RUN_ACTION_HH

#include "G4UserRunAction.hh"
#include "G4Accumulable.hh"
#include "globals.hh"

class G4Run;

struct RunResult
{
  G4int nEvents = 0;              // valid transmission (exit) events
  G4int nStopped = 0;             // primaries that stopped inside the slab
  G4double stoppedFraction = 0.0; // nStopped / (nEvents + nStopped)

  // Thin-target (transmission) statistics -- used for stopping power.
  G4double meanDeltaE_MeV = 0.0;
  G4double stdDevDeltaE_MeV = 0.0;
  G4double meanEdep_MeV = 0.0;
  G4double meanTrackLength_mm = 0.0;

  // Thick-target (full-stop) statistics -- used for CSDA range.
  // Populated from events where the primary stopped inside the slab;
  // left at 0 and meaningless if nStopped == 0.
  G4double meanRange_mm = 0.0;
  G4double stdDevRange_mm = 0.0;
};

class RunAction : public G4UserRunAction
{
public:
  RunAction();
  ~RunAction() override = default;

  void BeginOfRunAction(const G4Run* run) override;
  void EndOfRunAction(const G4Run* run) override;

  void AddValidEvent(G4double deltaE_MeV, G4double edep_MeV,
                      G4double trackLength_mm);

  // rangeLength_mm: total path length (arc length, including any
  // multiple-scattering deflection) the primary traveled inside the slab
  // before being killed there. This is the simulated, CSDA-analogous
  // range for that event -- see the caveat in EventAction.cc about
  // nuclear-inelastic absorption vs. pure ionization stopping.
  void AddStoppedEvent(G4double rangeLength_mm);

  const RunResult& GetResult() const { return fResult; }

private:
  G4Accumulable<G4double> fSumDeltaE{0.0};
  G4Accumulable<G4double> fSumDeltaE2{0.0};
  G4Accumulable<G4double> fSumEdep{0.0};
  G4Accumulable<G4double> fSumTrackLength{0.0};
  G4Accumulable<G4int> fNEvents{0};
  G4Accumulable<G4int> fNStopped{0};

  G4Accumulable<G4double> fSumRange{0.0};
  G4Accumulable<G4double> fSumRange2{0.0};

  RunResult fResult;
};

#endif
