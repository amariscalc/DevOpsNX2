#!/usr/bin/env python3
"""Build a DevOpsNX2 cloud snapshot from reviewed, locally projected JSON lists.

This program never calls a CLI, accesses credentials, or contacts a provider.
Each --source KIND=FILE supplies a JSON array with name, location and optional
state. Only those fields are accepted; raw provider responses are not supported.
"""
import argparse
import json
import os
from pathlib import Path
import re
import sys
import tempfile

KINDS = {
    "AWS": ("EC2", "EKS", "RDS", "S3", "Lambda"),
    "Azure": ("VM", "AKS", "Storage", "AppService", "SQL"),
}
MAX_INPUT = 8 * 1024 * 1024
MAX_SOURCES = 32
MAX_ROWS = 256
MAX_OUTPUT = 64 * 1024
LABEL = re.compile(r"[A-Za-z0-9._-]+\Z")
PROFILE = re.compile(r"[A-Za-z0-9_ -]{1,32}\Z")
STATE_TEXT = re.compile(r"[A-Za-z0-9 _/-]{1,64}\Z")
NORMALIZED = {s.lower(): s for s in (
    "Available", "Running", "Stopped", "Pending", "Failed", "Unknown"
)}
# Only explicit provider states with a clear corresponding snapshot label.
# Provisioning success, health and power state are not interchangeable.
ALIASES = {
    ("AWS", "EKS"): {"active": "Available", "creating": "Pending"},
    ("AWS", "Lambda"): {"active": "Available"},
    ("Azure", "VM"): {
        "vm running": "Running",
        "powerstate/running": "Running",
        "vm stopped": "Stopped",
        "powerstate/stopped": "Stopped",
        "vm deallocated": "Stopped",
        "powerstate/deallocated": "Stopped",
    },
}


def label(value, maximum):
    if not isinstance(value, str) or len(value) > maximum or not LABEL.fullmatch(value):
        raise ValueError("Invalid resource name or location")
    return value


def normalized_state(provider, kind, value):
    if value is None:
        return "Unknown"
    if not isinstance(value, str) or not STATE_TEXT.fullmatch(value):
        raise ValueError("Invalid resource state")
    key = value.lower()
    return NORMALIZED.get(key, ALIASES.get((provider, kind), {}).get(key, "Unknown"))


def convert(provider, profile, sources):
    """Return a V1 inventory from an iterable of (kind, projected JSON array)."""
    if provider not in KINDS:
        raise ValueError("Unsupported provider")
    if not isinstance(profile, str) or not PROFILE.fullmatch(profile) or profile != profile.strip():
        raise ValueError("Invalid profile name")
    lines = ["\t".join(("DEVOPSNX2_CLOUD_V1", provider, profile))]
    seen = set()
    source_count = 0
    for kind, records in sources:
        source_count += 1
        if source_count > MAX_SOURCES or kind not in KINDS[provider]:
            raise ValueError("Unsupported resource kind or too many sources")
        if not isinstance(records, list) or len(records) + len(seen) > MAX_ROWS:
            raise ValueError("Expected a JSON array within the inventory limit")
        for record in records:
            if not isinstance(record, dict) or set(record) - {"name", "location", "state"}:
                raise ValueError("Expected projected name/location/state fields only")
            name = label(record.get("name"), 96)
            location = label(record.get("location"), 48)
            key = (kind, name, location)
            if key in seen:
                raise ValueError("Duplicate inventory row")
            state = normalized_state(provider, kind, record.get("state"))
            seen.add(key)
            lines.append("\t".join((kind, name, location, state)))
    if not source_count:
        raise ValueError("At least one source is required")
    result = "\n".join(lines) + "\n"
    if len(result.encode("ascii")) > MAX_OUTPUT:
        raise ValueError("Snapshot exceeds 64 KiB")
    return result


def unique_object(pairs):
    """Reject duplicate JSON object keys instead of silently choosing a value."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("Duplicate JSON field")
        result[key] = value
    return result


def read_sources(specs, output):
    if not 1 <= len(specs) <= MAX_SOURCES:
        raise ValueError("Invalid source count")
    remaining = MAX_INPUT
    for spec in specs:
        kind, separator, filename = spec.partition("=")
        if not separator or not filename:
            raise ValueError("Expected KIND=FILE")
        path = Path(filename)
        if path.resolve() == output.resolve() or (
            output.exists() and path.samefile(output)
        ):
            raise ValueError("Output must differ from every source")
        with path.open("rb") as stream:
            raw = stream.read(remaining + 1)
        if len(raw) > remaining:
            raise ValueError("Combined input exceeds 8 MiB")
        remaining -= len(raw)
        yield kind, json.loads(raw, object_pairs_hook=unique_object)


def write_snapshot(path, result, replace=False):
    """Publish a complete file atomically; preserve previous output on failure."""
    temporary = None
    try:
        # Keep the temporary file on the same filesystem as its destination.
        with tempfile.NamedTemporaryFile(
            mode="w", encoding="ascii", newline="\n", dir=path.parent,
            prefix=".devopsnx2-cloud-", delete=False
        ) as stream:
            temporary = Path(stream.name)
            stream.write(result)
            stream.flush()
            os.fsync(stream.fileno())
        if replace:
            os.replace(temporary, path)
        else:
            # Atomically fail if a destination already exists; no check/write race.
            os.link(temporary, path)
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--provider", choices=tuple(KINDS), required=True)
    parser.add_argument("--profile", required=True, help="Exact DevOpsNX2 profile name")
    parser.add_argument("--source", action="append", required=True, metavar="KIND=FILE")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--replace", action="store_true", help="Replace previous snapshot after validation")
    args = parser.parse_args(argv)
    try:
        result = convert(args.provider, args.profile, read_sources(args.source, args.output))
        write_snapshot(args.output, result, args.replace)
    except (OSError, ValueError, TypeError, RecursionError):
        # Do not echo private paths, resource names, JSON or raw provider values.
        print("Cloud inventory export failed: invalid input, limits, or output could not be written.", file=sys.stderr)
        return 1
    print("Cloud inventory created locally. No network request was made.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
