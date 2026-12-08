# Flexible Polymer Radiation Shielding

I investigated whether flexible polymers could provide proton radiation shielding comparable to high-density polyethylene (HDPE) without requiring more shielding mass. I built Geant4 models of proton transport through thermoplastic polyurethane (TPU), polydimethylsiloxane (PDMS), polyimide, and HDPE and compared their shielding performance at equal **areal density** (mass per unit area). I checked my proton stopping-power calculations for polyethylene and Kapton against the National Institute of Standards and Technology (NIST) PSTAR proton stopping-power and range database.

**Status:** Ongoing research; original simulation study completed and analysis code updated, with the original results retained.

## Results

In the initial four-material comparison, **TPU reached 96.4% of HDPE's mass efficiency** under the **20–75 megaelectronvolt (MeV) solar-proton weighting** used here.

| Material | Weighted shielding factor relative to HDPE |
| --- | ---: |
| HDPE | 1.000 (reference) |
| TPU | 0.964 |
| PDMS | 0.924 |
| Polyimide | 0.921 |

These values come from [shielding_effectiveness.csv](Analysis/tables/shielding_effectiveness.csv). A factor of 1 means matching HDPE's stopping areal density; a lower factor means more mass was needed to reach the detected dose plateau. This is a mass-efficiency metric, rather than the fraction of radiation blocked.

<p align="center">
  <a href="Analysis/graphs/all_materials_f_for_energies.png"><img src="Analysis/graphs/all_materials_f_for_energies.png" alt="Relative shielding factors across proton energies, with solar-proton weights shown as bars" width="720"></a>
  <br>
  <em>The lines show how the comparison changes with proton energy. The bars show how strongly each energy contributes to the weighted result.</em>
</p>

<p align="center">
  <a href="Analysis/graphs/all_materials_plateau_start_vs_energy.png"><img src="Analysis/graphs/all_materials_plateau_start_vs_energy.png" alt="Areal density at the detected dose plateau for each material across proton energies" width="720"></a>
  <br>
  <em>The plateau comparison shows the mass per unit area required to reach the detected plateau. Lower values indicate less shielding mass.</em>
</p>

The [archived perturbation intervals](Analysis/tables/relative_shielding_uncertainty.csv) use a legacy per-particle-type second moment and a three-sigma perturbation scale; they are not corrected sampling intervals. Updated code records whole-event weighted dose moments for future runs.

The original table includes unresolved sweep-edge endpoints at 70 and 75 MeV. Excluding those bins and renormalizing the retained weights gives TPU approximately 0.962 instead of 0.964. The updated analysis rejects sweep-edge endpoints. Archived raw dose columns use Geant4 internal units; the current exporter and analysis convert them to grays (Gy) and sieverts (Sv). Original data and tables are retained unchanged.

## Recognition

Poster accepted for the 2026 Materials Research Society Fall Meeting in Boston, Massachusetts.

## Materials

| Material | Role in the comparison | Name in the saved outputs |
| --- | --- | --- |
| High-density polyethylene (HDPE) | Reference material | `HDPE` |
| Thermoplastic polyurethane (TPU) | Flexible polymer candidate | `TPU` |
| Polydimethylsiloxane (PDMS) | Silicone candidate | `Silicone` |
| Polyimide | Kapton-based comparison | `Polyimide` |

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

### Related research

This study grew out of [Hydrogel Enhancing Layer Integrated Orbital Shield (HELIOS)](https://github.com/AIark-humans/MaterialTest-PUBLIC), where we originally compared shields at equal physical thickness. Here, I instead compared the areal density needed to reach a detected dose plateau, focusing on shielding mass rather than thickness. Areal density is the mass per unit area, so at the same coverage area it allows a comparison at equal shielding mass. The studies use different scoring geometries and performance metrics, so their numerical results are not directly interchangeable.

### Solar-proton weighting

The cumulative fluence inputs at 1, 4, 10, 30 and 60 MeV are historically labeled Jet Propulsion Laboratory (JPL) 1991 in the source; the exact mission duration and confidence curve are not recorded. The calculation assumes a zero cumulative fluence at 100 MeV, differences adjacent values to approximate differential fluence, fits a power law, then integrates and normalizes 5 MeV bins centered at 20–75 MeV (17.5–77.5 MeV integration bounds). This is an illustrative spectrum-weighted screening metric, not a mission-specific dose prediction. [JPL 1991 model](https://ntrs.nasa.gov/citations/19930071537).

## Validation

I compared Geant4 mass stopping power against NIST PSTAR data for polyethylene and Kapton. The validation scripts also calculate continuous slowing down approximation (CSDA) range by integrating inverse stopping power, anchored to the PSTAR range at 5 MeV.

<p align="center">
  <a href="pstar_validation_new/data/HDPE_Stopping_Power.png"><img src="pstar_validation_new/data/HDPE_Stopping_Power.png" alt="Geant4 and NIST PSTAR mass stopping power for polyethylene" width="720"></a>
  <br>
  <em>The polyethylene comparison checks how closely the simulated proton energy loss follows the reference data.</em>
</p>

<p align="center">
  <a href="pstar_validation_new/data/Kapton_CSDA_Range.png"><img src="pstar_validation_new/data/Kapton_CSDA_Range.png" alt="Geant4-derived and NIST PSTAR CSDA range for Kapton" width="720"></a>
  <br>
  <em>The Kapton range comparison uses the stopping-power integration described above.</em>
</p>

Across the 51 saved energy points from 5 to 500 MeV, the normalized stopping-power root-mean-square error (RMSE) is 1.40% for polyethylene and 0.55% for Kapton; this checks reference-material transport rather than validating all candidate polymers or tissue dose.

The reference tables, comparison script, and remaining validation figures are in [pstar_validation_new/data/](pstar_validation_new/data/).

## Repository structure

| File or folder | Purpose |
| --- | --- |
| [AeroSpaceSim_HDPE/](AeroSpaceSim_HDPE/) | HDPE simulation and saved sweep data |
| [AeroSpaceSim_PDMS/](AeroSpaceSim_PDMS/) | PDMS simulation and saved sweep data (labeled `Silicone` internally) |
| [AeroSpaceSim_Polyimide/](AeroSpaceSim_Polyimide/) | Polyimide simulation and data |
| [AeroSpaceSim_TPU/](AeroSpaceSim_TPU/) | TPU simulation and data |
| [pstar_validation_new/](pstar_validation_new/) | Stopping-power validation code and PSTAR comparisons |
| [PCBModel/](PCBModel/) | Supplementary printed circuit board (PCB) transport model and modeled upset candidates |
| [analysis.py](analysis.py) | Entry point for the Python analysis |
| [processing.py](processing.py) | Combines the shielding-sweep comma-separated values (CSV) files |
| [plateau_detection.py](plateau_detection.py) | Detects dose plateaus using piecewise-linear curves |
| [rel_shielding.py](rel_shielding.py) | Calculates relative shielding factors |
| [sep_weighting.py](sep_weighting.py) | Builds solar energetic proton fluence weights |
| [error.py](error.py) | Estimates dose, plateau, and shielding-factor uncertainty |
| [results.py](results.py) | Generates comparison plots |
| [Analysis/tables/](Analysis/tables/) / [Analysis/graphs/](Analysis/graphs/) | Saved results and figures |

## Research extension: PCB radiation transport

As an extension of the flexible-polymer shielding study, I explored how the radiation-transport methodology could be applied to spacecraft electronics rather than a tissue phantom. This supplementary model investigates energy deposition in sensitive silicon regions and provides a starting point for future evaluation of flexible shielding configurations around electronics.

The Geant4 model uses a populated 80 × 55 mm four-layer PCB. Sensitive silicon cells in the microcontroller and memory register single-event upset (SEU) candidates when estimated collected charge reaches 0.20 fC within 100 ps under the default settings.

The PCB results are not part of the four-polymer comparison or its reported shielding factors. The reference stack below is an electronics-model example, not an optimized flexible-polymer shield. The sensitive-cell charge threshold is a generic screening assumption, not a device-calibrated bit-flip rate.

### Reference multilayer shielding configuration

The public `matTest` uses three equal-thickness reference layers as a separate electronics transport example. The default 3 mm stack is 2 mm in front of the PCB. The table lists the layers in beam order.

| Layer | Geant4 material | Default thickness |
| --- | --- | ---: |
| 1 | Aluminum (`G4_Al`) | 1 mm |
| 2 | Polyethylene (`G4_POLYETHYLENE`) | 1 mm |
| 3 | Polyimide (`G4_KAPTON`) | 1 mm |

<p align="center">
  <a href="assets/pcb/pcb-model.png"><img src="assets/pcb/pcb-model.png" alt="Simulated PCB behind three dummy shield layers, outlined in blue, gold, and teal" width="560"></a>
  <br>
  <em>The colored outlines mark the three dummy layers. Purple regions show the silicon dies.</em>
</p>

<p align="center">
  <a href="assets/pcb/pcb-proton-event.png"><img src="assets/pcb/pcb-proton-event.png" alt="Cyan proton track through the three dummy layers and into the PCB's memory die" width="560"></a>
  <br>
  <em>In this 40 MeV replay, a modeled memory cell crossed the upset threshold.</em>
</p>

## Future work

The updated analysis and whole-event dose scoring are available for future simulations, but the original sweep has not been rerun. The reference PCB simulation could also be extended to compare flexible shielding around electronics.
