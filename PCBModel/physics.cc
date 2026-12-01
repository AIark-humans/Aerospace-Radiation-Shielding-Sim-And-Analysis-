#include "physics.hh"

#include "G4EmStandardPhysics_option4.hh"
#include "G4ProductionCutsTable.hh"
#include "G4SystemOfUnits.hh"

PhysicsList::PhysicsList() : QBBC(0)
{
    ReplacePhysics(new G4EmStandardPhysics_option4(0));
    G4ProductionCutsTable::GetProductionCutsTable()->SetEnergyRange(100 * eV, 100 * TeV);
    SetDefaultCutValue(10 * um);
}
