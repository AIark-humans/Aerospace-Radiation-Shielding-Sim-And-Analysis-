# Flexible Polymer Radiation Shielding

I investigated whether flexible polymers could provide proton radiation shielding comparable to high-density polyethylene (HDPE) without requiring more shielding mass. Using Geant4, I simulated proton transport through TPU, PDMS, polyimide, and HDPE and compared their shielding performance at equal **areal densities**: the mass of shielding per unit area. I used NIST PSTAR stopping-power data to check the simulation model.

This project was **accepted for a poster presentation at the 2026 Materials Research Society Fall Meeting**.

## Results

In the initial four-material comparison, **TPU reached 96.4% of HDPE's mass efficiency** under the **20–75 MeV solar-proton weighting** used here.

| Material | Weighted shielding factor relative to HDPE |
| --- | ---: |
| HDPE | 1.000 (reference) |
| TPU | 0.964 |
| PDMS | 0.924 |
| Polyimide | 0.921 |

These values come from [shielding_effectiveness.csv](Analysis/tables/shielding_effectiveness.csv). A factor of 1 means matching HDPE's stopping areal density; a lower factor means more mass was needed to reach the detected dose plateau. This is a mass-efficiency metric, rather than the fraction of radiation blocked.

![Relative shielding factors across proton energies, with solar-proton weights shown as bars.](Analysis/graphs/all_materials_f_for_energies.png)

*The lines show how the comparison changes with proton energy. The bars show how strongly each energy contributes to the weighted result.*

![Areal density at the detected dose plateau for each material across proton energies.](Analysis/graphs/all_materials_plateau_start_vs_energy.png)

*The plateau comparison shows the mass per unit area required to reach the detected plateau. Lower values indicate less shielding mass.*

Uncertainty estimates are saved in [relative_shielding_uncertainty.csv](Analysis/tables/relative_shielding_uncertainty.csv).

## Materials

| Material | Role in the comparison | Name in the saved outputs |
| --- | --- | --- |
| High-density polyethylene (HDPE) | Reference material | `HDPE` |
| Thermoplastic polyurethane (TPU) | Flexible polymer candidate | `TPU` |
| Polydimethylsiloxane (PDMS) | Silicone candidate | `Silicone` |
| Polyimide | Kapton-based comparison | `Polyimide` |

This public snapshot contains the initial four-material comparison. Later optimized formulations are not included here.

## Methodology

I simulated protons passing through a shield and into a tissue phantom, then measured how the dose changed as I added more shielding.

| Setting | Value in the included shielding sweeps |
| --- | --- |
| Physics list | QBBC |
| Proton energy | 5–100 MeV, in 5 MeV steps |
| Shield areal density | 0.1–3.5 g/cm², in 0.1 g/cm² steps |
| Primary particles | 100,000 per sweep point |
| Phantom | 2.5 mm skin shell around a 5 cm thick soft-tissue volume |
| Fluence-weighted comparison | 20–75 MeV, using the approximation in `sep_weighting.py` |

The analysis combines the simulation outputs, finds the start of each dose plateau, compares the required areal density against HDPE, and estimates uncertainty by perturbing the dose curves. The saved data contain **700 sweep points per material**.

## Validation

I compared Geant4 mass stopping power against NIST PSTAR data for polyethylene and Kapton. The validation scripts also calculate CSDA range by integrating inverse stopping power, anchored to the PSTAR range at 5 MeV.

![Geant4 and NIST PSTAR mass stopping power for polyethylene.](pstar_validation_new/data/HDPE_Stopping_Power.png)

*The polyethylene comparison checks how closely the simulated proton energy loss follows the reference data.*

![Geant4-derived and NIST PSTAR CSDA range for Kapton.](pstar_validation_new/data/Kapton_CSDA_Range.png)

*The Kapton range comparison uses the stopping-power integration described above.*

The reference tables, comparison script, and remaining validation figures are in [pstar_validation_new/data/](pstar_validation_new/data/).

## PCB simulation

The electronics model uses a populated four-layer PCB to study how shielding affects proton exposure.

![Simulated PCB with copper traces, mounted components, and the shield outlined in blue.](Analysis/graphs/pcb-model.png)

*The blue outline marks the shield. Purple regions show the silicon dies.*

![Cyan proton track passing through the shield and into the PCB's memory die.](Analysis/graphs/pcb-proton-event.png)

*In this replay, a modeled memory cell crossed the threshold for a single-event upset.*

## Repository Structure

| File or folder | Purpose |
| --- | --- |
| [AeroSpaceSim_HDPE/](AeroSpaceSim_HDPE/) | HDPE simulation and saved sweep data |
| [AeroSpaceSim_PDMS/](AeroSpaceSim_PDMS/) | PDMS simulation and data; labelled `Silicone` internally |
| [AeroSpaceSim_Polyimide/](AeroSpaceSim_Polyimide/) | Polyimide simulation and data |
| [AeroSpaceSim_TPU/](AeroSpaceSim_TPU/) | TPU simulation and data |
| [pstar_validation_new/](pstar_validation_new/) | Stopping-power validation code and PSTAR comparisons |
| [analysis.py](analysis.py) | Entry point for the Python analysis |
| [processing.py](processing.py) | Combines the shielding-sweep CSVs |
| [plateau_detection.py](plateau_detection.py) | Detects dose plateaus using piecewise-linear curves |
| [rel_shielding.py](rel_shielding.py) | Calculates relative shielding factors |
| [sep_weighting.py](sep_weighting.py) | Builds solar energetic proton fluence weights |
| [error.py](error.py) | Estimates dose, plateau, and shielding-factor uncertainty |
| [results.py](results.py) | Generates comparison plots |
| [Analysis/tables/](Analysis/tables/) / [Analysis/graphs/](Analysis/graphs/) | Saved results and figures |

## Usage

### Inspect the existing results

The sweep CSVs, summary tables, and figures are already included. You can inspect them without installing Geant4 or running a simulation.

### Run the Python analysis

From the repository root:

```bash
python -m pip install numpy pandas matplotlib scipy
python analysis.py
```

The current analysis scripts use Windows-style output paths. Run this workflow on Windows; those paths need to be adapted before running the full pipeline on Linux or macOS. Close the fluence plot windows when they appear so the analysis can continue.

The workflow writes to `Analysis/tables/` and `Analysis/graphs/`, replacing generated files in those locations.

### Build an existing Geant4 simulation

You need a C++ compiler, CMake 3.16 or newer, and a configured Geant4 installation with the UI and visualization components requested by the CMake project.

For HDPE, configure a fresh build directory from the repository root:

```bash
cmake -S AeroSpaceSim_HDPE -B AeroSpaceSim_HDPE/build-local
cmake --build AeroSpaceSim_HDPE/build-local --config Release
```

If CMake cannot find Geant4, add `-DGeant4_DIR=/path/to/Geant4/lib/cmake/Geant4`, using your installation's actual path.

Run the resulting `sim` executable **from `AeroSpaceSim_HDPE/build-local/`**, since the program writes to `../data/shielding_parameter_sweep.csv`. On Windows, the executable may be `Release/sim.exe`, depending on the CMake generator. The other materials use the same steps with their corresponding folder names. Running a sweep overwrites that material's saved sweep CSV.

The checked-in `build/` folders contain files from the original Windows machine. Use a fresh build directory for your own compiler and Geant4 installation.

## Related Work

[HELIOS](https://github.com/AIark-humans/MaterialTest-PUBLIC) is my collaborative project on a flexible multilayer shield for spacecraft electronics. This study examines how individual flexible polymers compare with HDPE by mass.
