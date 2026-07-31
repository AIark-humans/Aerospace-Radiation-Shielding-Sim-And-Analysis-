from pathlib import Path
import csv


def combine_shielding_csvs(parent_directory, output_file):
    """
    Combines all shielding_parameter_sweep.csv files found inside
    AeroSpaceSim* folders.

    Keeps only one header row.
    """

    parent_directory = Path(parent_directory)
    output_file = Path(output_file)

    csv_files = []

    # Find all matching CSV files
    for folder in parent_directory.iterdir():

        if folder.is_dir() and folder.name.startswith("AeroSpaceSim"):

            csv_path = folder / "data" / "shielding_parameter_sweep.csv"

            if csv_path.exists():
                csv_files.append(csv_path)


    if not csv_files:
        raise FileNotFoundError(
            "No shielding_parameter_sweep.csv files found"
        )


    print(f"Found {len(csv_files)} files")


    # Combine files
    with output_file.open(
        "w",
        newline="",
        encoding="utf-8"
    ) as output:

        writer = None

        for index, csv_file in enumerate(csv_files):

            print(f"Processing: {csv_file}")

            with csv_file.open(
                "r",
                newline="",
                encoding="utf-8"
            ) as input_file:

                reader = csv.reader(input_file)

                header = next(reader)


                # Create writer using first header
                if writer is None:
                    writer = csv.writer(output)
                    writer.writerow(header)


                # Write only data rows
                for row in reader:
                    writer.writerow(row)


    print(f"Combined file saved to: {output_file}")