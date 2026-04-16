#!/usr/bin/env python3

import argparse
import csv
import struct
from decimal import Decimal, ROUND_HALF_UP
from pathlib import Path


PATTERN_REGION_BYTES = 0x100000
IRIS_DATASET_OFFSET = 0x00200000
MNIST_DATASET_OFFSET = 0x00400000
IRIS_FLASH_MAGIC = 0x49524953
IRIS_FLASH_VERSION = 1
IRIS_INPUT_DIM = 4
IRIS_LABEL_ENCODING_SPECIES = 0
IRIS_HEADER_FORMAT = "<8I"
IRIS_RECORD_FORMAT = "<4iI"
MNIST_FLASH_MAGIC = 0x4D4E5354
MNIST_FLASH_VERSION = 1
MNIST_INPUT_DIM = 784
MNIST_LABEL_ENCODING_DIGIT = 0
MNIST_HEADER_FORMAT = "<8I"
MNIST_RECORD_FORMAT = "<784BI"
IRIS_LABELS = {
    "Iris-setosa": 0,
    "Iris-versicolor": 1,
    "Iris-virginica": 2,
}


def fp_from_decimal_string(text: str) -> int:
    value = Decimal(text) * Decimal(1 << 16)
    return int(value.quantize(Decimal("1"), rounding=ROUND_HALF_UP))


def build_iris_dataset_blob(csv_path: Path) -> bytes:
    records = []

    with csv_path.open(newline="", encoding="utf-8") as csv_file:
        reader = csv.DictReader(csv_file)
        for row in reader:
            features = (
                fp_from_decimal_string(row["SepalLengthCm"]),
                fp_from_decimal_string(row["SepalWidthCm"]),
                fp_from_decimal_string(row["PetalLengthCm"]),
                fp_from_decimal_string(row["PetalWidthCm"]),
            )
            label = IRIS_LABELS[row["Species"]]
            records.append(struct.pack(IRIS_RECORD_FORMAT, *features, label))

    header = struct.pack(
        IRIS_HEADER_FORMAT,
        IRIS_FLASH_MAGIC,
        IRIS_FLASH_VERSION,
        len(records),
        IRIS_INPUT_DIM,
        struct.calcsize(IRIS_RECORD_FORMAT),
        IRIS_LABEL_ENCODING_SPECIES,
        0,
        0,
    )
    return header + b"".join(records)


def build_mnist_dataset_blob(csv_path: Path) -> bytes:
    records = []

    # Some one-liner generators accidentally write literal "\\n" between records.
    # Normalize that format to plain CSV lines so generation remains robust.
    csv_text = csv_path.read_text(encoding="utf-8")
    if "\n" not in csv_text and "\\n" in csv_text:
        csv_text = csv_text.replace("\\n", "\n")

    reader = csv.reader(csv_text.splitlines())
    for row in reader:
        if not row:
            continue
        label = int(row[0])
        pixels = [int(pixel) for pixel in row[1:1 + MNIST_INPUT_DIM]]
        if len(pixels) != MNIST_INPUT_DIM:
            raise ValueError(f"Expected {MNIST_INPUT_DIM} pixels, got {len(pixels)}")
        records.append(struct.pack(MNIST_RECORD_FORMAT, *pixels, label))

    header = struct.pack(
        MNIST_HEADER_FORMAT,
        MNIST_FLASH_MAGIC,
        MNIST_FLASH_VERSION,
        len(records),
        MNIST_INPUT_DIM,
        struct.calcsize(MNIST_RECORD_FORMAT),
        MNIST_LABEL_ENCODING_DIGIT,
        0,
        0,
    )
    return header + b"".join(records)


def write_pattern_region(output_file) -> None:
    for offset in range(0, PATTERN_REGION_BYTES, 4):
        check = 0xDEADBEEF - offset
        output_file.write(check.to_bytes(4, "little"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(
        description="Generate a binary file for SPI tests plus TinySNN Iris and MNIST datasets")
    parser.add_argument("--outfile", type=str, default="spiflash.img", help="Output file")
    parser.add_argument(
        "--iris-csv",
        type=str,
        default=str((Path(__file__).resolve().parent / "tinysnn/examples/iris/data/iris.csv")),
        help="Path to the Iris CSV dataset",
    )
    parser.add_argument(
        "--mnist-csv",
        type=str,
        default=str((Path(__file__).resolve().parent / "tinysnn/examples/mnist/data/mnist_test.csv")),
        help="Path to the MNIST CSV dataset",
    )
    args = parser.parse_args()

    outfile = Path(args.outfile)
    iris_csv = Path(args.iris_csv)
    mnist_csv = Path(args.mnist_csv)
    iris_blob = build_iris_dataset_blob(iris_csv)
    mnist_blob = build_mnist_dataset_blob(mnist_csv)

    with outfile.open("wb") as output_file:
        write_pattern_region(output_file)
        output_file.seek(IRIS_DATASET_OFFSET)
        output_file.write(iris_blob)
        output_file.seek(MNIST_DATASET_OFFSET)
        output_file.write(mnist_blob)
