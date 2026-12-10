# Flexible Polymer Radiation Shielding

I compared flexible polymers with high-density polyethylene (HDPE) using Geant4 simulations. Thermoplastic polyurethane (TPU) reached 96.4% of HDPE's shielding mass efficiency under the study's 20–75 megaelectronvolt (MeV) proton weighting.

**Status:** Ongoing research.

<p align="center">
  <img src="assets/pcb/pcb-model.png" alt="Geant4 render of the populated PCB behind a three-layer shield" width="640">
  <br>
  <a href="PCBModel/">Supplementary PCB model</a>
</p>

## Research question

How much material does each polymer need to reach the same dose-plateau criterion? My earlier [Hydrogel Enhancing Layer Integrated Orbital Shield (HELIOS)](https://github.com/AIark-humans/MaterialTest-PUBLIC) study compared shields at equal thickness. Here I compared areal density (mass per unit area).

## What I did

I simulated proton transport through each shielding material into a tissue phantom. I tested TPU, polydimethylsiloxane (PDMS), polyimide, and HDPE. I wrote analysis scripts to find where the dose reached a plateau and compare the required shielding mass against HDPE.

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

<p align="center">
  <img src="Analysis/graphs/all_materials_f_for_energies.png" alt="Shielding factor by proton energy" width="640">
</p>

<p align="center">
  <img src="Analysis/graphs/all_materials_plateau_start_vs_energy.png" alt="Areal density at the dose plateau" width="640">
</p>

A factor of 1 means the material and HDPE reached the dose plateau at the same mass per unit area. At 70 and 75 MeV, the plateau location was unresolved at the edge of the sweep. Excluding those energies gives TPU a weighted factor of about 0.962. The archived uncertainty estimates use the original scoring method. The updated code has yet to be used for a full sweep.

## Stopping-power validation

I compared Geant4 stopping power with the National Institute of Standards and Technology (NIST) PSTAR proton stopping-power and range database for polyethylene and Kapton. Across 51 energy points, the normalized root-mean-square error was 1.40% for polyethylene and 0.55% for Kapton. This check covers proton stopping power in those two reference materials.

<p align="center">
  <img src="pstar_validation_new/data/HDPE_Stopping_Power.png" alt="Polyethylene stopping power comparison" width="640">
</p>

<p align="center">
  <img src="pstar_validation_new/data/Kapton_Stopping_Power.png" alt="Kapton stopping power comparison" width="640">
</p>

<p align="center">
  <img src="pstar_validation_new/data/Kapton_CSDA_Range.png" alt="Kapton range comparison" width="640">
</p>

## Recognition

My poster was accepted for the 2026 Materials Research Society Fall Meeting in Boston, Massachusetts.

[Results](Analysis/tables/) · [Validation code and data](pstar_validation_new/) · [Technical notes and supplementary printed circuit board (PCB) simulation](TECHNICAL_NOTES.md)
