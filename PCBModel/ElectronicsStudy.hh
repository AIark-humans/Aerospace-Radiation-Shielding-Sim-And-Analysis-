#ifndef ELECTRONICS_STUDY_H
#define ELECTRONICS_STUDY_H

class DetectorConstruction;
class G4RunManager;
struct SimulationConfig;

void ConfigureElectronics(SimulationConfig& config);
void RunElectronicsStudy(G4RunManager& runManager, DetectorConstruction& detector,
                         SimulationConfig& config);

#endif
