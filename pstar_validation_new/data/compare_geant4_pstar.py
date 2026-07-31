from pathlib import Path
import re

import matplotlib.pyplot as plt
import numpy as np
import pandas as pd


DATA_DIR = Path(__file__).resolve().parent

GEANT4_STOPPING_POWER_PATH = DATA_DIR / "stopping_power_results.csv"

PSTAR_PATHS = {
    "HDPE": DATA_DIR / "hdpe_pstar_data.txt",
    "Kapton": DATA_DIR / "kapton_pstar_data.txt",
}

PLOT_PATHS = {
    ("HDPE", "PSTAR_StoppingPower"): DATA_DIR / "HDPE_Stopping_Power.png",
    ("HDPE", "PSTAR_Range"): DATA_DIR / "HDPE_CSDA_Range.png",
    ("Kapton", "PSTAR_StoppingPower"): DATA_DIR / "Kapton_Stopping_Power.png",
    ("Kapton", "PSTAR_Range"): DATA_DIR / "Kapton_CSDA_Range.png",
}


def load_geant4_stopping_power(material):
    df = pd.read_csv(GEANT4_STOPPING_POWER_PATH)
    df = df[df["Material"].str.lower() == material.lower()]

    if df.empty:
        raise ValueError(f"No GEANT4 data found for {material}")

    return df[["Energy_MeV", "MassStoppingPower_MeVcm2g"]].rename(
        columns={"MassStoppingPower_MeVcm2g": "GEANT4"}
    )


def load_pstar_data(path):
    rows = []

    with path.open("r", encoding="utf-8") as file:
        for line in file:
            parts = line.split()

            if len(parts) >= 3:
                try:
                    energy = float(parts[0])
                    stopping_power = float(parts[1])
                    csda_range = float(parts[2])
                    rows.append((energy, stopping_power, csda_range))
                except ValueError:
                    continue

    if not rows:
        raise ValueError(f"No numeric PSTAR data found in {path}")

    return pd.DataFrame(
        rows,
        columns=["Energy_MeV", "PSTAR_StoppingPower", "PSTAR_Range"]
    )


def calculate_csda_range(stopping_power, pstar_range_at_5):
    energy = stopping_power["Energy_MeV"].to_numpy()
    values = stopping_power["GEANT4"].to_numpy()

    dense_energy = np.linspace(5, energy[-1], 4000)
    dense_values = np.interp(dense_energy, energy, values)

    integral = np.concatenate((
        [0],
        np.cumsum(
            0.5
            * (1 / dense_values[:-1] + 1 / dense_values[1:])
            * np.diff(dense_energy)
        )
    ))

    range_values = pstar_range_at_5 + np.interp(
        energy, dense_energy, integral
    )

    return pd.DataFrame({
        "Energy_MeV": energy,
        "GEANT4": range_values
    })


def fractional_rmse(pstar, geant4):
    return np.sqrt(np.mean((geant4 - pstar) ** 2)) / np.sqrt(
        np.mean(pstar ** 2)
    )


def compare(material, quantity, pstar_column, geant4, pstar):
    merged = pd.merge(
        pstar[["Energy_MeV", pstar_column]],
        geant4,
        on="Energy_MeV",
        how="inner"
    )

    if merged.empty:
        raise ValueError(f"No matching energy points found for {material}")

    pstar_values = merged[pstar_column].to_numpy()
    geant4_values = merged["GEANT4"].to_numpy()

    error = fractional_rmse(pstar_values, geant4_values)

    plt.figure(figsize=(7, 5))
    plt.plot(
        merged["Energy_MeV"],
        pstar_values,
        marker="o",
        label="PSTAR"
    )
    plt.plot(
        merged["Energy_MeV"],
        geant4_values,
        marker="s",
        label="GEANT4"
    )

    plt.xlabel("Kinetic Energy (MeV)")
    plt.ylabel(quantity)
    plt.title(f"{material}: GEANT4 vs. PSTAR")
    plt.legend()
    plt.tight_layout()

    plot_path = PLOT_PATHS[(material, pstar_column)]
    plt.savefig(
        plot_path,
        dpi=600,
        bbox_inches="tight",
        facecolor="white",
        edgecolor="none",
    )

    return error


def main():
    pstar_data = {
        material: load_pstar_data(path)
        for material, path in PSTAR_PATHS.items()
    }

    results = {}

    for material in ["HDPE", "Kapton"]:
        geant4_sp = load_geant4_stopping_power(material)
        pstar = pstar_data[material]

        range_at_5 = pstar.loc[
            pstar["Energy_MeV"] == 5,
            "PSTAR_Range"
        ].iloc[0]

        geant4_range = calculate_csda_range(
            geant4_sp,
            range_at_5
        )

        sp_error = compare(
            material,
            "Mass Stopping Power (MeV cm²/g)",
            "PSTAR_StoppingPower",
            geant4_sp,
            pstar
        )

        range_error = compare(
            material,
            "CSDA Range (g/cm²)",
            "PSTAR_Range",
            geant4_range,
            pstar
        )

        results[material] = {
            "Stopping Power Fractional RMSE": sp_error,
            "CSDA Range Fractional RMSE": range_error
        }

    print("\nFractional RMSE:")
    for material, errors in results.items():
        print(f"\n{material}")
        print(
            f"  Stopping Power: "
            f"{errors['Stopping Power Fractional RMSE']:.6f}"
        )
        print(
            f"  CSDA Range: "
            f"{errors['CSDA Range Fractional RMSE']:.6f}"
        )

    plt.show()


if __name__ == "__main__":
    main()