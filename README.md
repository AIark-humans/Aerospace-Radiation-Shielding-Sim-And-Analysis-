# Aerospace-Radiation-Shielding-Sim-And-Analysis-
A computational framework for evaluating radiation shielding materials using Geant4 Monte Carlo simulations. This repository contains Geant4 simulation code, raw and processed data, analysis pipelines, plateau detection algorithms, uncertainty analysis, and scripts used to generate figures and results.

## What this project does
- Runs GEANT4 Monte Carlo simulations for multiple shielding materials, including HDPE, PDMS, Polyimide, and TPU.
- Sweeps proton energies and shield thicknesses to generate dose and shielding response data.
- Analyzes the resulting CSV outputs to detect plateau behavior, compare shielding effectiveness across materials, and estimate uncertainty.
- Produces summary tables and plots under the Analysis folder for downstream interpretation.

## Repository layout
- AeroSpaceSim_HDPE/ – GEANT4 simulation project for HDPE shielding.
- AeroSpaceSim_PDMS/ – GEANT4 simulation project for PDMS shielding.
- AeroSpaceSim_Polyimide/ – GEANT4 simulation project for Polyimide shielding.
- AeroSpaceSim_TPU/ – GEANT4 simulation project for TPU shielding.
- pstar_validation/ and pstar_validation_new/ – separate validation projects focused on proton stopping-power comparisons.
- analysis.py – main Python entry point for combining simulation outputs and running the analysis pipeline.
- processing.py – combines shielding sweep CSV files from the simulation folders.
- plateau_detection.py – detects shielding plateaus from dose-vs-areal-density curves.
- rel_shielding.py – compares shielding performance between materials.
- sep_weighting.py – builds SEP fluence weighting factors used in the analysis.
- error.py – computes uncertainty estimates and Monte Carlo-based plateau uncertainty.
- results.py – generates plots for plateau behavior and shielding comparisons.
- Analysis/ – generated tables and graphs from the analysis pipeline.

## Quick start

### 1. Run a GEANT4 simulation
Run the executable produced by the build to generate shielding sweep results.

### 2. Run the Python analysis workflow
Install the Python dependencies used by the scripts:

```bash
pip install numpy pandas matplotlib scipy
```

Then run the main analysis entry point:

```bash
python analysis.py
```

This will:
1. Combine the shielding CSVs from the simulation folders.
2. Detect plateau start points.
3. Compute SEP weighting factors.
4. Generate uncertainty estimates and related plots.

## Outputs
The analysis pipeline writes results to:
- Analysis/tables/ – CSV files such as combined shielding results, plateau analysis tables, SEP weights, and uncertainty summaries.
- Analysis/graphs/ – plots showing plateau behavior, shielding comparisons, and weighted results.

## Notes
- This project is primarily a research workflow rather than a packaged application.
- The GEANT4 simulations and Python analysis are tightly coupled, so the analysis step expects the simulation outputs to be present in the expected folder structure.
- The codebase is intended for scientific exploration and comparison of shielding materials under proton exposure.

