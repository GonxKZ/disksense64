"""Reads files.json and files.csv as any other program would, and fails unless they have exactly the files of "truth".

Each line of "truth" has the path of a file, as the hexadecimal digits of its bytes, and its size.
"""

import base64
import csv
import json


def path_of(shown, encoded):
    return base64.b64decode(encoded, validate=True) if encoded else shown.encode()


with open("truth", encoding="ascii") as file:
    truth = [(bytes.fromhex(path), int(size)) for path, size in (line.split() for line in file)]

with open("files.json", encoding="utf-8") as file:
    from_json = [(path_of(entry["path"], entry.get("path_base64")), entry["size"]) for entry in json.load(file)]
assert from_json == truth, "files.json does not have the same files"

with open("files.csv", encoding="utf-8", newline="") as file:
    from_csv = [(path_of(row["path"], row["path_base64"]), int(row["size"])) for row in csv.DictReader(file)]
assert from_csv == truth, "files.csv does not have the same files"

print(f"{len(truth)} files")
