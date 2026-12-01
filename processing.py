from pathlib import Path
import csv

# Geant4 base units: MeV, mm, ns. 1 Gy = 1 J/kg =
# 6.241509074e12 MeV / 6.241509074e24 internal mass units.
GRAY_INTERNAL = 1e-12

def combine_shielding_csvs(parent_directory, output_file):
    """Normalize legacy and current exports without changing archived inputs."""
    paths = sorted(Path(parent_directory).glob("AeroSpaceSim*/data/shielding_parameter_sweep.csv"))
    if not paths:
        raise FileNotFoundError("No shielding sweep CSVs found")
    rows = []
    for path in paths:
        with path.open(newline="", encoding="utf-8-sig") as stream:
            for row in csv.DictReader(stream):
                if "equivalent_dose_Sv" not in row:
                    for old, new in (
                        ("proton_dose_organ", "proton_dose_organ_Gy"),
                        ("neutron_dose_organ", "neutron_dose_organ_Gy"),
                        ("gamma_dose_organ", "gamma_dose_organ_Gy"),
                        ("equivalent_dose", "equivalent_dose_Sv"),
                    ):
                        row[new] = float(row.pop(old)) / GRAY_INTERNAL
                    # The legacy second moment is a sum over particle types,
                    # not whole events. It cannot be corrected from totals.
                    row.pop("total_energy_deposited_organ_squared_MeV", None)
                    row["total_energy_deposited_organ_squared_MeV2"] = ""
                    row["equivalent_dose_squared_Sv2"] = ""
                rows.append(row)
    fields = list(dict.fromkeys(key for row in rows for key in row))
    output = Path(output_file)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
