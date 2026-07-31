#include "RunAction.hh"

#include "G4AccumulableManager.hh"
#include "G4Run.hh"
#include "G4RunManager.hh"
#include "G4SystemOfUnits.hh"

#include <cmath>

RunAction::RunAction() : G4UserRunAction()
{
  G4AccumulableManager* mgr = G4AccumulableManager::Instance();
  mgr->RegisterAccumulable(fSumDeltaE);
  mgr->RegisterAccumulable(fSumDeltaE2);
  mgr->RegisterAccumulable(fSumEdep);
  mgr->RegisterAccumulable(fSumTrackLength);
  mgr->RegisterAccumulable(fNEvents);
  mgr->RegisterAccumulable(fNStopped);
  mgr->RegisterAccumulable(fSumRange);
  mgr->RegisterAccumulable(fSumRange2);
}

void RunAction::BeginOfRunAction(const G4Run* /*run*/)
{
  G4AccumulableManager::Instance()->Reset();
  fResult = RunResult{};
}

void RunAction::AddValidEvent(G4double deltaE_MeV, G4double edep_MeV,
                               G4double trackLength_mm)
{
  fSumDeltaE += deltaE_MeV;
  fSumDeltaE2 += deltaE_MeV * deltaE_MeV;
  fSumEdep += edep_MeV;
  fSumTrackLength += trackLength_mm;
  fNEvents += 1;
}

void RunAction::AddStoppedEvent(G4double rangeLength_mm)
{
  fNStopped += 1;
  fSumRange += rangeLength_mm;
  fSumRange2 += rangeLength_mm * rangeLength_mm;
}

void RunAction::EndOfRunAction(const G4Run* /*run*/)
{
  G4AccumulableManager::Instance()->Merge();

  if (!IsMaster()) return;

  const G4int n = fNEvents.GetValue();
  const G4int nStopped = fNStopped.GetValue();

  fResult.nEvents = n;
  fResult.nStopped = nStopped;
  fResult.stoppedFraction =
      (n + nStopped) > 0
          ? static_cast<G4double>(nStopped) / static_cast<G4double>(n + nStopped)
          : 0.0;

  if (n > 0) {
    const G4double sum = fSumDeltaE.GetValue();
    const G4double sum2 = fSumDeltaE2.GetValue();
    const G4double mean = sum / n;
    // Population variance; guard against tiny negative values from
    // floating point cancellation when n is small and spread is small.
    G4double variance = sum2 / n - mean * mean;
    if (variance < 0.0) variance = 0.0;

    fResult.meanDeltaE_MeV = mean;
    fResult.stdDevDeltaE_MeV = std::sqrt(variance);
    fResult.meanEdep_MeV = fSumEdep.GetValue() / n;
    fResult.meanTrackLength_mm = fSumTrackLength.GetValue() / n;
  }

  if (nStopped > 0) {
    const G4double sumR = fSumRange.GetValue();
    const G4double sumR2 = fSumRange2.GetValue();
    const G4double meanR = sumR / nStopped;
    G4double varianceR = sumR2 / nStopped - meanR * meanR;
    if (varianceR < 0.0) varianceR = 0.0;

    fResult.meanRange_mm = meanR;
    fResult.stdDevRange_mm = std::sqrt(varianceR);
  }
}
