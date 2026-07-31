#include "ActionInitialization.hh"
#include "PrimaryGeneratorAction.hh"
#include "RunAction.hh"
#include "EventAction.hh"
#include "SteppingAction.hh"

#include "G4Threading.hh"

ActionInitialization::ActionInitialization(RunAction* masterRunAction)
  : fMasterRunAction(masterRunAction)
{}

void ActionInitialization::BuildForMaster() const
{
  // Only invoked in MT mode, on the master thread.
  SetUserAction(fMasterRunAction);
}

void ActionInitialization::Build() const
{
  auto* primaryGenerator = new PrimaryGeneratorAction();
  SetUserAction(primaryGenerator);

  // In MT mode this runs once per worker thread and must create an
  // independent RunAction (own G4Accumulable registrations on that
  // thread). In serial mode this runs once, on the only thread there is,
  // so we reuse the RunAction main() already built.
  RunAction* runAction = G4Threading::IsMultithreadedApplication()
                              ? new RunAction()
                              : fMasterRunAction;
  SetUserAction(runAction);

  auto* eventAction = new EventAction(runAction);
  SetUserAction(eventAction);

  SetUserAction(new SteppingAction(eventAction));
}
