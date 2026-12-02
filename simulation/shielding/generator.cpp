#include "generator.h"

#include "G4Event.hh"
#include "G4ParticleDefinition.hh"
#include "G4ParticleTable.hh"
#include "G4SystemOfUnits.hh"
#include "Randomize.hh"

#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>

namespace {
	void SeedHistory(long runSeed, G4int historyId)
	{
		const auto seed = static_cast<std::uint64_t>(runSeed);
		std::seed_seq sequence{static_cast<std::uint32_t>(seed), static_cast<std::uint32_t>(seed >> 32),
		                       static_cast<std::uint32_t>(historyId)};
		std::uint32_t historySeed = 0;
		sequence.generate(&historySeed, &historySeed + 1);
		G4Random::setTheSeed(1 + static_cast<long>(historySeed % 900000000u));
	}
}

PrimaryGenerator::PrimaryGenerator(const SimulationConfig& config)
	: fConfig(config), fGun(1)
{}

void PrimaryGenerator::GeneratePrimaries(G4Event* event)
{
	// The run seed and history ID reproduce the random stream. Keep the beam
	// footprint and source position the same to reproduce the launch point.
	const auto historyId = fConfig.electronics.HistoryId(event->GetEventID());
	SeedHistory(fConfig.run.randomSeed, historyId);
	ConfigureParticleGun();
	fGun.SetParticlePosition(SampleBeamPosition());
	fGun.GeneratePrimaryVertex(event);
}

G4ThreeVector PrimaryGenerator::SampleBeamPosition() const
{
	const auto& beam = fConfig.beam;
	if (beam.sampleShieldFace) {
		const auto x = (G4UniformRand() - 0.5) * fConfig.shield.width;
		const auto y = (G4UniformRand() - 0.5) * fConfig.shield.height;
		return beam.position + G4ThreeVector(x, y, 0.0);
	}
	if (beam.radius <= 0.0) {
		return beam.position;
	}

	// Sample a disk perpendicular to the beam axis. sqrt keeps the sampling uniform over area.
	const auto direction = beam.direction.unit();
	const G4ThreeVector zAxis(0, 0, 1);
	const auto reference = std::abs(direction.dot(zAxis)) < 0.99 ? zAxis : G4ThreeVector(0, 1, 0);
	const auto axis1 = direction.cross(reference).unit();
	const auto axis2 = direction.cross(axis1).unit();
	const auto radius = beam.radius * std::sqrt(G4UniformRand());
	const auto angle = 2.0 * CLHEP::pi * G4UniformRand();
	return beam.position + radius * std::cos(angle) * axis1 + radius * std::sin(angle) * axis2;
}

void PrimaryGenerator::ConfigureParticleGun()
{
	const auto& beam = fConfig.beam;
	const G4String particleName = beam.particleType == "electron" ? G4String("e-") : beam.particleType;
	auto* particle = G4ParticleTable::GetParticleTable()->FindParticle(particleName);
	if (particle == nullptr) {
		throw std::runtime_error("Unknown particle type requested: " + std::string(beam.particleType));
	}

	fGun.SetParticleDefinition(particle);
	fGun.SetParticleEnergy(beam.energy);
	fGun.SetParticleMomentumDirection(beam.direction.unit());
}
