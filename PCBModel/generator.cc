#include "generator.hh"
#include "SimulationConfig.hh"

#include "G4Event.hh"
#include "G4ParticleGun.hh"
#include "G4Proton.hh"
#include "Randomize.hh"

#include <cmath>
#include <cstdint>
#include <random>

PrimaryGenerator::PrimaryGenerator(const SimulationConfig& config)
    : fConfig(config), fParticleGun(std::make_unique<G4ParticleGun>(1))
{}

PrimaryGenerator::~PrimaryGenerator() = default;

void PrimaryGenerator::GeneratePrimaries(G4Event* event)
{
    // Use the same initial stream for each event in both shield scenarios and in replay.
    const auto baseSeed = static_cast<std::uint64_t>(fConfig.run.randomSeed);
    const auto eventId = fConfig.electronics.HistoryId(event->GetEventID());
    std::seed_seq input{static_cast<std::uint32_t>(baseSeed), static_cast<std::uint32_t>(baseSeed >> 32),
                        static_cast<std::uint32_t>(eventId)};
    std::uint32_t eventSeed = 0;
    input.generate(&eventSeed, &eventSeed + 1);
    G4Random::setTheSeed(1 + static_cast<long>(eventSeed % 900000000u));

    fParticleGun->SetParticleDefinition(G4Proton::Proton());
    fParticleGun->SetParticleEnergy(fConfig.beam.energy);
    fParticleGun->SetParticleMomentumDirection({0, 0, 1});
    fParticleGun->SetParticlePosition(SampleBeamPosition());
    fParticleGun->GeneratePrimaryVertex(event);
}

G4ThreeVector PrimaryGenerator::SampleBeamPosition() const
{
    const auto& beam = fConfig.beam;
    if (beam.sampleShieldFace) {
        const auto x = (G4UniformRand() - 0.5) * fConfig.shield.width;
        const auto y = (G4UniformRand() - 0.5) * fConfig.shield.height;
        return beam.position + G4ThreeVector(x, y, 0);
    }
    if (beam.radius == 0.0) {
        return beam.position;
    }
    const auto radius = beam.radius * std::sqrt(G4UniformRand());
    const auto phi = 2.0 * CLHEP::pi * G4UniformRand();
    return beam.position + G4ThreeVector(-radius * std::cos(phi), -radius * std::sin(phi), 0);
}
