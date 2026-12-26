#!/usr/bin/env python3
import contextlib
import io
import json
from pathlib import Path
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from cloud_inventory import KINDS, convert, main


def rejected(provider, profile, sources):
    try:
        convert(provider, profile, sources)
    except ValueError:
        return
    raise AssertionError("Invalid inventory accepted")


for provider, kinds in KINDS.items():
    sources = [(kind, [{"name": "demo-" + kind.lower(), "location": "demo-region"}])
               for kind in kinds]
    expected = "DEVOPSNX2_CLOUD_V1\t" + provider + "\tDemo " + provider + "\n"
    expected += "".join(
        "\t".join((kind, "demo-" + kind.lower(), "demo-region", "Unknown")) + "\n"
        for kind in kinds
    )
    assert convert(provider, "Demo " + provider, sources) == expected

assert convert("AWS", "Lab", [
    ("EC2", [{"name": "instance", "location": "eu-west-1", "state": "running"}]),
    ("EKS", [{"name": "cluster", "location": "eu-west-1", "state": "ACTIVE"}]),
    ("RDS", [{"name": "db", "location": "eu-west-1", "state": "available"}]),
    ("S3", [{"name": "bucket", "location": "eu-west-1"}]),
    ("Lambda", [{"name": "fn", "location": "eu-west-1", "state": "Pending"}]),
]) == (
    "DEVOPSNX2_CLOUD_V1\tAWS\tLab\nEC2\tinstance\teu-west-1\tRunning\n"
    "EKS\tcluster\teu-west-1\tAvailable\nRDS\tdb\teu-west-1\tAvailable\n"
    "S3\tbucket\teu-west-1\tUnknown\nLambda\tfn\teu-west-1\tPending\n"
)
assert convert("Azure", "Lab", [
    ("VM", [{"name": "vm", "location": "westeurope", "state": "PowerState/deallocated"}]),
    ("AKS", [{"name": "aks", "location": "westeurope", "state": "Succeeded"}]),
    ("Storage", [{"name": "storage", "location": "westeurope", "state": None}]),
    ("AppService", [{"name": "app", "location": "westeurope", "state": "Running"}]),
    ("SQL", [{"name": "sql", "location": "westeurope", "state": "Failed"}]),
]) == (
    "DEVOPSNX2_CLOUD_V1\tAzure\tLab\nVM\tvm\twesteurope\tStopped\n"
    "AKS\taks\twesteurope\tUnknown\nStorage\tstorage\twesteurope\tUnknown\n"
    "AppService\tapp\twesteurope\tRunning\nSQL\tsql\twesteurope\tFailed\n"
)

row = {"name": "x", "location": "region", "state": "Running"}
for invalid in (
    [("VM", [row])],
    [("EC2", {"Instances": [row]})],
    [("EC2", [row, row])],
    [("EC2", [row]), ("EC2", [row])],
    [("EC2", [{**row, "name": "bad\tname"}])],
    [("EC2", [{**row, "name": "x" * 97}])],
    [("EC2", [{**row, "location": "x" * 49}])],
    [("EC2", [{**row, "state": {"Name": "running"}}])],
    [("EC2", [{**row, "state": "bad\nstate"}])],
    [("EC2", [{**row, "unexpected": "PRIVATE_FIXTURE"}])],
    [("EC2", [{"name": "missing-location"}])],
    [("EC2", [None])],
    [("EC2", [])] * 33,
    [],
):
    rejected("AWS", "Lab", invalid)
for profile in ("", " Lab", "Lab ", "bad\tprofile", "x" * 33, "contains/delimiter"):
    rejected("AWS", profile, [("EC2", [row])])
limit = [{"name": f"resource-{i}", "location": "region"} for i in range(256)]
assert len(convert("AWS", "Lab", [("EC2", limit)]).splitlines()) == 257
rejected("AWS", "Lab", [("EC2", limit + [row])])
assert convert("Azure", "Lab", [("VM", [])]) == "DEVOPSNX2_CLOUD_V1\tAzure\tLab\n"

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    source, output = root / "data.json", root / "aws.tsv"
    source.write_text(json.dumps([row]), encoding="utf-8")
    args = ["--provider", "AWS", "--profile", "Lab", "--source", "EC2=" + str(source),
            "--output", str(output)]
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as err:
        assert main(args) == 0
        original = output.read_bytes()
        assert main(args) == 1
        assert output.read_bytes() == original
        source.write_text('[{"name":"x","name":"duplicate","location":"region"}]', encoding="utf-8")
        assert main(args + ["--replace"]) == 1
        assert output.read_bytes() == original
        source.write_text(json.dumps([{**row, "unexpected": "PRIVATE_FIXTURE"}]), encoding="utf-8")
        assert main(args + ["--replace"]) == 1
        assert output.read_bytes() == original
        assert "PRIVATE_FIXTURE" not in err.getvalue()
        source.write_bytes(b" " * (8 * 1024 * 1024 + 1))
        assert main(args + ["--replace"]) == 1
        assert output.read_bytes() == original
        source.write_text(json.dumps([{**row, "state": "Stopped"}]), encoding="utf-8")
        assert main(args + ["--replace"]) == 0
        assert b"Stopped" in output.read_bytes()
        # A source cannot be overwritten even with explicit replace.
        same = args[:-1] + [str(source), "--replace"]
        assert main(same) == 1
        assert json.loads(source.read_text())[0]["state"] == "Stopped"
        assert not list(root.glob(".devopsnx2-cloud-*"))

# Optional fixtures for the native parser interoperability check in tests/run.sh.
if len(sys.argv) == 2:
    destination = Path(sys.argv[1])
    for provider, kinds in KINDS.items():
        name = provider.lower()
        output = destination / (name + "-export.tsv")
        args = ["--provider", provider, "--profile", "Demo " + provider,
                "--output", str(output)]
        for kind in kinds:
            source = destination / (name + "-" + kind + ".json")
            source.write_text(json.dumps([{"name": "demo-" + kind.lower(),
                                          "location": "demo-region"}]), encoding="utf-8")
            args += ["--source", kind + "=" + str(source)]
        assert main(args) == 0

print("Cloud inventory export checks passed")
