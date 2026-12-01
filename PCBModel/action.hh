#ifndef MATERIAL_TEST_ACTION_HH
#define MATERIAL_TEST_ACTION_HH

#include "G4VUserActionInitialization.hh"

struct SimulationConfig;

class ActionInitialization : public G4VUserActionInitialization {
public:
    explicit ActionInitialization(const SimulationConfig& config);
    void Build() const override;

private:
    const SimulationConfig& fConfig;
};

#endif
