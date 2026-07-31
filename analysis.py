from collections import defaultdict
from csv import DictReader, reader
from pathlib import Path

import numpy as np
import pandas as pd

from processing import combine_shielding_csvs
from rel_shielding import write_shielding_comparison
from plateau_detection import find_plateaus_from_csv, write_plateau_start_info
from results import plot_plateau_start_vs_energy, plot_f_for_energies
from sep_weighting import calculate_all_weights, model_fluence, show_energy_bins, write_weights_to_csv
from error import calculate_monte_carlo_uncertainty, monte_carlo_plateau_uncertainty, relative_shielding_uncertainty


COMBINED_DIR = "Analysis\\tables\\combined_shielding_results.csv"
PARENT_DIR = "."

def main():
    #1 Combine shielding results from the parent directory into a single CSV file
    print(f"Combining shielding results from {PARENT_DIR} to {COMBINED_DIR}")
    combine_shielding_csvs(PARENT_DIR, COMBINED_DIR)
    print(f"Combined shielding results saved to {COMBINED_DIR}")

    #2 Plateau analysis
    print(f"Performing plateau analysis from {COMBINED_DIR}")
    results = find_plateaus_from_csv(COMBINED_DIR, "equivalent_dose")
    write_plateau_start_info(results, "Analysis\\tables\\compare_thickness.csv")
    plot_path = plot_plateau_start_vs_energy("Analysis\\tables\\compare_thickness.csv", "Analysis\\graphs\\all_materials_plateau_start_vs_energy.png",)
    print(f"Plateau analysis completed")
    print(f"Saved plateau-start comparison plot: {plot_path}")

    #3 SEP Weighting 
    print(f"Showing SEP energy bins")
    points, values = show_energy_bins()
    print(f"Calculating weights")
    a, b = model_fluence(points, values)
    weights = calculate_all_weights(E_min=17.5, E_max=77.5, a=a, b=b)
    print(sum(weights))
    write_weights_to_csv(weights)
    df = pd.read_csv("Analysis\\tables\\sep_weights.csv")
    weights = dict(zip(df["Energy (MeV)"], df["Weight"])) 
    plot_path = plot_f_for_energies("Analysis\\tables\\compare_thickness.csv", weights, "Analysis\\graphs\\all_materials_f_for_energies.png",)
    print(f"Saved f comparison plot: {plot_path}")

    #4 Uncertainty & Shielding analysis
    print(f"Performing uncertainty analysis from Analysis\\tables\\compare_thickness.csv")
    calculate_monte_carlo_uncertainty("Analysis\\tables\\combined_shielding_results.csv", "Analysis\\tables\\shielding_results_with_uncertainty.csv")
    monte_carlo_plateau_uncertainty("Analysis\\tables\\shielding_results_with_uncertainty.csv", "Analysis\\tables\\plateau_uncertainty.csv", "Analysis\\tables\\plateau_uncertainty_runs.csv")
    relative_shielding_uncertainty("HDPE", "Analysis\\tables\\plateau_uncertainty_runs.csv", "Analysis\\tables\\relative_shielding_uncertainty.csv", weights)
    print(f"Uncertainty analysis completed")
           




if __name__ == "__main__":
    main()