from collections import defaultdict
from csv import DictReader
from pathlib import Path

import matplotlib.pyplot as plt


def plot_plateau_start_vs_energy(input_csv, output_path=None):
    input_path = Path(input_csv)

    if output_path is None:
        output_path = (input_path.parent.parent / "graphs" / "all_materials_plateau_start_vs_energy.png")

    output_path = Path(output_path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    grouped_points = defaultdict(dict)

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

            if energy <= 10:
                continue

            value = (row.get("Plateau Start Areal Density (g/cm^2)", "") or "").strip()
            if not value:
                continue

            try:
                areal_density = float(value)
            except ValueError:
                continue

            grouped_points[material][energy] = areal_density

    if not grouped_points:
        raise ValueError("No valid plateau-start data found for energies > 10 MeV.")

    shared_energies = set.intersection(*(set(points.keys()) for points in grouped_points.values()))

    if not shared_energies:
        raise ValueError("No energies have valid plateau-start data for every material.")

    fig, ax = plt.subplots(figsize=(8, 5))

    for material, points in sorted(grouped_points.items()):
        ordered_energies = sorted(shared_energies)
        areal_densities = [points[energy] for energy in ordered_energies]

        ax.plot(
            ordered_energies,
            areal_densities,
            marker="o",
            linewidth=2,
            label=material,
        )

    ax.set_xlabel("Incident Proton Energy (MeV)")
    ax.set_ylabel("Stopping Areal Density (g/cm²)")
    ax.set_title("Stopping Areal Density vs. Incident Proton Energy")
    ax.grid(True, alpha=0.25)
    ax.legend(title="Material")
    fig.tight_layout()

    fig.savefig(output_path, dpi=600, bbox_inches="tight")
    plt.close(fig)

    return str(output_path)


def plot_f_for_energies(input_csv, weights, output_path=None):

    input_path = Path(input_csv)

    if output_path is None:
        output_path = (input_path.parent.parent/ "graphs"/ "all_materials_f_for_energies.png")

    output_path = Path(output_path)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    grouped_points = defaultdict(dict)

    with input_path.open(newline="", encoding="utf-8") as csv_file:
        reader = DictReader(csv_file)
        for row in reader:
            material = (
                row.get("Material") or "").strip()
            if not material:
                continue
            try:
                energy = float(row["Energy (MeV)"])
            except (TypeError, ValueError):
                continue
            if energy <= 15:
                continue
            value = (row.get("Plateau Start Areal Density (g/cm^2)","") or "").strip()
            if not value:
                continue
            try:
                areal_density = float(value)
            except ValueError:
                continue
            grouped_points[material][energy] = areal_density
    if not grouped_points:
        raise ValueError("No valid plateau-start data found " "for energies > 15 MeV.")
    # Find energies shared by every material
    shared_energies = set.intersection(*(set(points.keys()) for points in grouped_points.values()))
    if not shared_energies:
        raise ValueError("No energies have valid plateau-start ""data for every material.")
    reference_material = "HDPE"

    if reference_material not in grouped_points:
        raise ValueError("HDPE is required as the reference ""material for the f plot.")

    reference_points = (grouped_points[reference_material])

    shared_energies = sorted(shared_energies)

    # Calculate f(E)
    normalized_points = {}

    for material, points in (grouped_points.items()):
        normalized_points[material] = {
            energy:
                reference_points[energy]
                / points[energy]

            for energy in shared_energies
        }


    # Create plot
    fig, ax = plt.subplots(figsize=(8, 5))

    # Secondary y-axis for SEP weights
    ax_weights = ax.twinx()

    # Get weights corresponding to shared energies
    valid_weight_energies = [energy for energy in shared_energies if energy in weights]
    valid_weights = [weights[energy] for energy in valid_weight_energies]

    # Plot weights as bars
    ax_weights.bar(valid_weight_energies, valid_weights, width=3, alpha=0.25, label="SEP Weight", zorder=1)

    # Plot f curves
    for material, points in sorted(normalized_points.items()):
        areal_densities = [points[energy] for energy in shared_energies]
        ax.plot(shared_energies, areal_densities, marker="o", linewidth=2, label=material, zorder=3)

    # Left axis: f
    ax.set_xlabel("Incident Proton Energy (MeV)")
    ax.set_ylabel("f(E)")
    ax.set_title("f(E) vs. Incident Proton Energy")


    # Right axis: SEP weights
    ax_weights.set_ylabel("SEP Energy Weight")
    ax_weights.set_ylim(0, max(valid_weights) * 1.25)

    # Grid
    ax.grid(True, alpha=0.25)


    # Combine legends from both axes
    handles1, labels1 = (ax.get_legend_handles_labels())
    handles2, labels2 = (ax_weights.get_legend_handles_labels())
    ax.legend(handles1 + handles2, labels1 + labels2, title="Material / Weight", loc="best")
    fig.tight_layout()
    fig.savefig(output_path, dpi=600, bbox_inches="tight")
    plt.close(fig)

    return str(output_path)