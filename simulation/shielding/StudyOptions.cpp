#include "StudyOptions.h"

#include "ElectronicsBoard.h"
#include "G4GeometryTolerance.hh"
#include "SimulationConfig.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace {
	constexpr std::pair<Study, const char*> kStudyNames[] = {
		{Study::Sweep, "sweep"},
		{Study::Reference, "reference"},
		{Study::Additives, "additives"},
		{Study::Stopping, "stopping"},
		{Study::Electronics, "electronics"},
	};

	struct CommandLineOptions {
		std::string studyName;
		std::optional<G4double> energyMeV;
		std::optional<G4double> sweepDensity;
		std::optional<G4String> sweepMaterial;
		std::optional<G4String> shieldMaterial;
		std::optional<G4double> shieldThickness;
		std::optional<G4double> beamRadius;
		bool stoppingRangeSpecified = false;
		bool configurationSpecified = false;
	};

	Study ParseStudy(const std::string& name)
	{
		for (const auto& [study, label] : kStudyNames) {
			if (name == label) {
				return study;
			}
		}
		throw std::invalid_argument("--study must be sweep, reference, additives, stopping, or electronics.");
	}

	G4String MaterialName(const std::string& name)
	{
		return name == "PDMS" ? "Silicone" : name;
	}

	G4double ReadFiniteNumber(const std::string& option, const std::string& value)
	{
		std::size_t parsed = 0;
		try {
			const auto number = std::stod(value, &parsed);
			if (parsed == value.size() && std::isfinite(number)) {
				return number;
			}
		} catch (const std::logic_error&) {
		}
		throw std::invalid_argument(option + " requires a finite number.");
	}

	long ReadInteger(const std::string& option, const std::string& value, long min, long max)
	{
		std::size_t parsed = 0;
		try {
			const auto number = std::stol(value, &parsed);
			if (parsed == value.size() && number >= min && number <= max) {
				return number;
			}
		} catch (const std::logic_error&) {
		}
		throw std::invalid_argument(option + " requires an integer in the supported range.");
	}

	void PrintHelp(const char* executable)
	{
		std::cout
			<< "Usage: " << executable << " [--study sweep|reference|additives|stopping|electronics]\n"
			<< "All studies use the same PCB. Use --events N (default 10000), --seed N,\n"
			<< "--output FILE, --energy MEV, --shield-gap-mm MM, --beam-target board|mcu|memory,\n"
			<< "--beam-radius-mm MM, --critical-charge-fc FC or --collection-window-ps PS.\n"
			<< "Sweep: --material HDPE|PDMS|Polyimide|TPU, --areal-density G_CM2.\n"
			<< "Reference and additives: omit --energy for all 12 HDPE reference points.\n"
			<< "Additives and stopping: --configuration pdms_hdpe_composite|hydrated_pdms|\n"
			<< "  pdms_hdpe_layers_pdms_first|pdms_hdpe_layers_hdpe_first, --fraction MASS_FRACTION.\n"
			<< "Additives: --configuration-id ID selects one formulation.\n"
			<< "Stopping: --energy MEV, --min-areal-density G_CM2, --max-areal-density G_CM2.\n"
			<< "Electronics: --shield-material MATERIAL, --shield-thickness-mm MM,\n"
			<< "  --replay-event ID, --replay-scenario unshielded|shielded.\n"
			<< "Visualization: --vis or --vis-macro FILE.\n";
	}

	void ValidateOptionsForStudy(const SimulationConfig& config, const CommandLineOptions& options)
	{
		const auto study = config.run.study;
		const auto& electronics = config.electronics;
		if (study != Study::Sweep && (options.sweepMaterial || options.sweepDensity)) {
			throw std::invalid_argument("--material and --areal-density select a material sweep point.");
		}
		if (study != Study::Electronics && (options.shieldMaterial || options.shieldThickness
		    || electronics.Replaying() || !electronics.replayScenario.empty())) {
			throw std::invalid_argument("Explicit shield thickness, shield material and replay require --study electronics.");
		}
		if (study != Study::Stopping && options.stoppingRangeSpecified) {
			throw std::invalid_argument("--min-areal-density and --max-areal-density require --study stopping.");
		}
		if (study != Study::Stopping && study != Study::Additives && options.configurationSpecified) {
			throw std::invalid_argument("--configuration and --fraction require the additive or stopping study.");
		}
		if (study != Study::Additives && !config.run.additiveConfigurationId.empty()) {
			throw std::invalid_argument("--configuration-id requires the additive study.");
		}
	}

	void ConfigureStudy(SimulationConfig& config, const CommandLineOptions& options)
	{
		auto& run = config.run;
		const auto& energyMeV = options.energyMeV;
		const auto energy = energyMeV.value_or(0.0);
		switch (run.study) {
		case Study::Sweep:
			run.sweepMaterial = options.sweepMaterial.value_or(run.sweepMaterial);
			if (run.sweepMaterial != "HDPE" && run.sweepMaterial != "Silicone"
			    && run.sweepMaterial != "Polyimide" && run.sweepMaterial != "TPU") {
				throw std::invalid_argument("Unknown sweep material: " + std::string(run.sweepMaterial));
			}
			if (energyMeV && (energy < 5.0 || energy > 100.0)) {
				throw std::invalid_argument("--energy must be in the 5 to 100 MeV sweep range.");
			}
			if (options.sweepDensity) {
				const auto density = *options.sweepDensity;
				if (density < 0.1 || density > 3.5) {
					throw std::invalid_argument("--areal-density must be in the 0.1 to 3.5 g/cm^2 sweep range.");
				}
				run.sweepArealDensity = density * g / cm2;
			}
			config.shield.material = run.sweepMaterial;
			break;
		case Study::Electronics:
			config.shield.material = options.shieldMaterial.value_or("G4_Al");
			config.shield.thickness = options.shieldThickness.value_or(3 * mm);
			break;
		case Study::Stopping:
			if (!run.additiveMassFraction || energy < 20.0 || energy > 75.0) {
				throw std::invalid_argument("Stopping requires --fraction and --energy from 20 to 75 MeV.");
			}
			if (run.stoppingMinArealDensity < 0.1
			    || run.stoppingMaxArealDensity < run.stoppingMinArealDensity
			    || run.stoppingMaxArealDensity >= std::numeric_limits<G4int>::max() / 10.0) {
				throw std::invalid_argument("Invalid stopping areal-density range.");
			}
			break;
		case Study::Reference:
		case Study::Additives:
			if (energyMeV && (energy < 20.0 || energy > 75.0 || std::fmod(energy, 5.0) != 0.0)) {
				throw std::invalid_argument("Select a reference energy between 20 and 75 MeV in 5 MeV steps.");
			}
			break;
		}
		if (energyMeV) {
			run.selectedEnergy = energy * MeV;
		}
		if (run.outputCsvFilename.empty()) {
			run.outputCsvFilename = std::string("pcb_") + StudyName(run.study) + ".csv";
		}
	}

	void ConfigureBeam(SimulationConfig& config, const CommandLineOptions& options)
	{
		auto& beam = config.beam;
		const auto& shield = config.shield;
		const auto& target = config.electronics.beamTarget;
		const bool targetBoard = target == "board";
		beam.energy = options.energyMeV.value_or(40.0) * MeV;
		beam.sampleShieldFace = targetBoard && !options.beamRadius;
		beam.radius = options.beamRadius.value_or(targetBoard ? 0.0 : 0.5 * mm);
		beam.position = ElectronicsBoard::BeamTarget(target);

		// Keep the source fixed across a sweep. A control pair uses the same source
		// for its bare and shielded runs, 20 mm upstream of the configured shield.
		if (config.run.study == Study::Electronics) {
			beam.position.setZ(ElectronicsBoard::FrontZ() - shield.distanceToDetector - shield.thickness - 20 * mm);
		} else {
			beam.position.setZ(-20 * cm);
		}
		if (beam.energy <= 0.0 || beam.radius < 0.0) {
			throw std::invalid_argument("Electronics requires positive beam energy and a nonnegative beam radius.");
		}
		const auto halfWidth = beam.sampleShieldFace ? shield.width / 2 : beam.radius;
		const auto halfHeight = beam.sampleShieldFace ? shield.height / 2 : beam.radius;
		if (std::abs(beam.position.x()) + halfWidth >= kWorldHalfLength
		    || std::abs(beam.position.y()) + halfHeight >= kWorldHalfLength) {
			throw std::invalid_argument("The beam footprint must fit inside the simulated world.");
		}
		if (shield.thickness < 0.0 || shield.distanceToDetector < 0.0 || beam.position.z() <= -kWorldHalfLength) {
			throw std::invalid_argument("Shield thickness and gap must be nonnegative and leave the source inside the world.");
		}
		const auto minThickness = 2 * G4GeometryTolerance::GetInstance()->GetSurfaceTolerance();
		if (shield.thickness > 0.0 && shield.thickness < minThickness) {
			throw std::invalid_argument("Shield thickness is below Geant4's geometry tolerance.");
		}
	}

	void ValidateScoringAndReplay(const SimulationConfig& config)
	{
		const auto& electronics = config.electronics;
		if (electronics.criticalChargeFc <= 0.0 || electronics.collectionWindow <= 0.0) {
			throw std::invalid_argument("Critical charge and collection window must be positive.");
		}
		const auto& scenario = electronics.replayScenario;
		if (scenario.empty()) {
			return;
		}
		if (!electronics.Replaying()) {
			throw std::invalid_argument("--replay-scenario requires --replay-event.");
		}
		if (scenario != "unshielded" && scenario != "shielded") {
			throw std::invalid_argument("--replay-scenario must be unshielded or shielded.");
		}
		if (scenario == "shielded" && config.shield.thickness == 0.0) {
			throw std::invalid_argument("A shielded replay requires positive shield thickness.");
		}
	}
}

const char* StudyName(Study study)
{
	for (const auto& [mode, label] : kStudyNames) {
		if (mode == study) {
			return label;
		}
	}
	throw std::logic_error("Unknown study mode.");
}

bool ApplyCommandLineArguments(SimulationConfig& config, int argc, char* argv[], const char* defaultStudy)
{
	auto& run = config.run;
	CommandLineOptions options;
	options.studyName = defaultStudy;
	for (int index = 1; index < argc; ++index) {
		const std::string argument = argv[index];
		if (argument == "--help") {
			PrintHelp(argv[0]);
			return false;
		}
		if (argument == "--vis") {
			run.interactive = true;
			continue;
		}
		if (++index == argc || std::string(argv[index]).rfind("--", 0) == 0) {
			throw std::invalid_argument("Missing value for " + argument);
		}
		const std::string value = argv[index];
		if (argument == "--events") {
			run.numberOfEvents = static_cast<G4int>(
				ReadInteger(argument, value, 1, std::numeric_limits<G4int>::max()));
		} else if (argument == "--output" && !value.empty()) {
			run.outputCsvFilename = value;
		} else if (argument == "--seed") {
			run.randomSeed = ReadInteger(argument, value, 1, std::numeric_limits<long>::max());
		} else if (argument == "--study") {
			options.studyName = value;
		} else if (argument == "--material") {
			options.sweepMaterial = MaterialName(value);
		} else if (argument == "--configuration") {
			run.additiveConfiguration = value;
			options.configurationSpecified = true;
		} else if (argument == "--configuration-id" && !value.empty()) {
			run.additiveConfigurationId = value;
		} else if (argument == "--fraction") {
			run.additiveMassFraction = ReadFiniteNumber(argument, value);
			if (*run.additiveMassFraction <= 0.0 || *run.additiveMassFraction >= 1.0) {
				throw std::invalid_argument("--fraction must be greater than 0 and less than 1.");
			}
			options.configurationSpecified = true;
		} else if (argument == "--energy") {
			options.energyMeV = ReadFiniteNumber(argument, value);
			if (*options.energyMeV <= 0.0) {
				throw std::invalid_argument("--energy must be positive.");
			}
		} else if (argument == "--areal-density") {
			options.sweepDensity = ReadFiniteNumber(argument, value);
		} else if (argument == "--min-areal-density") {
			run.stoppingMinArealDensity = ReadFiniteNumber(argument, value);
			options.stoppingRangeSpecified = true;
		} else if (argument == "--max-areal-density") {
			run.stoppingMaxArealDensity = ReadFiniteNumber(argument, value);
			options.stoppingRangeSpecified = true;
		} else if (argument == "--shield-material") {
			options.shieldMaterial = MaterialName(value);
		} else if (argument == "--shield-thickness-mm") {
			options.shieldThickness = ReadFiniteNumber(argument, value) * mm;
		} else if (argument == "--shield-gap-mm") {
			config.shield.distanceToDetector = ReadFiniteNumber(argument, value) * mm;
		} else if (argument == "--beam-radius-mm") {
			options.beamRadius = ReadFiniteNumber(argument, value) * mm;
		} else if (argument == "--beam-target") {
			config.electronics.beamTarget = value;
		} else if (argument == "--critical-charge-fc") {
			config.electronics.criticalChargeFc = ReadFiniteNumber(argument, value);
		} else if (argument == "--collection-window-ps") {
			config.electronics.collectionWindow = ReadFiniteNumber(argument, value) * picosecond;
		} else if (argument == "--replay-event") {
			config.electronics.replayEvent = static_cast<G4int>(
				ReadInteger(argument, value, 0, std::numeric_limits<G4int>::max()));
		} else if (argument == "--replay-scenario" && !value.empty()) {
			config.electronics.replayScenario = value;
		} else if (argument == "--vis-macro" && !value.empty()) {
			run.visualizationMacro = value;
		} else {
			throw std::invalid_argument("Invalid command-line argument: " + argument);
		}
	}

	run.study = ParseStudy(options.studyName);
	ValidateOptionsForStudy(config, options);
	ConfigureStudy(config, options);
	ConfigureBeam(config, options);
	ValidateScoringAndReplay(config);
	return true;
}
