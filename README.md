# Flexible Polymer Radiation Shielding

**Summary:** I compared flexible polymers with high-density polyethylene (HDPE) using Geant4 simulations. Thermoplastic polyurethane (TPU) reached 96.4% of HDPE's shielding mass efficiency under the study's 20–75 megaelectronvolt (MeV) proton weighting.

**Status:** Ongoing research.

## Problem

I wanted to see whether flexible shielding could offer comparable proton protection without requiring substantially more mass. Unlike my earlier [Hydrogel Enhancing Layer Integrated Orbital Shield (HELIOS)](https://github.com/AIark-humans/MaterialTest-PUBLIC) study, this comparison uses areal density (mass per unit area).

## What I did

I simulated proton transport through TPU, polydimethylsiloxane (PDMS), polyimide and HDPE into a tissue phantom. I wrote analysis scripts to find where the dose reached a plateau and compare the required shielding mass against HDPE.

| Setting | Value |
| --- | --- |
| Physics list | QBBC |
| Proton energy | 5–100 MeV, in 5 MeV steps |
| Areal density | 0.1–3.5 g/cm², in 0.1 g/cm² steps |
| Primary particles | 100,000 per sweep point |
| Phantom | 2.5 mm skin shell around a 5 cm soft-tissue volume |
| Weighted comparison | 20–75 MeV |

## Results

| Material | Weighted shielding factor relative to HDPE |
| --- | ---: |
| HDPE | 1.000 |
| TPU | 0.964 |
| PDMS | 0.924 |
| Polyimide | 0.921 |

![Shielding factor by proton energy](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/Analysis/graphs/all_materials_f_for_energies.png)

![Areal density at the dose plateau](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/Analysis/graphs/all_materials_plateau_start_vs_energy.png)

A factor of 1 means matching HDPE's stopping areal density; it does not mean blocking all radiation. Excluding unresolved 70 and 75 MeV sweep-edge endpoints gives TPU approximately 0.962. The archived uncertainty estimates have limitations, and the updated code has not been used to rerun the original sweep.

## External validation / Recognition

I compared Geant4 stopping power with the National Institute of Standards and Technology (NIST) PSTAR proton stopping-power and range database for polyethylene and Kapton. The normalized root-mean-square error (RMSE) was 1.40% and 0.55%, respectively, across 51 energy points. This checks reference-material transport, not all candidate polymers or tissue dose.

![Polyethylene stopping power comparison](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/pstar_validation_new/data/HDPE_Stopping_Power.png)

![Kapton stopping power comparison](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/pstar_validation_new/data/Kapton_Stopping_Power.png)

![Kapton range comparison](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/pstar_validation_new/data/Kapton_CSDA_Range.png)

My poster was accepted for the 2026 Materials Research Society Fall Meeting in Boston, Massachusetts. I later withdrew it.

[Results](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/Analysis/tables/) · [Validation code and data](https://github.com/AIark-humans/Aerospace-Radiation-Shielding-Sim-And-Analysis-/blob/main/pstar_validation_new/data/) · [Technical notes and supplementary printed circuit board (PCB) simulation](TECHNICAL_NOTES.md)