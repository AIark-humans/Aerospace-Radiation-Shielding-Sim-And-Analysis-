import numpy as np
import matplotlib.pyplot as plt
import csv
from scipy.optimize import curve_fit
from scipy.integrate import quad


# Illustrative cumulative fluence inputs, historically labeled JPL 1991.
# Exact mission duration/confidence curve not recorded; 100 MeV zero is
# an assumed endpoint, not a measured JPL value. See README for scope.
fluence_data = {
    1: 2.9e11,
    4: 1.0e11,
    10: 3.8e10,
    30: 11.0e9,
    60: 5.0e9,
    100: 0
}

def power_law(x, a, b):
    return a * x**(-b)

def show_energy_bins():
    # 1. Sort cumulative fluence data
    known_energy = np.array(sorted(fluence_data.keys()), dtype=float)
    cumulative_fluence = np.array([fluence_data[e] for e in known_energy], dtype=float)

    # 2. Calculate integrated fluence within each energy bin
    # Since the data are cumulative fluences F(>E),
    # subtract consecutive values to obtain the fluence
    # contained within each energy interval.

    bin_fluence = (cumulative_fluence[:-1] - cumulative_fluence[1:])


    # 3. Calculate energy-bin widths
    delta_energy = (known_energy[1:] - known_energy[:-1])

    # 4. Calculate reconstructed fluence density
    # height = area / width
    # This gives the average fluence density
    # within each energy bin.
    fluence_density = (bin_fluence / delta_energy)

    # 5. Create plot
    fig, ax = plt.subplots(figsize=(10, 6))

    # 6. Plot reconstructed Riemann-sum rectangles
    midpoints = (known_energy[:-1] + known_energy[1:]) / 2.0
    values = fluence_density

    for left, right, height in zip(known_energy[:-1], known_energy[1:], fluence_density):
        midpoint = (left + right) / 2.0
        ax.bar(midpoint, height, width=right - left, align="center", alpha=0.3, edgecolor="black")

    # 7. Format plot
    ax.set_xlabel("Proton Energy (MeV)")
    ax.set_ylabel("Fluence Density (cm⁻² MeV⁻¹)")
    ax.set_title("Reconstruction of SEP Fluence Energy Bins")
    ax.grid(True, alpha=0.25)

    plt.tight_layout()
    plt.savefig("Analysis\\graphs\\sep_fluence_energy_bins.png", dpi=600)
    plt.show()

    return midpoints, values

def model_fluence(midpoints, values):

    # Initial guess
    initial_guess = [1e11, 1.0]

    params, covariance = curve_fit(
        power_law,
        midpoints,
        values,
        p0=initial_guess,
        maxfev=10000
    )

    a, b = params

    print(f"a = {a:.4e}")
    print(f"b = {b:.4f}")

    x_fit = np.linspace(min(midpoints), max(midpoints), 500)
    y_fit = power_law(x_fit, a, b)

    plt.figure(figsize=(10, 6))
    plt.plot(midpoints, values, 'o', label='Reconstructed Fluence Density')

    plt.plot(x_fit, y_fit, '-', label=f'Power-law Fit: $y={a:.2e}x^{{-{b:.2f}}}$')
    plt.xlabel("Proton Energy (MeV)")
    plt.ylabel("Fluence Density (cm⁻² MeV⁻¹)")
    plt.title("Fluence Density vs. Proton Energy with Power-Law Fit")
    plt.legend()
    plt.grid(alpha=0.25)

    plt.tight_layout()
    plt.savefig("Analysis\\graphs\\sep_fluence_power_law_fit.png", dpi=600)
    plt.show()


    return a, b

def calculate_weights(E_min, E_max, E_measure, a, b):
    total, _ = quad(lambda E: power_law(E, a, b), E_min, E_max)
    measured, _ = quad(lambda E: power_law(E, a, b), E_measure-2.5, E_measure+2.5)
    weight = measured/total
    return weight

def calculate_all_weights(E_min, E_max, a, b):
    weights = []
    for E_measure in range(20, 80, 5):
        weight = calculate_weights(E_min, E_max, E_measure, a, b)
        weights.append(weight)
    return weights

def write_weights_to_csv(weights, output_csv="Analysis\\tables\\sep_weights.csv"):
    with open(output_csv, "w", newline="") as csvfile:
        writer = csv.writer(csvfile)
        writer.writerow(["Energy (MeV)", "Weight"])
        for E_measure, weight in zip(range(20, 80, 5), weights):
            writer.writerow([E_measure, weight])