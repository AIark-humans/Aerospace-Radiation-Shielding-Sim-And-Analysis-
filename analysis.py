from pathlib import Path
import csv

from processing import combine_shielding_csvs
from rel_shielding import write_shielding_comparison
from plateau_detection import find_plateaus_from_csv, write_plateau_start_info
from results import plot_plateau_start_vs_energy, plot_f_for_energies
from error import (calculate_monte_carlo_uncertainty,
                   monte_carlo_plateau_uncertainty, relative_shielding_uncertainty)

ROOT = Path(__file__).resolve().parent

def main():
    # Keep regenerated outputs separate from the archived study.
    out = ROOT / "generated_analysis"
    out.mkdir(exist_ok=True)
    combined = out / "combined_shielding_results.csv"
    plateau = out / "compare_thickness.csv"
    combine_shielding_csvs(ROOT, combined)
    results = find_plateaus_from_csv(combined, "equivalent_dose_Sv")
    write_plateau_start_info(results, plateau)
    with (ROOT / "Analysis/tables/sep_weights.csv").open(newline="", encoding="utf-8") as stream:
        weights = {float(row["Energy (MeV)"]): float(row["Weight"])
                   for row in csv.DictReader(stream)}
    write_shielding_comparison(plateau, "HDPE", out / "shielding_effectiveness.csv", weights)
    plot_plateau_start_vs_energy(plateau, out / "all_materials_plateau_start_vs_energy.png")
    plot_f_for_energies(plateau, weights, out / "all_materials_f_for_energies.png")
    with combined.open(newline="", encoding="utf-8") as stream:
        has_moments = all(row.get("equivalent_dose_squared_Sv2") for row in csv.DictReader(stream))
    if has_moments:
        uncertainty = out / "shielding_results_with_uncertainty.csv"
        runs = out / "plateau_uncertainty_runs.csv"
        calculate_monte_carlo_uncertainty(combined, uncertainty)
        monte_carlo_plateau_uncertainty(uncertainty, out / "plateau_uncertainty.csv", runs)
        if runs.exists():
            relative_shielding_uncertainty("HDPE", runs, out / "relative_shielding_uncertainty.csv", weights)
    else:
        print("Archived sweep: corrected uncertainty requires whole-event moments; skipped.")

if __name__ == "__main__":
    main()
