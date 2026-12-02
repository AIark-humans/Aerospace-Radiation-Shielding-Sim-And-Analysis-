#pragma once

#include "G4Types.hh"

#include <fstream>

class TransportScoring;
class UpsetDetector;
struct AdditiveConfiguration;
struct SimulationConfig;

class SweepCsv {
public:
	explicit SweepCsv(const SimulationConfig& config);

	void WriteCase(G4double arealDensity, const AdditiveConfiguration* formulation,
	               const UpsetDetector& scorer, const TransportScoring& transport);
	void Close();

private:
	const SimulationConfig& fConfig;
	std::ofstream fSummary;
	std::ofstream fCandidates;
	std::ofstream fParticleTypes;
	std::ofstream fTracks;
};
