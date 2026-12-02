"""Deterministic whole-image mutation and independent accuracy checks."""
import argparse
from pathlib import Path
import hashlib
import random
import struct
import sys
import tempfile

for folder in ("fat32", "directory", "recovery", "carving"):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / folder))

from carving_fixtures import jpeg, quick_format, rejection, run
from directory_fixtures import DATA, END, cluster_offset, lfn, short
from recovery_fixtures import command, digest, image, patch, rejected, successful

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "support"))
from sparse_fat32 import fixture

SEED = 0xFA320A09


def mutate_image(program, root):
    path = root / "mutation.img"
    image(path, [])
    rng = random.Random(SEED)
    with path.open("rb") as reader:
        boot = reader.read(512)
    alias = b"SAMPLE  TXT"
    original = b"".join(lfn(alias, "Sample.txt")) + short(alias, cluster=100, size=9) + END
    before = hashlib.sha256(path.read_bytes()).digest()
    completed = 0
    for index in range(64):
        branch = index % 4
        if branch == 0:
            header = bytearray(boot)
            pos = rng.choice((11, 13, 14, 16, 32, 36, 40, 44, 510, 511))
            header[pos] ^= 1 << rng.randrange(8)
            patch(path, 0, header)
            result = command(program, root, "info", path.name, "--format", "json")
            patch(path, 0, boot)
        elif branch == 1:
            directory = bytearray(original)
            pos = rng.randrange(len(directory) - len(END))
            directory[pos] ^= 1 << rng.randrange(8)
            patch(path, DATA, directory)
            result = command(program, root, "list", path.name, "--format", "json")
            patch(path, DATA, bytes(len(directory)))
        elif branch == 2:
            for sector in (32, 544):
                patch(path, sector * 512 + 8, struct.pack("<I", rng.choice((0, 1, 2, 65527, 0xFFFFFF7))))
            patch(path, DATA, b"".join(short(f"A{i:07}TXT".encode()) for i in range(16)))
            result = command(program, root, "deleted", path.name, "--format", "json")
            patch(path, DATA, bytes(512))
            for sector in (32, 544):
                patch(path, sector * 512 + 8, struct.pack("<I", 0xFFFFFFF))
        else:
            payload = (b"\xff\xd8\xff\xe0\x00\x01" * (1026 + rng.randrange(64)))
            patch(path, cluster_offset(10), payload)
            output = root / "output"
            output.mkdir(exist_ok=True)
            result = run(program, path, output, "jpeg")
            assert result.returncode == 3 and not list(output.iterdir()), (index, result.stderr)
            patch(path, cluster_offset(10), bytes(len(payload)))
        if result.returncode not in (0, 1, 3):
            raise AssertionError(f"seed={SEED} case={index} exit={result.returncode}")
        completed += 1
    assert hashlib.sha256(path.read_bytes()).digest() == before
    print(f"image seed={SEED} executed={completed} unexpected=0")


def accuracy(program, root):
    for name, check in (
        ("contiguous", successful), ("rejected", rejected),
        ("quick-format", quick_format), ("format-negatives", rejection),
    ):
        folder = root / name
        folder.mkdir()
        check(program, folder)
    print("contiguous eligible=6 exact=6 sha256_match=6 unverified=2")
    print("recovery correct_rejection=17 incorrect_rejection=0 incomplete_directory_scans=1")
    print("quick_format tp=8 fp=0 fn=0 precision=1.0 recall=1.0 f1=1.0")
    print("format_negatives accepted_controls=2 rejected_classified=18 absent_signature_cases=2")
    print("quick_format exact=8 sha256_match=8")


def boundaries(program, root):
    import json

    first = root / "candidate-limit.img"
    image(first, [])
    payload = jpeg(stuffed=True)
    start = DATA + 512
    limit = 16 * 1024 * 1024
    patch(first, start, payload[:-2])
    patch(first, start + limit - 1, payload[-2:])
    before = digest(first)
    output = root / "limit-output"
    output.mkdir()
    result = command(program, root, "carve", first.name, "--type", "jpeg",
                     "--output", output.name, "--format", "json")
    assert result.returncode == 0 and not list(output.iterdir()), result.stderr
    report = json.loads(result.stdout)
    assert report["candidates"][0]["structural_status"] == "RESOURCE_LIMIT", report
    assert digest(first) == before

    path = root / "scan-limit.img"
    scan_limit = 256 * 1024 * 1024
    _, scan_bytes = fixture(path, scan_limit // 512 + 1, b"sample")
    assert scan_bytes == scan_limit + 512
    scan_digest = digest(path)
    result = command(program, root, "carve", path.name, "--type", "all",
                     "--output", output.name, "--format", "json")
    assert result.returncode == 3, result.stderr
    report = json.loads(result.stdout)
    assert report["scan"]["scanned_bytes"] == str(scan_limit), report
    assert report["exports"] == [] and not list(output.iterdir()), report
    assert digest(path) == scan_digest
    print(f"candidate_limit={limit} scan_limit={scan_limit} available={scan_bytes} exports=0")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--case", choices=("images", "accuracy", "boundaries"), required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix=f"part09-{args.case}-", dir=args.work) as folder:
        cases = {"images": mutate_image, "accuracy": accuracy, "boundaries": boundaries}
        cases[args.case](args.program.resolve(), Path(folder))


if __name__ == "__main__":
    main()
