"""Independent SHA-256 and strict JSON tests for Part 08."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "carving"))
from carving_fixtures import quick_format
from recovery_fixtures import command, digest, entry, ids, image, patch, cluster_offset
from directory_fixtures import make_fixtures, write_fixture, END


def strict(text):
    def pairs(rows):
        result = {}
        for key, value in rows:
            assert key not in result, key
            result[key] = value
        return result

    def invalid(value):
        raise ValueError(value)

    value = json.loads(text, object_pairs_hook=pairs, parse_constant=invalid)
    assert isinstance(value, dict)
    assert "\x1b" not in text
    return value


def request(program, root, args, expected=0):
    result = command(program, root, *args, "--format", "json")
    assert result.returncode == expected, (result.stderr, result.stdout[:1000])
    if expected:
        assert result.stderr
    else:
        assert not result.stderr
    report = strict(result.stdout)
    assert report["schema_version"] == "1" and report["application"] == "fat32-recovery"
    return report


def sha(data):
    return hashlib.sha256(data).hexdigest()


def hashing(program, root):
    path = root / "T\u00fcrk\u00e7e \u0131\u011f\u00fc\u015f\u00f6\u00e7 \u6771\u4eac.bin"
    data = bytes((i * 97) % 256 for i in range(1_048_593))
    path.write_bytes(data)
    base = ["verify", path.name]
    report = request(program, root, base)
    assert report["source"] == {"name": path.name, "size_bytes": str(len(data))}
    hashed = report["integrity"]
    assert hashed["state"] == "COMPUTED" and hashed["scope"] == "COMPLETE_REGULAR_FILE"
    assert hashed["digest"] == sha(data) and hashed["expected"] is None
    assert request(program, root, base + ["--expected-sha256", sha(data).upper()])["integrity"]["state"] == "MATCH"
    assert request(program, root, base + ["--expected-sha256", "0" * 64], 4)["integrity"]["state"] == "MISMATCH"
    for invalid in ("", "abc", "g" * 64, "a" * 65, "\u0131" * 64):
        art = request(program, root, base + ["--expected-sha256", invalid], 2)["integrity"]
        assert art["state"] == "INVALID_EXPECTED_DIGEST" and art["digest"] is None
    for n in (0, 1, 55, 56, 63, 64, 65, 513, 131073):
        art = request(program, root, base + ["--offset", "7", "--length", str(n)])["integrity"]
        assert art["state"] == "COMPUTED" and art["scope"] == "BYTE_RANGE"
        assert art["length_bytes"] == str(n) and art["offset_bytes"] == "7"
        assert art["digest"] == sha(data[7:7+n])
    art = request(program, root, base + ["--offset", str(len(data)), "--length", "0"])["integrity"]
    assert art["digest"] == sha(b"")
    art = request(program, root, base + ["--offset", "18446744073709551615", "--length", "1"], 1)
    assert art["integrity"]["issue"] == "invalid range" and art["integrity"]["digest"] is None
    assert request(program, root, base + ["--offset", str(len(data) + 1), "--length", "0"], 1)["integrity"]["issue"] == "range extends beyond file"
    assert request(program, root, ["verify", "absent.bin"], 1)["integrity"]["digest"] is None
    assert command(program, root, *base, "--offset", "0").returncode == 2
    assert command(program, root, *base, "--expected-sha256", "0" * 64, "--expected-sha256", "0" * 64).returncode == 2
    assert digest(path) == sha(data)
    print("Python hashlib verified a 1 MiB+ stream, range boundaries, MATCH, MISMATCH and invalid digests.")


def metadata(program, root):
    make_fixtures(root)
    path = root / "normal.img"
    before = path.read_bytes()
    with path.open("ab") as sink:
        sink.write(b"TRAILING\x00BYTES")
    full = digest(path)
    base = ["report", path.name]
    report = request(program, root, base)
    assert report["integrity"]["state"] == "NOT_COMPUTED" and report["integrity"]["digest"] is None
    assert report["volume"]["volume_bytes"] == str(len(before)) and report["volume"]["trailing_bytes"] == "14"
    assert report["scan"]["complete"] is True and report["scan"]["records_truncated"] is False
    assert report["active_entries"] and report["deleted_candidates"]
    assert not any(key in report for key in ("recovery", "exports"))
    assert any("\u2028" not in row["display_name"] for row in report["active_entries"])
    assert any("\u2028" not in row["display_name"] and "\\u2028" in row["display_name"] for row in report["active_entries"])
    assert "deleted_candidates" not in request(program, root, ["list", path.name])
    assert "active_entries" not in request(program, root, ["deleted", path.name])
    assert "scan" not in request(program, root, ["info", path.name])
    volume = request(program, root, base + ["--hash-volume"])["integrity"]
    complete = request(program, root, base + ["--hash-image"])["integrity"]
    assert volume["scope"] == "FAT32_VOLUME" and volume["digest"] == sha(before)
    assert complete["scope"] == "COMPLETE_REGULAR_FILE" and complete["digest"] == full != volume["digest"]
    text = command(program, root, *base, "--format", "text", "--hash-volume")
    assert text.returncode == 0 and not text.stderr and volume["digest"] in text.stdout
    assert 'state: "COMPUTED"' in text.stdout and "without a trusted reference" in text.stdout
    first = command(program, root, *base, "--format", "json")
    second = command(program, root, *base, "--format", "json")
    assert first.stdout == second.stdout
    folder = root / "Rapor \u0131\u011f"
    folder.mkdir()
    saved = request(program, root, base + ["--output", folder.name])
    target = folder / "fat32-report.json"
    assert strict(target.read_text(encoding="utf-8")) == saved == report
    saved_digest = digest(target)
    collision = request(program, root, base + ["--output", folder.name], 1)
    assert collision["report_publication"]["published"] is False and digest(target) == saved_digest
    assert request(program, root, base + ["--output", "x/../invalid"], 1)["report_publication"]["published"] is False
    broken = root / "invalid.img"
    broken.write_bytes(b"invalid")
    incomplete = root / "incomplete"
    incomplete.mkdir()
    failure = request(program, root, ["report", broken.name, "--output", incomplete.name], 1)
    assert failure["error"]
    partial = request(program, root, ["report", "cycle.img", "--output", incomplete.name], 1)
    assert partial["scan"]["complete"] is False and partial["scan"]["chain_issue"] == "cycle"
    assert partial["error"]["category"] == "invalid image"
    assert not list(incomplete.iterdir())
    assert list(folder.iterdir()) == [target] and digest(path) == full and digest(target) == saved_digest
    capped = root / "record-cap.img"
    clusters = [2] + list(range(100, 117))
    table = dict(zip(clusters, clusters[1:] + [0x0FFFFFFF]))
    slots = [entry(i, deleted=False) for i in range(257)] + [END]
    write_fixture(capped, table, {cluster: slots[i*16:(i+1)*16] for i, cluster in enumerate(clusters)})
    art = request(program, root, ["report", capped.name, "--output", incomplete.name], 3)
    assert art["scan"]["complete"] and art["scan"]["records_truncated"]
    assert len(art["active_entries"]) == 256 and not list(incomplete.iterdir())
    empty = root / "empty-volume.img"
    image(empty, [])
    art = request(program, root, ["report", empty.name])
    assert art["active_entries"] == [] == art["deleted_candidates"]
    alias = root / "fat32-report.json"
    image(alias, [])
    original = digest(alias)
    blocked = request(program, root, ["report", alias.name, "--output", "."], 1)
    assert not blocked["report_publication"]["published"] and digest(alias) == original
    for options in (["--format", "json", "--format", "text"], ["--hash-image", "--hash-volume"],
                    ["--format", "yaml"], ["--unknown"]):
        assert command(program, root, *base, *options).returncode == 2
    print("Independent JSON verified FAT metadata, image/volume hash scopes, bounded records, collisions and no partial publication.")


def evidence(item, expected):
    data = item["integrity"]
    stream, stage = data["exported_stream"], data["staging_object"]
    assert item["published"] and stream["state"] == "COMPUTED" and stage["state"] == "MATCH"
    assert stream["scope"] == "EXPORTED_STREAM" and stage["scope"] == "STAGING_OBJECT"
    assert stream["digest"] == stage["digest"] == stage["expected"] == sha(expected)
    assert stream["expected"] is None and stream["length_bytes"] == str(len(expected))
    assert data["final_path_reread"] is False and data["original_content_verified"] is False


def outputs(program, root):
    path = root / "recover.img"
    slices = [
        (100, bytes(range(45))),
        (110, b"S" * 1024),
        (120, b"A" * 776 + b"Z"),
        (0, b""),
        (130, b"F" * 512 + b"X" * 91),
        (140, b"W" * 76),
    ]
    image(path, [entry(i, cluster, len(data)) for i, (cluster, data) in enumerate(slices)])
    for cluster, data in slices:
        if data:
            patch(path, cluster_offset(cluster), data + b"Z" * (-len(data) % 512))
    patch(path, cluster_offset(220), b"F" * 91)  # Separate fragment of the known historical bytes.
    before = digest(path)
    output = root / "recovery-output"
    output.mkdir()
    names = ids(program, path)
    assert len(names) == len(slices)
    for candidate, (_, expected) in zip(names, slices):
        art = request(program, root, ["recover", path.name, "--id", candidate, "--output", output.name])
        item = art["recovery"]
        evidence(item, expected)
        actual = output / item["output_name"]
        assert actual.read_bytes() == expected and digest(actual) == sha(expected)
    assert sha(slices[-2][1]) != sha(b"F" * 603) and sha(slices[-1][1]) != sha(b"N" * 76)
    assert digest(path) == before

    quick_format(program, root)
    source = root / "quick-format.img"
    before = digest(source)
    raw_outputs = next(p for p in root.iterdir() if p.is_dir() and p.name.startswith("output "))
    structured = root / "structured"
    structured.mkdir()
    args = ["carve", source.name, "--type", "all", "--output", structured.name]
    art = request(program, root, args)
    expected_offsets = ["590848", "596480", "606207", "671741", "737297", "802835", "866352", "34089402"]
    assert [i["offset_bytes"] for i in art["exports"]] == expected_offsets
    for item in art["exports"]:
        expected = (raw_outputs / item["output_name"]).read_bytes()
        evidence(item, expected)
        assert item["structural_status"] == "STRUCTURALLY_VALIDATED"
        assert item["png_crc"] == ("MATCH" if item["type"] == "png" else "NOT_APPLICABLE")
        assert (structured / item["output_name"]).read_bytes() == expected
    prior = structured / art["exports"][0]["output_name"]
    prior.unlink()
    retry = request(program, root, args, 1)
    assert retry["exports"][0]["published"] and all(not e["published"] for e in retry["exports"][1:])
    assert digest(source) == before and len(list(structured.iterdir())) == 8
    crc_input = root / "bad-crc.img"
    from carving_fixtures import png, DATA
    defective = png()
    image(crc_input, [])
    patch(crc_input, DATA+23, defective[:-1] + bytes([defective[-1] ^ 1]))
    prior_digest = digest(crc_input)
    invalid = request(program, root, ["carve", crc_input.name, "--type", "png", "--output", structured.name])
    assert invalid["exports"] == [] and invalid["candidates"][0]["png_crc"] == "MISMATCH"
    assert invalid["candidates"][0]["structural_status"] == "MALFORMED" and digest(crc_input) == prior_digest
    print("Six recovery and eight carving write-stream and staged-handle SHA-256 results matched independent output bytes.")


def links(program, root):
    source = root / "volume.img"
    image(source, [])
    before = digest(source)
    dest = root / "destination"
    dest.mkdir()
    link = root / "directory-link"
    try:
        link.symlink_to(dest, target_is_directory=True)
    except OSError as error:
        if os.name == "nt" and getattr(error, "winerror", None) in (5, 50, 1314):
            print(f"INTEGRITY_LINK_TEST_SKIPPED: Windows link setup unavailable (native {error.winerror})")
            return
        raise
    result = request(program, root, ["report", source.name, "--output", link.name], 1)
    assert result["report_publication"]["published"] is False and not list(dest.iterdir())
    target = dest / "fat32-report.json"
    target.symlink_to(source)
    result = request(program, root, ["report", source.name, "--output", dest.name], 1)
    assert result["report_publication"]["published"] is False and target.is_symlink() and digest(source) == before
    target.unlink()
    if os.name == "nt":
        link.rmdir()
    else:
        link.unlink()


def unit(program, root):
    result = command(program, root)
    assert result.returncode == 0 and not result.stderr, result.stderr
    art = strict(result.stdout)
    assert art["offset"] == "18446744073709551615" and art["empty"] is None and art["boolean"] is True
    assert "\ufffd" in art["invalid"] and art["utf8"] == "\U0001f600" and art["bidi"] == "\u202e"
    assert '\x1b' in art["quoted"] and '\\' in art["quoted"] and '"' in art["quoted"] and '\0' in art["quoted"]
    print("NIST vectors, padding and split updates, overflow guard and strict RFC 8259 serialization passed.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--program", type=Path, required=True)
    parser.add_argument("--case", choices=("unit", "hashing", "metadata", "outputs", "links"), required=True)
    args = parser.parse_args()
    work = args.work.resolve(strict=True)
    assert (args.source.resolve(strict=True) / "build").resolve() in work.parents
    with tempfile.TemporaryDirectory(prefix="integrity-", dir=work) as scratch:
        cases = {"unit": unit, "hashing": hashing, "metadata": metadata, "outputs": outputs, "links": links}
        cases[args.case](args.program, Path(scratch))
    return 0


if __name__ == "__main__":
    sys.exit(main())
