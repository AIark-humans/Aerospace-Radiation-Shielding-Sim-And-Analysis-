# Flexible Polymer Radiation Shielding

I investigated whether flexible polymers could provide proton radiation shielding comparable to high-density polyethylene (HDPE) without requiring more shielding mass. I developed a Geant4 simulation and analysis workflow to model proton transport through TPU, PDMS, polyimide, and HDPE and compare their shielding performance at equal **areal densities**: the mass of shielding per unit area. I benchmarked simulated proton stopping power for polyethylene and Kapton against NIST PSTAR reference data.

This project was **accepted for a poster presentation at the 2026 Materials Research Society Fall Meeting**; the presentation was withdrawn.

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

The [archived perturbation intervals](Analysis/tables/relative_shielding_uncertainty.csv) use a legacy per-particle-type second moment and a three-sigma perturbation scale; they are not corrected sampling intervals. Updated code records whole-event weighted dose moments for future runs.

The original table includes unresolved sweep-edge endpoints at 70 and 75 MeV. Excluding those bins and renormalizing the retained weights gives TPU approximately 0.962 instead of 0.964. The updated analysis rejects sweep-edge endpoints. Archived raw dose columns use Geant4 internal units; the current exporter and analysis convert them to Gy/Sv. Original data and tables are retained unchanged.

## Materials

| Material | Role in the comparison | Name in the saved outputs |
| --- | --- | --- |
| High-density polyethylene (HDPE) | Reference material | `HDPE` |
| Thermoplastic polyurethane (TPU) | Flexible polymer candidate | `TPU` |
| Polydimethylsiloxane (PDMS) | Silicone candidate | `Silicone` |
| Polyimide | Kapton-based comparison | `Polyimide` |

This repository documents the initial comparative screening of four shielding materials.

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

### Solar-proton weighting

The cumulative fluence inputs at 1, 4, 10, 30 and 60 MeV are historically labeled JPL 1991 in the source; the exact mission duration and confidence curve are not recorded. The calculation assumes a zero cumulative fluence at 100 MeV, differences adjacent values to approximate differential fluence, fits a power law, then integrates and normalizes 5 MeV bins centered at 20–75 MeV (17.5–77.5 MeV integration bounds). This is an illustrative spectrum-weighted screening metric, not a mission-specific dose prediction. [JPL 1991 model](https://ntrs.nasa.gov/citations/19930071537).

### Reanalysis

Run `python analysis.py` with NumPy, SciPy, pandas and Matplotlib installed. The script writes corrected-unit derived tables and figures to `generated_analysis/`, leaving the archived outputs intact. It skips corrected uncertainty estimates when whole-event moments are unavailable. No new transport trials are required for the central comparison.

## Validation

I compared Geant4 mass stopping power against NIST PSTAR data for polyethylene and Kapton. The validation scripts also calculate CSDA range by integrating inverse stopping power, anchored to the PSTAR range at 5 MeV.

![Geant4 and NIST PSTAR mass stopping power for polyethylene.](pstar_validation_new/data/HDPE_Stopping_Power.png)

*The polyethylene comparison checks how closely the simulated proton energy loss follows the reference data.*

![Geant4-derived and NIST PSTAR CSDA range for Kapton.](pstar_validation_new/data/Kapton_CSDA_Range.png)

*The Kapton range comparison uses the stopping-power integration described above.*

Across the 51 saved energy points from 5 to 500 MeV, the normalized stopping-power RMSE is 1.40% for polyethylene and 0.55% for Kapton; this checks reference-material transport rather than validating all candidate polymers or tissue dose.

The reference tables, comparison script, and remaining validation figures are in [pstar_validation_new/data/](pstar_validation_new/data/).

## Electronics Radiation Transport Model

The Geant4 model uses a populated 80 × 55 mm four-layer PCB. Sensitive silicon cells in the microcontroller and memory register single-event upset (SEU) candidates when estimated collected charge reaches 0.20 fC within 100 ps under the default settings.

The board is a separate simulation extension, not the tissue-phantom material ranking. The sensitive-cell charge threshold is a generic screening assumption, not a device-calibrated bit-flip rate.

### Reference multilayer shielding configuration

The public `matTest` uses three equal-thickness reference layers as a separate electronics transport example. The default 3 mm stack is 2 mm in front of the PCB. The table lists the layers in beam order.

| Layer | Geant4 material | Default thickness |
| --- | --- | ---: |
| 1 | Aluminium (`G4_Al`) | 1 mm |
| 2 | Polyethylene (`G4_POLYETHYLENE`) | 1 mm |
| 3 | Polyimide (`G4_KAPTON`) | 1 mm |

![Simulated PCB behind three dummy shield layers, outlined in blue, gold, and teal.](assets/pcb/pcb-model.png)

*The coloured outlines mark the three dummy layers. Purple regions show the silicon dies.*

![Cyan proton track through the three dummy layers and into the PCB's memory die.](assets/pcb/pcb-proton-event.png)

*In this 40 MeV replay, a modeled memory cell crossed the upset threshold.*

### Build and run

Use a C++17 compiler and Geant4 11.3 with its physics datasets and visualization support. If needed, set `Geant4_DIR` to the directory containing `Geant4Config.cmake`.

```sh
cmake -S PCBModel -B build
cmake --build build --config Release
./build/matTest --events 20000 --energy 40
```

With Visual Studio on Windows, run `.\build\Release\matTest.exe` with the same arguments.

The default run compares a bare PCB with the dummy stack. `electronics_upsets.csv` identifies the dummy shield as `three_dummy_layers` and reports the layer count, material order, and upset statistics. `electronics_upsets_candidates.csv` records the cells and particle steps that crossed the threshold. Use `--shield-material G4_Al` or `--shield-material HDPE` for a single-material comparison.

Run `matTest --vis` to open the board viewer. To replay the event pictured above, use `--beam-target memory --replay-event 1 --replay-scenario shielded --vis` with the default shield settings.

### Reference PCB parameter sweep

The `--sweep` mode uses a reference energy and thickness grid. It compares aluminium, HDPE, and the three dummy layers at 10, 25, 50, 100, and 300 MeV and 20–150 mm total shield thickness in 5 mm increments. The simulated quantities in this PCB sweep are upset candidates and their probabilities.

This example runs the three shield configurations at 100 MeV and 25 mm total thickness.

```sh
./build/matTest --sweep --energy 100 --shield-thickness-mm 25 --events 1000 --output pcb_sweep.csv
```

## Repository Structure

| File or folder | Purpose |
| --- | --- |
| [AeroSpaceSim_HDPE/](AeroSpaceSim_HDPE/) | HDPE simulation and saved sweep data |
| [AeroSpaceSim_PDMS/](AeroSpaceSim_PDMS/) | PDMS simulation and data; labelled `Silicone` internally |
| [AeroSpaceSim_Polyimide/](AeroSpaceSim_Polyimide/) | Polyimide simulation and data |
| [AeroSpaceSim_TPU/](AeroSpaceSim_TPU/) | TPU simulation and data |
| [pstar_validation_new/](pstar_validation_new/) | Stopping-power validation code and PSTAR comparisons |
| [PCBModel/](PCBModel/) | Separate reference PCB transport simulation and modeled upset candidates |
| [analysis.py](analysis.py) | Entry point for the Python analysis |
| [processing.py](processing.py) | Combines the shielding-sweep CSVs |
| [plateau_detection.py](plateau_detection.py) | Detects dose plateaus using piecewise-linear curves |
| [rel_shielding.py](rel_shielding.py) | Calculates relative shielding factors |
| [sep_weighting.py](sep_weighting.py) | Builds solar energetic proton fluence weights |
| [error.py](error.py) | Estimates dose, plateau, and shielding-factor uncertainty |
| [results.py](results.py) | Generates comparison plots |
| [Analysis/tables/](Analysis/tables/) / [Analysis/graphs/](Analysis/graphs/) | Saved results and figures |

## Related Work

[HELIOS](https://github.com/AIark-humans/MaterialTest-PUBLIC) is my collaborative project on a flexible multilayer shield for spacecraft electronics. This study examines how individual flexible polymers compare with HDPE by mass.
