"""Deterministic, synthetic JPEG and PNG carving cases."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "recovery"))
from recovery_fixtures import entry, patch, image, cluster_offset, digest, command

DATA = cluster_offset(2)
SIZE = 34_089_472
BLOCK = 65536
PNG = b"\x89PNG\r\n\x1a\n"


def segment(marker, data):
    return bytes([255, marker]) + struct.pack(">H", len(data) + 2) + data


def jpeg(app=b"test \xff\xd9 inside APP", restart=False, stuffed=False, multi=False):
    # Full baseline stream for a constant 1x1 grayscale pixel, or a 16x8 restart scan.
    # DC and EOB have one Huffman symbol apiece. Bits after the coded data are padded with ones.
    height, width = (8, 16) if restart else (1, 1)
    components = 3 if multi else 1
    jfif = b"JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00"
    frame = struct.pack(">BHHB", 8, height, width, components)
    frame += b"".join(bytes([i + 1, 0x11, 0]) for i in range(components))
    counts = bytes([1] + [0] * 15)
    dc_counts = bytes([0] * 7 + [1] + [0] * 8) if stuffed else counts
    tables = b"\x00" + dc_counts + bytes([8 if stuffed else 0]) + b"\x10" + counts + b"\x00"
    result = (b"\xff\xd8" + segment(0xE0, jfif) + segment(0xE1, app) + segment(0xFE, b"fixture") +
              segment(0xDB, b"\0" + b"\x01" * 64) + segment(0xC0, frame) + segment(0xC4, tables))
    if restart:
        result += segment(0xDD, b"\x00\x01")
    for i in range(components):
        result += segment(0xDA, bytes([1, i + 1, 0, 0, 63, 0]))
        if restart:
            result += b"\x3f\xff\xd0\x3f"
        elif stuffed:
            result += b"\x00\xff\x00\x7f"
        else:
            result += b"\x3f"
    return result + b"\xff\xd9"


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def header(color=6, depth=8, width=1):
    return chunk(b"IHDR", struct.pack(">IIBBBBB", width, 1, depth, color, 0, 0, 0))


def png(large=False):
    pixels = b"\x00\xff\x00\x00\xff"
    compressed = zlib.compress(pixels)
    assert zlib.decompress(compressed) == pixels
    extra = chunk(b"vpAg", b"false IEND" + chunk(b"IEND", b"") + b"Q" * 5000) if large else b""
    return PNG + header() + extra + chunk(b"IDAT", compressed) + chunk(b"IEND", b"")


def run(program, path, folder, selection="all"):
    return command(program, path.parent, "carve", path.name, "--type", selection, "--output", folder)


def inventory(run_result):
    return {int(off): (kind, state, int(count or 0))
            for kind, off, state, count in re.findall(
                r"^(jpeg|png)-\d+ offset=(\d+) status=([A-Z_]+)(?: end=\d+ bytes=(\d+))?",
                run_result.stdout, re.M)}


def check_export(folder, kind, offset, data):
    path = folder / f"carved_{kind}_{offset}.{ 'jpg' if kind == 'jpeg' else 'png'}"
    expected = hashlib.sha256(data).hexdigest()
    assert path.stat().st_size == len(data) and path.read_bytes() == data and digest(path) == expected
    print(f"{kind} offset={offset} length={len(data)} SHA-256={expected}")
    return path


def quick_format(program, root):
    path = root / "quick-format.img"
    first, second = 100, 111
    active_jpeg, active_png = jpeg(), png()
    root_entries = [entry(1, first, len(active_jpeg), deleted=False),
                    entry(2, second, len(active_png), deleted=False)]
    image(path, root_entries, {first: 0x0FFFFFFF, second: 0x0FFFFFFF})
    known = {
        cluster_offset(first): ("jpeg", active_jpeg), cluster_offset(second): ("png", active_png),
        DATA + BLOCK - 1: ("jpeg", jpeg(restart=True)),
        DATA + 2 * BLOCK - 3: ("png", png(large=True)),
        DATA + 3 * BLOCK + 17: ("jpeg", jpeg(stuffed=True)),
        DATA + 4 * BLOCK + 19: ("jpeg", jpeg(multi=True)),
        DATA + 5 * BLOCK - 2000: ("png", png(large=True)),
        SIZE - len(active_png): ("png", active_png),
    }
    for off, (_, data) in known.items():
        patch(path, off, data)
    baseline = command(program, root, "list", path.name)
    assert baseline.returncode == 0 and "Entries reported: 2" in baseline.stdout
    # Synthetic metadata reset only. Preserve geometry, both reserved FAT entries and root EOC.
    for fat in (32 * 512, 544 * 512):
        with path.open("rb") as reader:
            reader.seek(fat)
            prefix = reader.read(12)
        patch(path, fat + 12, bytes(512 * 512 - 12))
        with path.open("rb") as reader:
            reader.seek(fat)
            assert reader.read(12) == prefix and reader.read(512 * 512 - 12) == bytes(512 * 512 - 12)
    patch(path, DATA, bytes(512))
    with path.open("rb") as reader:
        reader.seek(DATA)
        assert reader.read(512) == bytes(512)
        for off, (_, data) in known.items():
            reader.seek(off)
            assert reader.read(len(data)) == data
    for name in ("list", "deleted"):
        result = command(program, root, name, path.name)
        assert result.returncode == 0 and "Entries reported: 0" in result.stdout
    before = digest(path)
    folder = root / "output \u00fc\u011f\u0131 \u6771\u4eac"
    folder.mkdir()
    result = run(program, path, folder)
    assert result.returncode == 0 and not result.stderr, (result.stdout, result.stderr)
    assert "cannot establish decoding or original content integrity" in result.stdout
    assert inventory(result) == {off: (kind, "STRUCTURALLY_VALIDATED", len(data))
                                 for off, (kind, data) in known.items()}
    assert set(folder.iterdir()) == {check_export(folder, kind, off, data)
                                     for off, (kind, data) in known.items()}
    assert digest(path) == before
    print("Quick-format metadata reset and preserved input SHA-256:", before)


def rejection(program, root):
    path = root / "reject.img"
    image(path, [])
    valid_j, valid_p = jpeg(), png()
    embedded = jpeg(app=b"embed" + valid_j)
    progressive = valid_j.replace(b"\xff\xc0", b"\xff\xc2", 1)
    lost_crc = valid_p[:-1] + bytes([valid_p[-1] ^ 1])
    indexed = PNG + header(3, 1) + chunk(b"IDAT", zlib.compress(b"\x00\x00")) + chunk(b"IEND", b"")
    forbidden_palette = (PNG + header(0) + chunk(b"PLTE", b"\x01\x01\x01") +
                         chunk(b"IDAT", zlib.compress(b"\x00\x00")) + chunk(b"IEND", b""))
    split = (PNG + header() + chunk(b"IDAT", b"a") + chunk(b"tEXt", b"x\0y") +
             chunk(b"IDAT", b"b") + chunk(b"IEND", b""))
    indexed_data = zlib.compress(b"\x00\x00")
    indexed_ok = (PNG + header(3, 1) + chunk(b"PLTE", b"\x01\x02\x03") +
                  chunk(b"IDAT", indexed_data[:3]) + chunk(b"IDAT", indexed_data[3:]) +
                  chunk(b"IEND", b""))
    cases = [
        (b"\xff\xd8\xff\xe0\x00\x01", "MALFORMED"),
        (progressive, "UNSUPPORTED"),
        (jpeg(restart=True).replace(b"\xff\xd0", b"\xff\xd1", 1), "MALFORMED"),
        (jpeg(stuffed=True).replace(b"\xff\x00\x7f", b"\xff\xff\x00\x7f", 1), "MALFORMED"),
        (lost_crc, "MALFORMED"),
        (PNG + header(width=0), "MALFORMED"),
        (PNG + header() + chunk(b"IEND", b""), "MALFORMED"),
        (valid_p[:-12] + chunk(b"IEND", b"x"), "MALFORMED"),
        (PNG + header() + struct.pack(">I", 9 * 1024 * 1024) + b"vpAg", "RESOURCE_LIMIT"),
        (indexed, "MALFORMED"),
        (forbidden_palette, "MALFORMED"),
        (split, "MALFORMED"),
        (PNG + header() + chunk(b"APPL", b"x"), "UNSUPPORTED"),
        (embedded, "STRUCTURALLY_VALIDATED"),
        (indexed_ok, "STRUCTURALLY_VALIDATED"),
        (valid_p[:40] + b"OVERWRITTEN" + valid_p[51:], "MALFORMED"),
        (valid_p[:40] + bytes(25) + valid_p[65:], "MALFORMED"),
    ]
    for i, (payload, _) in enumerate(cases):
        patch(path, DATA + 513 + i * 512, payload)
    overwritten_start = DATA + 513 + 32 * 512
    patch(path, overwritten_start, b"X" * len(valid_p))
    fragment = valid_p[40:65]
    fragment_start = DATA + 513 + 40 * 512
    patch(path, fragment_start, fragment)
    with path.open("rb") as reader:
        reader.seek(fragment_start)
        assert reader.read(len(fragment)) == fragment
    embedded_start = DATA + 513 + 13 * 512
    output = root / "out"
    output.mkdir()
    before = digest(path)
    result = run(program, path, output)
    assert result.returncode == 0 and not result.stderr, (result.stdout, result.stderr)
    table = inventory(result)
    for index, (_, expected) in enumerate(cases):
        off = DATA + 513 + index * 512
        assert table[off][1] == expected, (index, result.stdout)
    assert table[embedded_start + embedded.find(valid_j, 2)][1] == "OVERLAPPING"
    assert overwritten_start not in table and fragment_start not in table
    assert len(list(output.iterdir())) == 2 and digest(path) == before

    for kind, original, keep in (("jpeg", valid_j, len(valid_j) - 1),
                                 ("png", valid_p, len(valid_p) - 2)):
        path = root / f"truncated-{kind}.img"
        image(path, [])
        offset = SIZE - keep
        # The missing bytes exist only in trailing image space outside the declared volume.
        patch(path, offset, original)
        before = digest(path)
        fresh = root / f"out-{kind}"
        fresh.mkdir()
        result = run(program, path, fresh, kind)
        assert result.returncode == 0 and inventory(result)[offset][1] == "TRUNCATED", result.stdout
        assert not list(fresh.iterdir()) and digest(path) == before
    print("Malformed, unsupported, overwritten, fragmented, embedded and volume-boundary fixtures passed.")


def security(program, root):
    path = root / "race.img"
    image(path, [])
    off = DATA + 53
    patch(path, off, jpeg())
    patch(path, off + 512, png())
    before = digest(path)
    folder = root / "out"
    folder.mkdir()
    target = folder / f"carved_jpeg_{off}.jpg"
    target.write_bytes(b"existing")
    result = run(program, path, folder)
    assert result.returncode == 1 and "output already exists" in result.stderr and target.read_bytes() == b"existing"
    second = check_export(folder, "png", off + 512, png())
    second.unlink()
    target.unlink()
    with ThreadPoolExecutor(max_workers=2) as pool:
        jobs = [pool.submit(run, program, path, folder, "jpeg") for _ in range(2)]
        results = [job.result() for job in jobs]
    assert sorted(r.returncode for r in results) == [0, 1]
    assert check_export(folder, "jpeg", off, jpeg()) == target
    assert list(folder.iterdir()) == [target]
    assert digest(path) == before
    empty = root / "empty.img"
    image(empty, [])
    result = run(program, empty, folder)
    assert result.returncode == 0 and "Candidates: 0" in result.stdout and list(folder.iterdir()) == [target]
    for options in ([], ["--type", "gif", "--output", "out"], ["--type", "all", "--type", "png"],
                    ["--raw-image", "true", "--output", "out"]):
        assert command(program, root, "carve", path.name, *options).returncode == 2
    for bad in ("missing", "race.img", "x/../out", "file:stream"):
        assert run(program, path, bad).returncode == 1
    invalid = root / "invalid.img"
    invalid.write_bytes(b"invalid")
    assert run(program, invalid, folder).returncode == 1
    dense = root / "dense.img"
    image(dense, [])
    patch(dense, DATA, b"\xff\xd8\x00" * 1025)
    before = digest(dense)
    result = run(program, dense, folder, "jpeg")
    assert result.returncode == 3 and "Scan status: incomplete" in result.stdout
    assert "signature count limit" in result.stderr and list(folder.iterdir()) == [target] and digest(dense) == before
    print("Collision, partial batch, concurrency, resource exhaustion, empty scan and invalid paths passed.")


def unit(program, root):
    path = root / "bounded.img"
    image(path, [])
    patch(path, DATA + 23, jpeg())
    patch(path, DATA + 100 * 512 + 11, png())
    with path.open("rb") as source:
        expected_prefix = source.read(DATA + 29)
    (root / "output").mkdir()
    result = command(program, root)
    print(result.stdout, end="")
    if result.returncode:
        print(result.stderr, file=sys.stderr, end="")
    else:
        # The callback changes the timestamp, then the short-read case truncates this fixture.
        assert path.read_bytes() == expected_prefix
    return result.returncode


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--case", choices=("quick_format", "rejection", "security", "unit"), required=True)
    args = parser.parse_args()
    work = args.work.resolve(strict=True)
    assert (args.source.resolve(strict=True) / "build").resolve() in work.parents
    with tempfile.TemporaryDirectory(prefix="carving-", dir=work) as scratch:
        root = Path(scratch)
        if args.case == "unit":
            return unit(args.program, root)
        cases = {"quick_format": quick_format, "rejection": rejection, "security": security}
        cases[args.case](args.program, root)
    return 0


if __name__ == "__main__":
    sys.exit(main())
