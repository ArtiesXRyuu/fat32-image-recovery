"""Generate deterministic FAT32 fixtures and run tests against the local build."""

import argparse
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


EOC = 0x0FFFFFFF
FAT_ENTRIES = {
    2: EOC, 3: 4, 4: EOC, 5: 9, 6: 6, 7: 8, 8: 7, 9: 10, 10: EOC,
    11: 0xF0000000, 12: 0x0FFFFFF7, 13: 0x0FFFFFF0, 14: 65527, 15: 1,
    16: EOC, 17: 0xAFFFFFFF, 18: 0x0FFFFFF8,
}


def boot_sector(bps=512, fat_sectors=512, clusters=65525, root=2, flags=0):
    data = bytearray(bps)
    data[:3] = b"\xEB\x58\x90"
    data[3:11] = b"FIXTURE "
    struct.pack_into("<HBHBHHBH", data, 11, bps, 1, 32, 2, 0, 0, 0xF8, 0)
    struct.pack_into("<HHI", data, 24, 63, 255, 2048)
    struct.pack_into("<IIHHIHH", data, 32, 32 + 2 * fat_sectors + clusters,
                     fat_sectors, flags, 0, root, 1, 6)
    data[66] = 0x29
    struct.pack_into("<I", data, 67, 0x78563412)
    data[71:82] = b"A\x1BB        "
    data[82:90] = b"FAT32   "
    data[510:512] = b"\x55\xAA"
    return data


def fsinfo_sector(bps, free_count, next_free):
    data = bytearray(bps)
    struct.pack_into("<I", data, 0, 0x41615252)
    struct.pack_into("<III", data, 484, 0x61417272, free_count, next_free)
    struct.pack_into("<I", data, 508, 0xAA550000)
    return data


def write_volume(path, variant):
    alternate = variant == "active"
    bps, fat_sectors = (1024, 256) if alternate else (512, 512)
    primary = boot_sector(bps, fat_sectors, root=3 if alternate else 2,
                          flags=0x0081 if alternate else 0)
    fsinfo = fsinfo_sector(bps, 65526 if alternate else 123, 1 if alternate else 30)
    backup = bytearray(primary)
    if alternate:
        primary[66] = backup[66] = 0x28
        struct.pack_into("<I", backup, 28, 7)
    elif variant == "aux_invalid":
        fsinfo[0] = 0
        struct.pack_into("<H", primary, 50, 32)
    if variant == "unknown_hints":
        fsinfo = fsinfo_sector(bps, 0xFFFFFFFF, 0xFFFFFFFF)
        primary[3:11] = backup[3:11] = b"EXFAT   "

    total = (32 + 2 * fat_sectors + 65525) * bps
    with path.open("xb") as image:
        image.truncate(total + (17 if alternate else 0))
        image.write(primary)
        image.seek(bps)
        image.write(fsinfo)
        image.seek(6 * bps)
        image.write(backup)
        for copy in range(2):
            table = dict(FAT_ENTRIES)
            if copy == 1:
                table.update({16: 0x0FFFFFF7, 17: EOC})
                if alternate:
                    table[3] = EOC
            image.seek((32 + copy * fat_sectors) * bps)
            entries = bytearray(19 * 4)
            struct.pack_into("<II", entries, 0, 0x0FFFFFF8, EOC)
            for index, value in table.items():
                struct.pack_into("<I", entries, index * 4, value)
            image.write(entries)


def write_invalid_cases(root):
    patches = {
        "fat12": (32, "<I", 1056 + 4084),
        "fat16": (32, "<I", 1056 + 65524),
        "bad_signature": (510, "<H", 0),
        "sector_size": (11, "<H", 768),
        "cluster_size": (13, "<B", 3),
        "large_cluster": (13, "<B", 128),
        "no_reserved": (14, "<H", 0),
        "no_fat": (16, "<B", 0),
        "no_fat_size": (36, "<I", 0),
        "insufficient_fat": (36, "<I", 511),
        "no_data": (32, "<I", 1056),
        "root_zero": (44, "<I", 0),
        "root_outside": (44, "<I", 65527),
        "bad_active": (40, "<H", 0x0082),
        "legacy_root": (17, "<H", 1),
        "legacy_fat_size": (22, "<H", 511),
        "both_totals": (19, "<H", 123),
        "version": (42, "<H", 1),
        "marker_overlap": (32, "<I", 1056 + 0x0FFFFFEF),
    }
    for name, (offset, kind, value) in patches.items():
        cluster_span = {"legacy_root": 65526, "large_cluster": 65525 * 128}
        data = boot_sector(clusters=cluster_span.get(name, 65525))
        struct.pack_into(kind, data, offset, value)
        (root / (name + ".img")).write_bytes(data)
    exfat = bytearray(512)
    exfat[:11] = b"\xEB\x76\x90EXFAT   "
    exfat[510:] = b"\x55\xAA"
    (root / "exfat.img").write_bytes(exfat)
    (root / "truncated_boot.img").write_bytes(boot_sector()[:511])
    with (root / "truncated_fat.img").open("xb") as image:
        image.write(boot_sector())
        image.truncate((32 + 512) * 512 - 1)


def write_long_chain(path):
    # Cluster 2 through 65538 inclusive is a valid 65,537-cluster chain.
    sector_bytes, fat_sectors, clusters = 512, 513, 65537
    boot = boot_sector(fat_sectors=fat_sectors, clusters=clusters)
    fat = bytearray(fat_sectors * sector_bytes)
    struct.pack_into("<II", fat, 0, 0x0FFFFFF8, EOC)
    for cluster in range(2, 65538):
        struct.pack_into("<I", fat, cluster * 4, cluster + 1)
    struct.pack_into("<I", fat, 65538 * 4, EOC)
    with path.open("xb") as image:
        image.truncate((32 + 2 * fat_sectors + clusters) * sector_bytes)
        image.write(boot)
        image.seek(32 * sector_bytes)
        image.write(fat)
        image.write(fat)
    assert path.stat().st_size == 34_096_640


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as image:
        for chunk in iter(lambda: image.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def check_fixture_layout(root):
    # These constants come from the synthetic layout, independent of the C++ parser.
    assert (root / "primary.img").stat().st_size == 34_089_472
    with (root / "primary.img").open("rb") as image:
        sector = image.read(512)
        assert sector[510:] == b"\x55\xAA"
        assert struct.unpack_from("<I", sector, 32)[0] == 66581
        image.seek(16384 + 16 * 4)
        assert image.read(4) == struct.pack("<I", EOC)
        image.seek(278528 + 16 * 4)
        assert image.read(4) == struct.pack("<I", 0x0FFFFFF7)


def check_cli(case, run):
    if case == "cli_valid":
        if run.returncode != 0 or run.stderr:
            raise ValueError("expected exit 0 and empty stderr from info")
        if any((ch < 32 and ch not in (10, 13)) or ch == 127 for ch in run.stdout):
            raise ValueError("info emitted a terminal control byte")
        lines = set(run.stdout.decode("ascii").splitlines())
        expected = {
            "Image bytes: 34089472", "FAT32 volume bytes: 34089472", "Trailing image bytes: 0",
            "Bytes per sector: 512", "Sectors per cluster: 1", "Cluster bytes: 512",
            "Total sectors: 66581", "Reserved sectors: 32", "FAT count: 2",
            "Bytes per FAT: 262144", "FAT mirroring: enabled", "Selected FAT index: 0",
            "Data region byte offset: 540672", "Data cluster count: 65525",
            "Maximum valid cluster: 65526", "Root directory cluster: 2",
            "Root directory byte offset: 540672", "Volume label: A?B", "FSInfo: valid",
            "Backup boot sector: valid", "Validation warnings: 0",
        }
        if not expected <= lines:
            raise ValueError("missing CLI output: " + str(sorted(expected - lines)))
    elif (run.returncode != 1 or run.stdout or
          b"error: missing FAT boot signature" not in run.stderr):
        raise ValueError("invalid boot signature produced an unexpected CLI result")


def check_cli_paths(program, root, primary):
    nested = root / "nested path"
    nested.mkdir()
    image = nested / "T\u00fcrk\u00e7e \u0131\u011f\u00fc\u015f\u00f6\u00e7 \u6771\u4eac.img"
    shutil.copyfile(primary, image)
    before = sha256(image)
    for path in (image.relative_to(root), image):
        run = subprocess.run([str(program), "info", str(path)], cwd=root, capture_output=True,
                             timeout=30, check=False)
        assert sha256(image) == before, "Unicode-named input changed"
        check_cli("cli_valid", run)
    missing = subprocess.run([str(program), "info", "missing.img"], cwd=root, capture_output=True,
                             timeout=30, check=False)
    assert missing.returncode == 1 and not missing.stdout
    assert missing.stderr.splitlines() == [b"error: cannot open image: file not found"]
    print(f"Unicode relative/absolute paths and missing image verified. SHA-256 unchanged: {before}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--case", choices=("core", "cli_valid", "cli_invalid", "fixtures"),
                        required=True)
    parser.add_argument("--program", type=Path)
    args = parser.parse_args()
    source, work = args.source.resolve(strict=True), args.work.resolve(strict=True)
    if source not in work.parents:
        raise ValueError("fixtures must be generated in the project build directory")
    case = args.case
    with tempfile.TemporaryDirectory(prefix="fat32-fixtures-", dir=work) as scratch:
        root = Path(scratch)
        if case == "cli_invalid":
            bad = boot_sector()
            bad[510] = 0
            (root / "bad_signature.img").write_bytes(bad)
        else:
            write_volume(root / "primary.img", "primary")
            check_fixture_layout(root)
        if case in ("core", "fixtures"):
            for variant in ("active", "aux_invalid", "unknown_hints"):
                write_volume(root / (variant + ".img"), variant)
            write_invalid_cases(root)
            assert (root / "active.img").stat().st_size == 67_654_673
        if case == "fixtures":
            print("Prepared and inspected deterministic corpus:", len(list(root.glob("*.img"))))
            print("Primary fixture SHA-256:", sha256(root / "primary.img"))
            return 0

        if not args.program or not args.program.is_absolute():
            raise ValueError("an absolute test program path is required")
        if case == "core":
            write_long_chain(root / "long_chain.img")
        paths = sorted(root.glob("*.img"))
        before = {p: sha256(p) for p in paths}
        if case == "core":
            # Only this test-owned copy is mutated for the short-read scenario.
            shutil.copyfile(root / "primary.img", root / "mutable.img")
            arguments = []
        else:
            arguments = ["info", "primary.img" if case == "cli_valid" else "bad_signature.img"]
        try:
            run = subprocess.run([str(args.program), *arguments], cwd=root,
                                 capture_output=True, timeout=30, check=False)
        except OSError as error:
            print("Test executable could not start:", error, file=sys.stderr)
            # There was no parser execution, so no read-only result is recorded.
            return 1
        after = {p: sha256(p) for p in paths}
        if before != after:
            raise ValueError("a synthetic input image changed during the test")
        print("SHA-256 matched before and after execution for", len(paths), "fixtures.")
        if case == "core":
            sys.stdout.buffer.write(run.stdout)
            sys.stderr.buffer.write(run.stderr)
            if run.returncode == 0:
                mutable = root / "mutable.img"
                with (root / "primary.img").open("rb") as original:
                    prefix = original.read(16384 + 8)
                assert mutable.read_bytes() == prefix, "Unexpected intentional truncation result"
                print("Intentional FAT truncation SHA-256:", hashlib.sha256(prefix).hexdigest())
            return run.returncode
        check_cli(case, run)
        if case == "cli_valid":
            check_cli_paths(args.program, root, root / "primary.img")
        return 0


if __name__ == "__main__":
    sys.exit(main())
