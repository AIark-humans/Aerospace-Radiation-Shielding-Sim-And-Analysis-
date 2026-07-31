#ifndef ACTION_INITIALIZATION_HH
#define ACTION_INITIALIZATION_HH

#include "G4VUserActionInitialization.hh"

class RunAction;

class ActionInitialization : public G4VUserActionInitialization
{
public:
  explicit ActionInitialization(RunAction* masterRunAction);
  ~ActionInitialization() override = default;

  void BuildForMaster() const override;
  void Build() const override;

private:
  RunAction* fMasterRunAction = nullptr;
};

#endif
