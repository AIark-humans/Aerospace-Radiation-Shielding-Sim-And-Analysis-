#include "action.hh"
#include "generator.hh"

ActionInitialization::ActionInitialization(const SimulationConfig& config)
    : fConfig(config)
{}

void ActionInitialization::Build() const
{
    SetUserAction(new PrimaryGenerator(fConfig));
}
