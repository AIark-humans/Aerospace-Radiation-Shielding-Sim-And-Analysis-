# Flexible Polymer Radiation Shielding

I investigated whether flexible polymers could provide proton radiation shielding comparable to high-density polyethylene (HDPE) without requiring more shielding mass. I developed a Geant4 simulation and analysis workflow to model proton transport through TPU, PDMS, polyimide, and HDPE and compare their shielding performance at equal **areal densities**: the mass of shielding per unit area. I benchmarked simulated proton stopping power for polyethylene and Kapton against NIST PSTAR reference data.

This project was **accepted for a poster presentation at the 2026 Materials Research Society Fall Meeting**; the presentation was withdrawn.

## PCB study

The material sweeps, HDPE–PDMS reference comparison, additive and multilayer
screen, stopping scans, and electronics controls share a populated four-layer
PCB detector. The four material launchers build the same simulator with their
material selected by default. [Shared Geant4 source](simulation/shielding/)

The default proton beam samples the 90 × 65 mm shield face. The PCB scorer
collects ionizing deposits in the modeled microcontroller and memory cells.
It records a candidate when the estimated collected charge reaches 0.20 fC
within 100 ps. The conversion assumes full charge collection. The board-level
candidate count records each qualifying primary history once.

The simulator separates case selection, shield geometry, transport scoring,
silicon-cell scoring, and CSV output. The batch runner checks every case and
primary count before marking a batch complete. It clears stale completion
markers before retries and records the seed and executable hash.

### Build and run

Use CMake, a C++17 compiler, and Geant4 with its physics datasets installed.
Set `Geant4_DIR` to the directory containing `Geant4Config.cmake`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DGeant4_DIR=/path/to/geant4/lib/cmake/Geant4
cmake --build build --config Release --target shieldingSweep
build/simulation/shielding/shieldingSweep --material HDPE --energy 40 --areal-density 1.1 --events 10000 --output outputs/pcb_hdpe_40MeV.csv
```

For a Visual Studio build, use
`build/simulation/shielding/Release/shieldingSweep.exe`. Point
`GEANT4_DATA_DIR` to the physics datasets if Geant4 does not find them.

Run all five study modes with Python 3.11 or newer. Use the executable path
from your build in this command.

```sh
python simulation/run_pcb_study.py --executable build/simulation/shielding/shieldingSweep
```

| Study | Cases | Grid |
| --- | ---: | --- |
| Material sweep | 2,800 | Four polymers, 5–100 MeV by 5 MeV, and 0.1–3.5 g/cm² by 0.1 g/cm² |
| HDPE–PDMS reference | 24 | Two materials at the historical HDPE tissue-dose plateau starts for 12 energies |
| Additives and multilayers | 540 | 45 shield formulations at the 12 reference settings |
| Stopping | 930 | 40% HDPE composite and 95% hydrated PDMS across the retained energy and density grids |
| Electronics controls | 2 | Bare PCB and PCB behind 3 mm of aluminum at 40 MeV |

The runner writes three summary rows per case, one each for the board,
microcontroller, and memory. The CSVs under `outputs/pcb_study_10000/` include
primary shield transmission, silicon ionizing energy, and upset-candidate counts. Join the
`_candidates.csv` files by `case_id` for event and cell details. Reference runs
also produce particle-type and track CSVs. Use `--study` to select a subset
and `--workers` to set the number of parallel Geant4 processes.

The completed run covered **4,296 cases at 10,000 primaries each**, for
42,960,000 primary histories. The PCB recorded 8,201 candidate cells across
8,183 histories. The 40 MeV controls produced two candidate histories on the
bare board and four behind 3 mm of aluminum. Each control used 10,000 primaries.

### PCB material comparison

The four polymers share the same 700 energy and areal-density settings,
with 10,000 primaries at each setting and 7,000,000 per material. The
reference subset uses the 12 historical HDPE plateau-start densities at
20–75 MeV, with 120,000 primaries per material. Each setting has equal
weight in its summary. [Reference densities](Analysis/tables/compare_thickness.csv)

| Material | Full-grid candidate histories | Full-grid candidate histories per 10,000 primaries | Full-grid primary transmission | Reference-grid candidate histories per 10,000 primaries |
| --- | ---: | ---: | ---: | ---: |
| HDPE | 840 | 1.20 | 56.87% | 6.33 |
| PDMS | 929 | 1.33 | 59.72% | 5.67 |
| Polyimide | 875 | 1.25 | 60.41% | 4.92 |
| TPU | 808 | 1.15 | 58.92% | 4.50 |

TPU recorded the lowest candidate frequency in both summaries. HDPE
recorded the lowest primary transmission across the full grid.

To reproduce the full-grid comparison, use the board rows in `sweep.csv`.
Group by `shield_material` and sum `events_with_seu_candidate`,
`primary_exit_count`, and `primaries`. PDMS is labeled `Silicone` in
the CSV. Apply the 12 matched energy and density pairs for the reference
subset.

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

I simulated protons passing through a shield and into a tissue phantom, then measured how the dose changed as more shielding was added.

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

## Validation

I compared Geant4 mass stopping power against NIST PSTAR data for polyethylene and Kapton. The validation scripts also calculate CSDA range by integrating inverse stopping power, anchored to the PSTAR range at 5 MeV.

![Geant4 and NIST PSTAR mass stopping power for polyethylene.](pstar_validation_new/data/HDPE_Stopping_Power.png)

*The polyethylene comparison checks how closely the simulated proton energy loss follows the reference data.*

![Geant4-derived and NIST PSTAR CSDA range for Kapton.](pstar_validation_new/data/Kapton_CSDA_Range.png)

*The Kapton range comparison uses the stopping-power integration described above.*

Across the 51 saved energy points from 5 to 500 MeV, the normalized stopping-power RMSE is 1.40% for polyethylene and 0.55% for Kapton; this checks reference-material transport rather than validating all candidate polymers or tissue dose.

The reference tables, comparison script, and remaining validation figures are in [pstar_validation_new/data/](pstar_validation_new/data/).

## Three-layer PCB reference example

The Geant4 model uses a populated 80 × 55 mm four-layer PCB. Sensitive silicon cells in the microcontroller and memory register single-event upset (SEU) candidates when estimated collected charge reaches 0.20 fC within 100 ps under the default settings.

The original `matTest` executable demonstrates PCB transport and event replay with a three-layer shield. Its sensitive-cell threshold is a generic screening assumption.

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

## Repository Structure

| File or folder | Purpose |
| --- | --- |
| [AeroSpaceSim_HDPE/](AeroSpaceSim_HDPE/) | HDPE PCB launcher and archived tissue-sweep data |
| [AeroSpaceSim_PDMS/](AeroSpaceSim_PDMS/) | PDMS PCB launcher and archived tissue-sweep data, labelled `Silicone` |
| [AeroSpaceSim_Polyimide/](AeroSpaceSim_Polyimide/) | Polyimide PCB launcher and archived tissue-sweep data |
| [AeroSpaceSim_TPU/](AeroSpaceSim_TPU/) | TPU PCB launcher and archived tissue-sweep data |
| [pstar_validation_new/](pstar_validation_new/) | Stopping-power validation code and PSTAR comparisons |
| [simulation/shielding/](simulation/shielding/) | Shared simulation for the five PCB studies |
| [simulation/run_pcb_study.py](simulation/run_pcb_study.py) | Runs, validates, resumes, and combines PCB batches |
| [PCBModel/](PCBModel/) | Original three-layer PCB transport example |
| [analysis.py](analysis.py) | Entry point for the Python analysis |
| [processing.py](processing.py) | Combines the shielding-sweep CSVs |
| [plateau_detection.py](plateau_detection.py) | Detects dose plateaus using piecewise-linear curves |
| [rel_shielding.py](rel_shielding.py) | Calculates relative shielding factors |
| [sep_weighting.py](sep_weighting.py) | Builds solar energetic proton fluence weights |
| [error.py](error.py) | Estimates dose, plateau, and shielding-factor uncertainty |
| [results.py](results.py) | Generates comparison plots |
| [Analysis/tables/](Analysis/tables/) / [Analysis/graphs/](Analysis/graphs/) | Saved results and figures |

