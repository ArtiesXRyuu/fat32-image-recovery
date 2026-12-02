"""Regenerate synthetic recovery inputs and check CLI and output behavior."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "directory"))
from directory_fixtures import END, cluster_offset, digest, short, write_fixture
from fixtures import EOC, write_long_chain


def entry(number, cluster=0, size=0, attrs=0x20, deleted=True):
    name = f"F{number:07d}BIN".encode("ascii")
    if deleted:
        name = bytes([0xE5]) + name[1:]
    return short(name, attrs=attrs, cluster=cluster, size=size)


def image(path, entries, fat=None, extra=None):
    write_fixture(path, fat or {}, {2: [*entries, END], **(extra or {})})


def patch(path, offset, data):
    with path.open("r+b") as target:
        target.seek(offset)
        target.write(data)


def command(program, cwd, *args):
    return subprocess.run([str(program), *map(str, args)], cwd=cwd, capture_output=True,
                          encoding="utf-8", timeout=45, check=False)


def ids(program, image_path, expected=0):
    result = command(program, image_path.parent, "deleted", image_path.name)
    assert result.returncode == expected, (result.stdout, result.stderr)
    if expected == 0:
        assert not result.stderr
    return re.findall(r"\bid=(d1-[0-9a-f]{147})\b", result.stdout)


def recover(program, path, candidate, folder):
    return command(program, path.parent, "recover", path.name, "--id", candidate, "--output", folder)


def outfile(folder, candidate):
    return folder / ("recovered_" + candidate + ".bin")


def assert_export(result, output, expected):
    assert result.returncode == 0 and not result.stderr, (result.stdout, result.stderr)
    assert "Method: contiguous inference" in result.stdout
    assert "cannot establish original content" in result.stdout
    assert f"Exported bytes: {len(expected)}" in result.stdout
    assert len(expected) == output.stat().st_size and output.read_bytes() == expected
    import hashlib
    expected_hash = hashlib.sha256(expected).hexdigest()
    assert digest(output) == expected_hash
    print(f"Exact export: {len(expected)} bytes SHA-256 {expected_hash}")


def successful(program, root):
    path = root / "recoverable.img"
    # Known data includes a single cluster, exact and partial multi-cluster extents,
    # a zero-length file, and a large extent traversing two extraction chunks.
    claims = [(100, 21), (110, 1024), (120, 777), (0, 0), (300, 131165), (600, 700), (610, 90)]
    image(path, [entry(i, c, size) for i, (c, size) in enumerate(claims)])
    expected = [bytes((j * 29 + i * 17) % 251 for j in range(size))
                for i, (_, size) in enumerate(claims)]
    historical = {}
    for i, (cluster, size) in enumerate(claims):
        if not size:
            continue
        actual = expected[i]
        if i == 5:  # Original second fragment is elsewhere. Its old location is not encoded.
            historical[i] = actual
            patch(path, cluster_offset(700), actual[512:])
            actual = actual[:512] + b"F" * (size - 512)
        if i == 6:  # Free cluster contains overwritten content.
            historical[i] = actual
            actual = b"W" * size
        expected[i] = actual
        patch(path, cluster_offset(cluster), actual + b"S" * (-size % 512))
    before = digest(path)
    folder = root / "Turkish \u00fc\u011f\u0131 \u6771\u4eac output"
    folder.mkdir()
    candidates = ids(program, path)
    assert len(candidates) == len(claims)
    for index, candidate in enumerate(candidates):
        result = recover(program, path, candidate, folder.name + os.sep)
        output = outfile(folder, candidate)
        assert_export(result, output, expected[index])
        if index in historical:
            import hashlib
            original_hash = hashlib.sha256(historical[index]).hexdigest()
            assert digest(output) != original_hash
            print(f"Unverifiable original differs as designed: expected historical digest {original_hash}, export {digest(output)}")
    assert set(folder.iterdir()) == {outfile(folder, candidate) for candidate in candidates}
    assert digest(path) == before
    print("Immutable input SHA-256:", before)

    nonmirror = root / "selected-fat.img"
    image(nonmirror, [entry(0, 100, 4)])
    for boot_offset in (0, 6 * 512):
        patch(nonmirror, boot_offset + 40, struct.pack("<H", 0x0081))
    patch(nonmirror, 32 * 512 + 100 * 4, struct.pack("<I", EOC))
    patch(nonmirror, cluster_offset(100), b"DATA")
    before = digest(nonmirror)
    candidate, = ids(program, nonmirror)
    result = recover(program, nonmirror, candidate, folder)
    assert_export(result, outfile(folder, candidate), b"DATA")
    assert "Inactive FAT copies differ" in result.stdout and digest(nonmirror) == before


def rejected(program, root):
    folder = root / "output"
    folder.mkdir()
    expected = [
        ("allocated_later", [entry(0, 100, 900)], {101: EOC}, {}, "ineligible allocation"),
        ("bad", [entry(0, 100, 900)], {101: 0x0FFFFFF7}, {}, "ineligible allocation"),
        ("reserved", [entry(0, 100, 900)], {101: 0x0FFFFFF2}, {}, "ineligible allocation"),
        ("invalid_fat", [entry(0, 100, 900)], {101: 65527}, {}, "ineligible allocation"),
        ("invalid_cluster", [entry(0, 1, 9)], {}, {}, "invalid candidate"),
        ("zero_bad", [entry(0, 100, 0)], {}, {}, "invalid candidate"),
        ("out_of_volume", [entry(0, 65526, 900)], {}, {}, "invalid candidate"),
        ("active_file", [entry(0, 100, 900), entry(1, 101, 30, deleted=False)],
         {101: EOC}, {}, "conflicting extent"),
        ("active_directory", [entry(0, 100, 900), entry(1, 101, attrs=0x10, deleted=False)],
         {101: EOC}, {101: [END]}, "conflicting extent"),
        ("root_directory", [entry(0, 2, 20)], {}, {}, "conflicting extent"),
        ("root_after_marker", [entry(0, 25, 20)], {2: 25, 25: EOC}, {}, "conflicting extent"),
        ("overlap", [entry(0, 100, 900), entry(1, 101, 20)], {}, {}, "ambiguous candidate"),
        ("corrupted_active", [entry(0, 100, 20), entry(1, 6, 20, deleted=False)],
         {}, {}, "conflicting extent"),
        ("active_crosslink", [entry(0, 100, 20), entry(1, 110, 20, deleted=False),
          entry(2, 110, 20, deleted=False)], {110: EOC}, {}, "conflicting extent"),
        ("mirrored", [entry(0, 100, 900)], {}, {}, "ineligible allocation"),
    ]
    for name, entries, fat, extra, status in expected:
        path = root / (name + ".img")
        image(path, entries, fat, extra)
        if name == "mirrored":
            patch(path, 544 * 512 + 101 * 4, struct.pack("<I", EOC))
        before = digest(path)
        candidate = ids(program, path)[0]
        result = recover(program, path, candidate, folder)
        assert result.returncode == 1 and not result.stdout and status in result.stderr, (name, result.stderr)
        assert digest(path) == before and not list(folder.iterdir())
    path = root / "limit.img"
    write_long_chain(path)
    for sector in (32, 545):
        patch(path, sector * 512 + 8, struct.pack("<I", EOC))
    patch(path, 1058 * 512, entry(0, 2, 65537 * 512) + END)
    before = digest(path)
    candidate, = ids(program, path)
    result = recover(program, path, candidate, folder)
    assert result.returncode == 3 and "resource limit" in result.stderr and digest(path) == before
    assert not list(folder.iterdir())

    path = root / "incomplete.img"
    image(path, [entry(0, 100, 12), entry(1, 30, attrs=0x10, deleted=False)], {30: 30},
          {30: [entry(i, deleted=False) for i in range(16)]})
    before = digest(path)
    candidate, = ids(program, path, expected=1)
    result = recover(program, path, candidate, folder)
    assert result.returncode == 1 and "conflicting extent" in result.stderr and not list(folder.iterdir())
    assert digest(path) == before

    path = root / "modified.img"
    image(path, [entry(0, 100, 12)])
    candidate, = ids(program, path)
    patch(path, cluster_offset(2) + 28, struct.pack("<I", 13))
    before = digest(path)
    result = recover(program, path, candidate, folder)
    assert result.returncode == 1 and "candidate not found" in result.stderr
    args = ["recover", path.name]
    for options in ([], ["--id", candidate], ["--id", candidate, "--id", candidate],
                    ["--id", candidate, "--unknown", folder.name],
                    ["--id", "../bad", "--output", folder.name]):
        result = command(program, root, *args, *options)
        assert result.returncode == 2 and not result.stdout and result.stderr
    assert digest(path) == before and not list(folder.iterdir())
    print("Allocation, active and deleted conflict, incomplete scan, resource and CLI rejections passed.")


def security(program, root):
    path = root / "input.img"
    image(path, [entry(0, 100, 4)])
    patch(path, cluster_offset(100), b"SAFE")
    before = digest(path)
    candidate, = ids(program, path)
    for invalid in ("missing", "input.img", "x/../output", "file:stream"):
        result = recover(program, path, candidate, invalid)
        assert result.returncode == 1 and "output" in result.stderr, (invalid, result.stderr)
    dest = root / "output"
    dest.mkdir()
    final = outfile(dest, candidate)
    final.write_bytes(b"existing payload")
    previous = digest(final)
    result = recover(program, path, candidate, dest)
    assert result.returncode == 1 and "output already exists" in result.stderr, result.stderr
    assert list(dest.iterdir()) == [final] and digest(final) == previous
    final.unlink()

    with ThreadPoolExecutor(max_workers=2) as workers:
        tasks = [workers.submit(recover, program, path, candidate, dest) for _ in range(2)]
        results = [task.result() for task in tasks]
    assert sorted(result.returncode for result in results) == [0, 1]
    assert "output already exists" in next(result.stderr for result in results if result.returncode)
    assert_export(next(result for result in results if result.returncode == 0), final, b"SAFE")
    assert list(dest.iterdir()) == [final] and digest(path) == before
    print("Existing output preserved and one of two concurrent publishers won.")


def native_links(program, root):
    path = root / "input.img"
    image(path, [entry(0, 100, 4)])
    before = digest(path)
    candidate, = ids(program, path)
    folder = root / "target"
    folder.mkdir()
    final = outfile(folder, candidate)
    unavailable = []
    try:
        os.link(path, final)
    except PermissionError as error:
        unavailable.append(f"hard link setup denied ({error.errno})")
    else:
        assert recover(program, path, candidate, folder).returncode == 1
        assert path.samefile(final) and digest(path) == before
        final.unlink()
        print("Existing final hard-link alias and source were preserved.")
    folder_link = root / "redir"
    try:
        folder_link.symlink_to(folder, target_is_directory=True)
    except OSError as error:
        if os.name != "nt" or getattr(error, "winerror", None) not in (5, 50, 1314):
            raise
        unavailable.append(f"symbolic link setup unavailable ({error.winerror})")
    else:
        assert recover(program, path, candidate, folder_link).returncode == 1
        assert not list(folder.iterdir()) and digest(path) == before
        final.symlink_to(path)
        assert recover(program, path, candidate, folder).returncode == 1
        assert final.is_symlink() and digest(path) == before
        final.unlink()
        folder_link.unlink() if os.name != "nt" else folder_link.rmdir()
        print("Symlinked output directory and final symlink were rejected.")
    if os.name == "nt":
        created = subprocess.run(["cmd.exe", "/d", "/c", "mklink", "/J", "junction", "target"],
                                 cwd=root, capture_output=True, timeout=15, check=False)
        if created.returncode != 0:
            unavailable.append(f"junction setup unavailable (exit {created.returncode})")
        else:
            junction = root / "junction"
            try:
                assert recover(program, path, candidate, junction).returncode == 1
                assert not list(folder.iterdir()) and digest(path) == before
            finally:
                junction.rmdir()
            print("Output junction was rejected.")
    if unavailable:
        print("RECOVERY_LINK_TEST_SKIPPED: " + "; ".join(unavailable))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--case", choices=("successful", "rejected", "security", "native_links", "faults"),
                        required=True)
    args = parser.parse_args()
    work = args.work.resolve(strict=True)
    assert (args.source.resolve(strict=True) / "build").resolve() in work.parents
    with tempfile.TemporaryDirectory(prefix="recovery-", dir=work) as scratch:
        root = Path(scratch)
        if args.case == "faults":
            result = command(args.program, root)
            print(result.stdout, end="")
            if result.returncode:
                print(result.stderr, file=sys.stderr, end="")
            return result.returncode
        cases = {"successful": successful, "rejected": rejected,
                 "security": security, "native_links": native_links}
        cases[args.case](args.program, root)
    return 0


if __name__ == "__main__":
    sys.exit(main())
