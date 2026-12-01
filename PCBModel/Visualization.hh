#ifndef VISUALIZATION_H
#define VISUALIZATION_H

class G4RunManager;
struct SimulationConfig;

void RunVisualization(G4RunManager& runManager, char* executable, const SimulationConfig& config);

#endif
