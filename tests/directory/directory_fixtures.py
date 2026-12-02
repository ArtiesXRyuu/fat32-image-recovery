"""Generate synthetic directory images in the build tree and validate their use."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "fat32"))
from fixtures import EOC, write_volume

DATA = 1056 * 512
LFN_OFFSETS = (1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30)
END = bytes(32)


def short(name, attrs=0x20, cluster=0, size=0, nt=0, timestamp=False):
    assert len(name) == 11, name
    record = bytearray(32)
    record[:11] = name
    struct.pack_into("<BB", record, 11, attrs, nt)
    struct.pack_into("<H", record, 20, cluster >> 16)
    struct.pack_into("<HI", record, 26, cluster & 0xFFFF, size)
    if timestamp:
        date = (44 << 9) | (2 << 5) | 29
        time = (23 << 11) | (59 << 5) | 29
        struct.pack_into("<BHHH", record, 13, 199, time, date, date)
        struct.pack_into("<HH", record, 22, time, date)
    return bytes(record)


def lfn(alias, name):
    total = 0
    for byte in alias:
        total = (((total >> 1) | ((total & 1) << 7)) + byte) & 255
    raw = name.encode("utf-16-le", errors="surrogatepass")
    units = list(struct.unpack("<" + "H" * (len(raw) // 2), raw))
    if len(units) % 13:
        units.append(0)
        units.extend([0xFFFF] * (-len(units) % 13))
    count = len(units) // 13
    result = []
    for ordinal in range(count, 0, -1):
        slot = bytearray(32)
        slot[0] = ordinal | (0x40 if ordinal == count else 0)
        slot[11] = 0x0F
        slot[13] = total
        for idx, offset in enumerate(LFN_OFFSETS, (ordinal - 1) * 13):
            struct.pack_into("<H", slot, offset, units[idx])
        result.append(bytes(slot))
    return result


def changed(slot, position, byte):
    return slot[:position] + bytes([byte]) + slot[position + 1:]


def cluster_offset(cluster):
    return DATA + (cluster - 2) * 512


def write_fixture(path, fat, directories):
    write_volume(path, "primary")
    with path.open("r+b") as image:
        for sector in (32, 544):
            for cluster, value in fat.items():
                image.seek(sector * 512 + cluster * 4)
                image.write(struct.pack("<I", value))
        for cluster, slots in directories.items():
            assert len(slots) <= 16 and all(len(slot) == 32 for slot in slots)
            image.seek(cluster_offset(cluster))
            image.write(b"".join(slots))


def make_fixtures(root):
    alias = b"ACROSS~1TXT"
    split = lfn(alias, "Across name \U0001F600.txt")
    assert len(split) == 2
    assert struct.unpack_from("<H", split[1], LFN_OFFSETS[-1])[0] == 0xD83D
    good_alias = b"EXACT01 TXT"
    broken = b"BADCHK  TXT"
    odd = b"BADORD  TXT"
    surrogate = b"BADSUR  TXT"
    padding = b"BADPAD  TXT"
    truncated = b"INCOMP  TXT"
    control = b"ESCAPE  TXT"
    top = [
        short(b"HELLO   TXT", attrs=0, nt=0x18, timestamp=True),
        short(b"\x05OK     TXT"),
        *lfn(good_alias, "Thirteen.txt!"), short(good_alias),
        changed(lfn(broken, "Invalid name")[0], 13, 0), short(broken),
        changed(lfn(odd, "Invalid name")[0], 0, 1), short(odd),
        *lfn(surrogate, "Lone\ud800.txt"), short(surrogate),
        changed(lfn(padding, "P")[0], 5, 0), short(padding),
        lfn(truncated, "An incomplete chain")[0], short(truncated),
        short(b"MY VOLUME  ", attrs=0x08), split[0],
    ]
    assert len(top) == 16
    deleted = b"\xE5ELETED TXT"
    continuation = [
        split[1], short(alias), short(b"SUBDIR     ", attrs=0x10, cluster=30),
        changed(lfn(b"DELETED TXT", "Old name")[0], 0, 0xE5),
        short(deleted, cluster=50, size=51),
        short(deleted, cluster=51, size=51),
        short(b"\xE5ELDIR     ", attrs=0x10, cluster=52),
        short(b"BADCLUS BIN", cluster=65527, size=8),
        short(b"C\x1BTL    TXT"),
        *lfn(control, "A\u2028B.txt"), short(control),
        short(b"MALFORM TXT", attrs=0xC0),
        END, short(b"GHOST   TXT"),
    ]
    full = [short(f"FILE{i:04d}TXT".encode()) for i in range(16)]
    write_fixture(root / "normal.img", {2: 20, 20: 21, 21: 21, 30: EOC, 31: EOC, 51: EOC},
                  {2: top, 20: continuation, 21: full, 30: [
                      short(b".          ", attrs=0x10, cluster=30),
                      short(b"..         ", attrs=0x10, cluster=2),
                      short(b"NESTED     ", attrs=0x10, cluster=31), END],
                   31: full})
    write_fixture(root / "cycle.img", {2: 2}, {2: full})
    write_fixture(root / "crosslink.img", {30: EOC}, {2: [
        short(b"FIRST      ", attrs=0x10, cluster=30),
        short(b"SECOND     ", attrs=0x10, cluster=30), END]})


def check_fixtures(root):
    normal = root / "normal.img"
    assert normal.stat().st_size == (1056 + 65525) * 512
    with normal.open("rb") as image:
        for sector in (32, 544):
            image.seek(sector * 512 + 8)
            assert struct.unpack("<I", image.read(4))[0] == 20
        image.seek(cluster_offset(2) + 15 * 32)
        high = image.read(32)
        image.seek(cluster_offset(20))
        low, alias = image.read(32), image.read(32)
        assert (high[0], low[0], high[13] == low[13]) == (0x42, 1, True)
        assert alias[:11] == b"ACROSS~1TXT"
        image.seek(cluster_offset(20) + 12 * 32)
        assert image.read(32) == END and image.read(5) == b"GHOST"
        image.seek(cluster_offset(31) + 15 * 32)
        assert image.read(11) == b"FILE0015TXT"
    assert len(list(root.glob("*.img"))) == 3
    print("Synthetic directory fixture bytes verified (3 images).")


def digest(path):
    sha256 = hashlib.sha256()
    with path.open("rb") as image:
        for chunk in iter(lambda: image.read(1024 * 1024), b""):
            sha256.update(chunk)
    return sha256.hexdigest()


def run(program, args, images, code=0):
    before = {path: digest(path) for path in images}
    arguments = [arg.name if isinstance(arg, Path) else arg for arg in args]
    result = subprocess.run([str(program), *arguments], cwd=images[0].parent,
                            capture_output=True, encoding="utf-8", errors="strict",
                            timeout=35, check=False)
    for path, expected in before.items():
        after = digest(path)
        assert after == expected, f"Image changed: {path.name}"
        print(f"SHA-256 unchanged after executable run: {path.name} {after}")
    assert result.returncode == code, (result.returncode, result.stdout, result.stderr)
    if code == 0:
        assert not result.stderr, result.stderr
    return result


def check_cli(program, case, root):
    normal = root / "normal.img"
    command = "list" if case == "cli_list" else "deleted"
    output = run(program, [command, normal], [normal]).stdout
    assert "Scan status: complete" in output and "\x1b" not in output and "\u2028" not in output
    assert "GHOST" not in output and "DELDIR" not in output
    if command == "list":
        for fragment in ('name="hello.txt"', 'name="Across name \U0001F600.txt"',
                         'name="BADCHK.TXT"', 'name="A\\\\u2028B.txt"', 'name="FILE0015.TXT"',
                         "created=2024-02-29T23:59:59.99", "Directory clusters examined: 4"):
            assert fragment in output, fragment
        assert "?ELETED" not in output and "MY VOLUME" not in output
        for name, message in [("cycle.img", "cycle"), ("crosslink.img", "cross-link")]:
            image = root / name
            incomplete = run(program, [command, image], [image], code=1)
            assert "Scan status: incomplete" in incomplete.stdout and message in incomplete.stderr
    else:
        assert "Recoverability: unknown" in output
        assert "hello.txt" not in output and "SUBDIR" not in output
        rows = [line for line in output.splitlines() if line.startswith("file ")]
        assert len(rows) == 2 and all('name="?ELETED.TXT"' in row for row in rows)
        ids = [re.search(r" id=(d1-[0-9a-f]+)", row).group(1) for row in rows]
        assert len(set(ids)) == 2
        assert "allocation=free" in rows[0] and "deleted_lfn_slots=yes" in rows[0]
        assert "allocation=allocated" in rows[1] and "deleted_lfn_slots=no" in rows[1]
        assert run(program, [command, normal], [normal]).stdout == output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--case", choices=("fixtures", "core", "cli_list", "cli_deleted"), required=True)
    args = parser.parse_args()
    work = args.work.resolve(strict=True)
    if not (args.source.resolve(strict=True) / "build").resolve() in work.parents:
        parser.error("Fixture work directory must be inside the project's build directory.")
    with tempfile.TemporaryDirectory(prefix="directory-fixtures-", dir=work) as temp:
        root = Path(temp)
        make_fixtures(root)
        check_fixtures(root)
        if args.case == "fixtures":
            return 0
        try:
            if args.case == "core":
                images = [root / name for name in ("normal.img", "cycle.img", "crosslink.img")]
                print(run(args.program, images, images).stdout, end="")
            else:
                check_cli(args.program, args.case, root)
        except OSError as error:
            print(f"Executable launch failed: {error}", file=sys.stderr)
            return 1
        print(f"Directory case passed: {args.case}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
