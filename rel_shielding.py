from collections import defaultdict
from csv import DictReader, DictWriter
from pathlib import Path


def parse_thickness(value):
    """
    Converts a thickness value to float.
    Returns None if the CSV cell is empty or invalid.
    """
    value = value.strip()

    if not value:
        return None

    return float(value)


def compare_shielding(r_areal_density, mut_areal_density):
    return r_areal_density/mut_areal_density
    


def write_shielding_comparison(data_csv, r_mat, output_path, weights):
    materials = defaultdict(dict)

    # Read CSV data
    with Path(data_csv).open(newline="", encoding="utf-8") as file:

        reader = DictReader(file)
        for row in reader:
            material = row["Material"]
            energy = float(row["Energy (MeV)"])
            areal_density = parse_thickness(row["Plateau Start Areal Density (g/cm^2)"])
            materials[material][energy] = areal_density

    # Check reference material exists
    if r_mat not in materials:
        raise ValueError(f"{r_mat} missing from CSV")
    results = []

    # Compare every material against reference material
    for material in materials:

        # Don't compare reference material against itself
        if material == r_mat:
            continue

        weighted_score = 0.0
        weight_sum = 0.0

        # Loop through reference material energies
        for energy, ref_areal_density in (
            materials[r_mat].items()
        ):

            # Skip excluded energies
            if energy in {5, 10, 15}:
                continue

            # Skip missing reference thickness
            if ref_areal_density is None:
                continue

            # Skip if candidate material
            # doesn't have this energy
            if energy not in materials[material]:
                continue

            mut_areal_density = (
                materials[material][energy]
            )

            # Skip missing candidate thickness
            if mut_areal_density is None:
                continue

            # Get weight for this energy
            weight = weights.get(energy)

            # Skip if no weight exists
            if weight is None:
                continue

            # Calculate shielding comparison
            score = compare_shielding(
                ref_areal_density,
                mut_areal_density
            )

            # Add weighted contribution
            weighted_score += (
                score * weight
            )

            # Track weights actually used
            weight_sum += weight

        # Ensure at least one valid comparison exists
        if weight_sum == 0:
            raise ValueError(
                f"No valid energy comparisons "
                f"found for {material}"
            )

        # Normalize using only valid energy points
        weighted_score /= weight_sum

        results.append({
            "material": material,
            "reference_material": r_mat,
            "weighted_shielding_factor": (
                weighted_score
            )
        })

    # Write results to CSV
    with Path(output_path).open(
        "w",
        newline="",
        encoding="utf-8"
    ) as file:

        writer = DictWriter(
            file,
            fieldnames=[
                "material",
                "reference_material",
                "weighted_shielding_factor"
            ]
        )

        writer.writeheader()
        writer.writerows(results)