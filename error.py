from collections import defaultdict
from csv import DictReader, DictWriter
from pathlib import Path
import numpy as np
import math

from plateau_detection import detect_plateau_general
from rel_shielding import parse_thickness


def calculate_monte_carlo_uncertainty(data_csv, output_csv):
    uncertainties = []
    with Path(data_csv).open(newline="", encoding="utf-8") as input_file:
        reader = DictReader(input_file)
        rows = []
        for row in reader:
            N = float(row["number_of_primary_particles"])
            S1 = float(row["total_energy_deposited_organ_MeV"])
            S2 = float(row["total_energy_deposited_organ_squared_MeV"])


            # Avoid division errors for zero deposition
            if N <= 0 or S1 <= 0:
                uncertainty = None

            else:
                # Mean deposited energy per event
                mean_energy = S1 / N
                # Variance of the mean
                variance = ((S2 / N) - (mean_energy ** 2)) / N
                # Numerical rounding can make tiny negatives
                variance = max(variance, 0)
                standard_error = math.sqrt(variance)
                relative_uncertainty = (standard_error/mean_energy)
                uncertainty = relative_uncertainty

            row["organ_dose_statistical_uncertainty_fractional"] = uncertainty
            if uncertainty is not None:
                uncertainties.append(uncertainty)


            rows.append(row)

    # Write output CSV
    with Path(output_csv).open("w", newline="", encoding="utf-8") as output_file:
        fieldnames = list(rows[0].keys())
        writer = DictWriter(output_file, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


    if uncertainties:
        print(
            f"Maximum statistical uncertainty: "
            f"{max(uncertainties):.4f}"
        )

        print(
            f"Average statistical uncertainty: "
            f"{sum(uncertainties)/len(uncertainties):.4f}"
        )


def sample_nonnegative_dose(mean_dose, uncertainty_percent, sigma_level, rng):
    # Convert the 1-sigma fractional uncertainty into a fractional coefficient of variation.
    coefficient_of_variation = uncertainty_percent
    # Scale the uncertainty to the requested number of standard deviations.
    coefficient_of_variation *= sigma_level
    # If the uncertainty is zero, return the original dose without sampling.
    if coefficient_of_variation == 0 or mean_dose <= 0:
        return mean_dose
    # Convert the coefficient of variation into log-normal distribution parameters.
    sigma_log = np.sqrt(np.log1p(coefficient_of_variation**2))
    mu_log = (np.log(mean_dose)- 0.5 * sigma_log**2)
    # Generate a random non-negative dose value.
    return rng.lognormal(mean=mu_log, sigma=sigma_log)


def monte_carlo_plateau_uncertainty(data_csv, output_csv, runs_output_csv=None, sigma_level=3.0, dose_column="equivalent_dose", uncertainty_column="organ_dose_statistical_uncertainty_fractional", relative_slope_tolerance=0.10, iterations=10_000, random_seed=20260730):
    # 1. Read and organize simulation data
    curves = defaultdict(lambda: defaultdict(list))
    with Path(data_csv).open(newline="", encoding="utf-8-sig") as csv_file:
        reader = DictReader(csv_file)
        for row in reader:

            uncertainty_text = (row[uncertainty_column] or "").strip()
            uncertainty = (float(uncertainty_text) if uncertainty_text else np.nan)

            material = (row["shield_material"].strip())
            energy = float(row["proton_energy_MeV"])
            areal_density = float(row["areal_density_g_cm2"])
            dose = float(row[dose_column])
            curves[material][energy].append((areal_density, dose, uncertainty))

    # 2. Initialize random number generator
    rng = np.random.default_rng(random_seed)
    results = []
    run_results = []

    # 3. Analyze each material and energy
    for material, energy_curves in sorted(curves.items()):
        for energy, points in sorted(energy_curves.items()):
            # Sort points by increasing areal density.
            points.sort(key=lambda point: point[0])
            density = np.array([point[0] for point in points])
            dose = np.array([point[1] for point in points])
            uncertainty = np.array([point[2] for point in points])

            # 4. Detect plateau in the original data
            original_plateau = (detect_plateau_general(dose, density, relative_slope_tolerance)[0])

            # 5. Generate noisy dose realizations
            detected_plateaus = []
            for _ in range(iterations):
                sampled_dose = np.array(
                    [
                        sample_nonnegative_dose(
                            mean_dose=mean,
                            uncertainty_percent=percent,
                            sigma_level=sigma_level,
                            rng=rng,
                        )
                        for mean, percent
                        in zip(
                            dose,
                            uncertainty,
                        )
                    ]
                )

                # Re-run the plateau detector
                # on the noisy dose curve.
                plateau = None
                if energy > 15:
                    plateau = detect_plateau_general(sampled_dose, density, relative_slope_tolerance)[0]
        
                # Store successful plateau detections.
                if plateau is not None:
                    detected_plateaus.append(plateau)

                    run_results.append(
                        {
                            "Material": material,
                            "Energy (MeV)": energy,
                            "Iteration": _,
                            "Plateau Start (g/cm^2)": plateau,
                        }
                    )

            # 6. Calculate plateau detection probability
            detection_probability = (len(detected_plateaus)/iterations)

            # 7. Calculate uncertainty statistics
            if detected_plateaus:
                plateau_values = np.asarray(detected_plateaus)

                # Central estimate
                median_plateau = np.percentile(plateau_values, 50)

                # 95% confidence/uncertainty interval
                lower_95 = np.percentile(plateau_values, 2.5)
                upper_95 = np.percentile(plateau_values, 97.5)

                # Monte Carlo spread
                plateau_std = np.std(plateau_values, ddof=1)

                # Variance
                plateau_variance = np.var(plateau_values, ddof=1)

                # Fractional uncertainty
                if median_plateau > 0:
                    fractional_uncertainty = plateau_std / median_plateau
                    percent_uncertainty = 100.0 * fractional_uncertainty
                else:
                    fractional_uncertainty = np.nan
                    percent_uncertainty = np.nan

            else:
                median_plateau = np.nan
                lower_95 = np.nan
                upper_95 = np.nan
                plateau_std = np.nan
                plateau_variance = np.nan
                fractional_uncertainty = np.nan
                percent_uncertainty = np.nan
            

            # 8. Store results
            results.append(
    {
        "Material": material,
        "Energy (MeV)": energy,
        "Sigma Level": sigma_level,

        "Original Plateau Start (g/cm^2)":
            original_plateau,

        "Median Plateau Start (g/cm^2)":
            median_plateau,

        "Plateau Standard Deviation (g/cm^2)":
            plateau_std,

        "Plateau Variance (g/cm^2)^2":
            plateau_variance,

        "Fractional Uncertainty":
            fractional_uncertainty,

        "Percent Uncertainty (%)":
            percent_uncertainty,

        "95% CI Lower (g/cm^2)":
            lower_95,

        "95% CI Upper (g/cm^2)":
            upper_95,

        "Plateau Detection Probability (%)":
            100.0 * detection_probability,

        "Iterations":
            iterations,
    }
)


    # 9. Write results to CSV
    fieldnames = list(results[0].keys())

    with Path(output_csv).open("w", newline="", encoding="utf-8") as csv_file:
        writer = DictWriter(csv_file, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(results)

    if runs_output_csv is not None:
        run_fieldnames = list(run_results[0].keys())
        with Path(runs_output_csv).open("w", newline="", encoding="utf-8") as csv_file:
            writer = DictWriter(csv_file, fieldnames=run_fieldnames)
            writer.writeheader()
            writer.writerows(run_results)
    return results



def relative_shielding_uncertainty(r_mat, data_csv, output_csv, weights, iterations=10_000, random_seed=20260730):
    # Read Monte Carlo plateau results
    with Path(data_csv).open(newline="", encoding="utf-8") as file:
        plateau_distributions = defaultdict(lambda: defaultdict(list))

        reader = DictReader(file)
        for row in reader:
            material = row["Material"]
            energy = float(row["Energy (MeV)"])
            plateau = parse_thickness(row["Plateau Start (g/cm^2)"])

            if plateau is None:
                continue

            plateau_distributions[material][energy].append(plateau)

    # Initialize random number generator
    rng = np.random.default_rng(random_seed)

    results = []

    # Compare reference material against every other material
    for mut_mat in plateau_distributions:

        # Skip reference material
        if mut_mat == r_mat:
            continue

        # Find energies available for both materials
        valid_energies = []

        for energy in plateau_distributions[r_mat]:

            if energy not in plateau_distributions[mut_mat]:
                continue

            weight = weights.get(energy)

            if weight is None:
                continue

            if len(plateau_distributions[r_mat][energy]) == 0:
                continue

            if len(plateau_distributions[mut_mat][energy]) == 0:
                continue

            valid_energies.append(energy)

        if not valid_energies:
            continue

        # Store final shielding factor from each iteration
        shielding_factors = []

        # Monte Carlo propagation
        for _ in range(iterations):

            weighted_score = 0.0
            weight_sum = 0.0

            for energy in valid_energies:
                # Randomly sample one plateau result
                r_areal_density = rng.choice(plateau_distributions[r_mat][energy])
                mut_areal_density = rng.choice(plateau_distributions[mut_mat][energy])

                # Calculate relative shielding factor
                score = (r_areal_density/mut_areal_density)
                weight = weights[energy]
                weighted_score += (score * weight)
                weight_sum += weight

            # Normalize weighted shielding factor
            if weight_sum > 0:
                shielding_factor = weighted_score/weight_sum
                shielding_factors.append(shielding_factor)


        shielding_factors = np.asarray(shielding_factors)

        # Calculate uncertainty statistics
        median_factor = np.percentile(shielding_factors, 50)
        lower_95 = np.percentile(shielding_factors, 2.5)
        upper_95 = np.percentile(shielding_factors, 97.5)
        standard_deviation = np.std(shielding_factors,ddof=1)
        fractional_uncertainty = (standard_deviation/median_factor)
        percent_uncertainty = 100.0 * fractional_uncertainty
    

        # Store results for this material
        results.append(
            {
                "reference_material": r_mat,
                "comparison_material": mut_mat,
                "median_relative_shielding_factor":
                    median_factor,
                "standard_deviation":
                    standard_deviation,
                "fractional_uncertainty":
                    fractional_uncertainty,
                "percent_uncertainty":
                    percent_uncertainty,
                "95% CI lower":
                    lower_95,
                "95% CI upper":
                    upper_95,
                "iterations":
                    iterations,
            }
        )

    # Write results to CSV
    if results:
        fieldnames = list(results[0].keys())
        with Path(output_csv).open("w", newline="", encoding="utf-8") as output_file:
            writer = DictWriter(output_file, fieldnames=fieldnames)
            writer.writeheader()
            writer.writerows(results)

    return results