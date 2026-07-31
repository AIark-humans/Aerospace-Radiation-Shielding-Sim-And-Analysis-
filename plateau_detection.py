from collections import defaultdict
from csv import DictReader, DictWriter
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np

def calculate_segments(dose, areal_density):
    segments = []
    for i in range(len(dose) - 1):
        start_density = areal_density[i]
        end_density = areal_density[i + 1]
        density_difference = (end_density - start_density)

        if density_difference == 0:
            continue

        slope = (dose[i + 1] - dose[i]) / density_difference

        segments.append(
            {
                "start": start_density,
                "end": end_density,
                "dose_start": dose[i],
                "dose_end": dose[i + 1],
                "slope": slope,
            }
        )

    return segments


def merge_similar_segments(segments, relative_slope_tolerance=0.10):
    segments = [segment.copy() for segment in segments]
    changed = True

    while changed and len(segments) > 1:
        changed = False
        merged_segments = []
        i = 0

        while i < len(segments):
            # Check whether the current segment and next segment
            # have sufficiently similar slopes.
            if i < len(segments) - 1:
                first = segments[i]
                second = segments[i + 1]
                slope_1 = first["slope"]
                slope_2 = second["slope"]

                slope_difference = abs(slope_1 - slope_2)
                slope_scale = max(abs(slope_1), abs(slope_2))

                # If both slopes are zero, they are identical.
                if slope_scale == 0:
                    relative_difference = 0.0
                else:
                    relative_difference = (slope_difference / slope_scale)

                if (relative_difference <= relative_slope_tolerance):
                    # Merge the two segments into one larger
                    # piecewise-linear region.
                    merged_segment = {
                        "start": first["start"],
                        "end": second["end"],
                        "dose_start": first["dose_start"],
                        "dose_end": second["dose_end"],
                    }

                    # Recalculate the slope using the endpoints
                    # of the entire merged region.
                    merged_segment["slope"] = (merged_segment["dose_end"]-merged_segment["dose_start"])/(merged_segment["end"]-merged_segment["start"])
                    merged_segments.append(merged_segment)

                    changed = True
                    i += 2
                    continue

            # No merge occurred.
            merged_segments.append(segments[i])
            i += 1
        segments = merged_segments
    return segments


def detect_plateau_general(dose, areal_density, relative_slope_tolerance=0.90):
    dose = np.asarray(dose, dtype=float)
    areal_density = np.asarray(areal_density,dtype=float,)
    if len(dose) != len(areal_density):
        raise ValueError("dose and areal_density must have the same length.")

    if len(dose) < 2:
        raise ValueError("At least two data points are required.")

    # Step 1: Check whether the dose decreases sufficiently.
    if dose[-1] > 0.5 * dose[0]:
        return None, []

    # Step 2: Remove the buildup region. Begin the piecewise-linear analysis at the maximum dose.
    peak_index = np.argmax(dose)
    dose_after_peak = dose[peak_index:]
    density_after_peak = areal_density[peak_index:]

    if len(dose_after_peak) < 2:
        return None, []

    # Step 3: Create one linear segment between each pair of adjacent points.
    segments = calculate_segments(dose_after_peak, density_after_peak,)

    if not segments:
        return None, []
    
    # Step 4: Merge adjacent segments with similar slopes.
    # The result is a simplified piecewise-linear representation
    # of the dose-vs-areal-density curve.


    segments = merge_similar_segments(segments, relative_slope_tolerance)

    if not segments:
        return None, []


    # Step 5: Find the steepest remaining linear region.
    # Since dose generally decreases with increasing areal density,
    # the steepest shielding-response region has the most negative slope. 
    # Using absolute value also handles curves where the sign convention differs.
    steepest_segment = max(segments, key=lambda segment: abs(segment["slope"]))


    # Step 6: Define the plateau boundary.
    # The plateau begins at the end of the steepest linear region.

    plateau_start = steepest_segment["end"]
    return plateau_start, segments


def find_plateaus_from_csv(data_csv, dose_column, relative_slope_tolerance=0.10):

    curves = defaultdict(lambda: defaultdict(list))

    # Read the CSV.
    with Path(data_csv).open(newline="", encoding="utf-8") as csv_file:
        reader = DictReader(csv_file)

        for row in reader:
            material = row["shield_material"].strip()
            energy = float(row["proton_energy_MeV"])
            areal_density = float(row["areal_density_g_cm2"])
            dose = float(row[dose_column])

            curves[material][energy].append(
                (
                    areal_density,
                    dose,
                )
            )
    results = defaultdict(dict)


    # Analyze each material-energy curve.
    for material, energy_curves in curves.items():
        for energy, data in energy_curves.items():
            # Sort by increasing areal density.
            data.sort(key=lambda point: point[0])
            areal_density = np.array([point[0] for point in data])
            dose = np.array([point[1] for point in data])

            plateau_start, segments = (detect_plateau_general(dose, areal_density, relative_slope_tolerance))

            results[material][energy] = {"plateau_start": plateau_start, "segments": segments}
    return results


def write_plateau_start_info(results, output_path):
    rows = []
    for material, energy_data in results.items():
        for energy, data in energy_data.items():
            rows.append(
                {
                    "Material": material,
                    "Energy (MeV)": energy,
                    "Plateau Start Areal Density (g/cm^2)": (
                        data["plateau_start"]
                    ),
                }
            )

    fieldnames = ["Material", "Energy (MeV)", "Plateau Start Areal Density (g/cm^2)"]

    with Path(output_path).open("w", newline="", encoding="utf-8") as csv_file:
        writer = DictWriter(csv_file, fieldnames=fieldnames)
        writer.writeheader()
        writer.writerows(rows)


def create_plateau_start_vs_energy_plots(input_csv, output_dir=None):
    input_path = Path(input_csv)

    if output_dir is None:
        output_dir = input_path.parent / "graphs"

    output_dir = Path(output_dir)
    output_dir.mkdir(parents=True, exist_ok=True)

    grouped_points = defaultdict(list)

    with input_path.open(newline="", encoding="utf-8") as csv_file:
        reader = DictReader(csv_file)
        for row in reader:
            material = (row.get("Material") or "").strip()

            if not material:
                continue

            try:
                energy = float(row["Energy (MeV)"])
            except (TypeError, ValueError):
                continue

            if energy <= 15:
                continue

            value = (row.get("Plateau Start Areal Density (g/cm^2)", "") or "").strip()

            if not value:
                continue

            try:
                areal_density = float(value)
            except ValueError:
                continue

            grouped_points[material].append((energy, areal_density))

    if not grouped_points:
        raise ValueError(
            "No valid plateau-start data found for energies > 15 MeV."
        )

    saved_paths = []

    for material, points in sorted(grouped_points.items()):
        if not points:
            continue

        ordered_points = sorted(points, key=lambda point: point[0])

        energies = [point[0] for point in ordered_points]
        areal_densities = [point[1] for point in ordered_points]

        fig, ax = plt.subplots(figsize=(8, 5))

        ax.plot(energies, areal_densities, marker="o", linewidth=2, label=material)
        ax.set_xlabel("Energy (MeV)")
        ax.set_ylabel("Plateau Start Areal Density (g/cm²)")
        ax.set_title(f"{material}: Plateau Start Areal Density vs. Energy"
        )
        ax.grid(True, alpha=0.25)
        ax.legend()
        fig.tight_layout()

        output_path = output_dir / (
            f"{material.lower().replace(' ', '_')}_plateau_start_vs_energy.png"
        )
        fig.savefig(
            output_path,
            dpi=200,
            bbox_inches="tight",
        )
        plt.close(fig)

        saved_paths.append(str(output_path))

    return saved_paths


def create_example_plots(data_csv, material="HDPE", energies=(5, 10, 20), save_path=None,):
    """
    Plot equivalent dose versus areal density for selected
    proton energies and one shielding material.
    """

    curves = defaultdict(list)

    with Path(data_csv).open(
        newline="",
        encoding="utf-8",
    ) as csv_file:

        reader = DictReader(csv_file)

        for row in reader:

            if (
                row["shield_material"].strip()
                != material
            ):
                continue

            energy = float(
                row["proton_energy_MeV"]
            )

            areal_density = float(
                row["areal_density_g_cm2"]
            )

            equivalent_dose = float(
                row["equivalent_dose"]
            )

            curves[energy].append(
                (
                    areal_density,
                    equivalent_dose,
                )
            )

    if not curves:
        raise ValueError(
            f"No rows found for material {material!r}."
        )

    if energies is None:
        energies = sorted(curves)

    fig, ax = plt.subplots(
        figsize=(9, 5.5)
    )

    for energy in energies:

        if energy not in curves:
            continue

        data = sorted(
            curves[energy],
            key=lambda point: point[0],
        )

        areal_density = [
            point[0]
            for point in data
        ]

        equivalent_dose = [
            point[1]
            for point in data
        ]

        ax.plot(
            areal_density,
            equivalent_dose,
            linewidth=2,
            label=f"{energy:g} MeV",
        )

    ax.set_xlabel("Areal Density (g/cm²)")
    ax.set_ylabel("Equivalent Dose (Sv)")
    ax.set_title(f"{material} Equivalent Dose vs. Areal Density")
    ax.legend(title="Proton Energy")
    ax.grid(True, alpha=0.25)
    fig.tight_layout()

    if save_path is not None:
        Path(save_path).parent.mkdir(parents=True,exist_ok=True)
        fig.savefig(save_path, dpi=600, bbox_inches="tight")

    return fig, ax

