#!/usr/bin/env python3
"""Convert an already exported, authorized Kubernetes/OpenShift List to a minimal TSV.
No networking, no kubeconfig access, no subprocesses. Only explicit fields are emitted.
"""
import argparse
import json
from pathlib import Path
import re
import sys

LABEL = re.compile(r"[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\Z")
PHASES = {"Pending", "Running", "Succeeded", "Failed", "Unknown"}
TYPES = {"ClusterIP", "NodePort", "LoadBalancer", "ExternalName"}
KINDS = {"PodList":"Pod", "DeploymentList":"Deployment", "ServiceList":"Service", "RouteList":"Route", "PersistentVolumeClaimList":"PersistentVolumeClaim", "ConfigMapList":"ConfigMap", "SecretList":"Secret"}
CODES = {"Pod":"P","Deployment":"D","Service":"S","Route":"R","PersistentVolumeClaim":"V","ConfigMap":"C","Secret":"E"}
SECRET_TYPES = {"Opaque","kubernetes.io/service-account-token","kubernetes.io/dockercfg","kubernetes.io/dockerconfigjson","kubernetes.io/basic-auth","kubernetes.io/ssh-auth","kubernetes.io/tls","bootstrap.kubernetes.io/token"}
QUANTITY = re.compile(r"(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[numkMGTPE]|[KMGTPE]i|[eE][+-]?[0-9]+)?\Z")

def quantity(value):
    if value is None:
        return "-"
    if type(value) is int:
        value = str(value)
    if not isinstance(value, str) or len(value)>32 or not QUANTITY.fullmatch(value):
        raise ValueError("Invalid storage quantity")
    return value

def immutable(item):
    value=item.get("immutable")
    if value is None:
        return "Unknown"
    if type(value) is not bool:
        raise ValueError("Invalid immutable flag")
    return "Immutable" if value else "Mutable"

def name(value, namespace=False):
    if not isinstance(value, str) or not value or len(value) > (63 if namespace else 253):
        raise ValueError("Invalid resource name")
    if (namespace and "." in value) or not all(LABEL.fullmatch(p) for p in value.split(".")):
        raise ValueError("Invalid resource name")
    return value

def count(value):
    if type(value) is not int or not 0 <= value <= 999999:
        raise ValueError("Invalid resource count")
    return value

def convert(data, namespace):
    namespace = name(namespace, True)
    if not isinstance(data, dict) or data.get("kind") not in ({"List"} | set(KINDS)):
        raise ValueError("Expected a supported Kubernetes resource list")
    items = data.get("items")
    if not isinstance(items, list) or len(items) > 256:
        raise ValueError("Resource list missing or exceeds 256 items")
    lines = ["DEVOPSNX2_CLUSTER_V2", "N\t" + namespace]
    listed = set()
    if data["kind"] in KINDS:
        listed.add(CODES[KINDS[data["kind"]]])
    seen = set()
    for item in items:
        kind = item.get("kind") or KINDS.get(data["kind"])
        if kind not in CODES or (data["kind"] in KINDS and KINDS[data["kind"]]!=kind):
            raise ValueError("Unsupported or mismatched resource kind")
        listed.add(CODES[kind])
        meta = item["metadata"]
        if meta.get("namespace") != namespace:
            raise ValueError("Resource is outside the selected namespace")
        label = name(meta["name"])
        if (kind, label) in seen:
            raise ValueError("Duplicate resource")
        seen.add((kind, label))
        spec = item.get("spec", {})
        status = item.get("status", {})
        if kind == "Pod":
            phase = status.get("phase", "Unknown")
            if phase not in PHASES:
                raise ValueError("Unsupported pod phase")
            containers = spec.get("containers", [])
            states = status.get("containerStatuses", [])
            if not isinstance(containers, list) or not isinstance(states, list):
                raise ValueError("Invalid container metadata")
            declared = {name(c["name"]) for c in containers}
            ready = {name(c["name"]) for c in states if c.get("ready") is True}
            if len(declared) != len(containers) or not ready.issubset(declared):
                raise ValueError("Container names do not match")
            row = ["P", namespace, label, phase, count(len(ready)), count(len(containers))]
        elif kind == "Deployment":
            row = ["D", namespace, label, count(status.get("readyReplicas", 0)), count(spec.get("replicas", 1))]
        elif kind == "Service":
            t = spec.get("type", "ClusterIP")
            ports = spec.get("ports", [])
            if t not in TYPES or not isinstance(ports, list):
                raise ValueError("Invalid service summary")
            row = ["S", namespace, label, t, count(len(ports))]
        elif kind == "Route":
            admitted = []
            for ingress in status.get("ingress", []):
                for condition in ingress.get("conditions", []):
                    if condition.get("type") == "Admitted":
                        admitted.append(condition.get("status"))
            phase = "Admitted" if "True" in admitted else "Not admitted" if "False" in admitted else "Unknown"
            host = name(spec["host"]) if spec.get("host") else "-"
            target = name(spec["to"]["name"], True) if spec.get("to", {}).get("name") else "-"
            tls = spec.get("tls")
            termination = "none" if tls is None else tls.get("termination", "unknown")
            if termination not in {"none","edge","reencrypt","passthrough","unknown"}:
                raise ValueError("Invalid route TLS mode")
            row = ["R", namespace, label, phase, host, target, termination]
        elif kind == "PersistentVolumeClaim":
            phase = status.get("phase", "Unknown")
            if phase not in {"Bound","Pending","Lost","Unknown"}:
                raise ValueError("Invalid PVC phase")
            req = quantity(spec.get("resources", {}).get("requests", {}).get("storage"))
            cap = quantity(status.get("capacity", {}).get("storage"))
            sc = name(spec["storageClassName"]) if spec.get("storageClassName") else "-"
            row = ["V", namespace, label, phase, req, cap, sc]
        elif kind == "ConfigMap":
            # Never copy keys or values; missing fields means count unknown.
            keys = None
            if "data" in item or "binaryData" in item:
                plain, binary = item.get("data", {}), item.get("binaryData", {})
                if not isinstance(plain, dict) or not isinstance(binary, dict):
                    raise ValueError("Invalid ConfigMap maps")
                keys = count(len(plain)+len(binary))
            row = ["C", namespace, label, immutable(item), "-" if keys is None else keys]
        elif kind == "Secret":
            # Explicitly require already sanitized metadata, even if a data field is empty.
            if "data" in item or "stringData" in item:
                raise ValueError("Secret input must be metadata-only")
            t = item.get("type", "Unknown")
            if not isinstance(t, str):
                raise ValueError("Invalid Secret type")
            row = ["E", namespace, label, immutable(item), t if t in SECRET_TYPES or t=="Unknown" else "Custom"]
        else:
            raise ValueError("Unsupported resource kind")
        lines.append("\t".join(map(str, row)))
    lines.extend("A\t"+namespace+"\t"+code+"\tListed" for code in sorted(listed))
    result = "\n".join(lines)+"\n"
    if len(result.encode("ascii")) > 64*1024:
        raise ValueError("Snapshot exceeds 64 KiB")
    return result

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--namespace", required=True)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        # Bounded input; do not retain full manifests in the generated snapshot.
        with args.input.open("rb") as f:
            raw = f.read(8*1024*1024+1)
        if len(raw) > 8*1024*1024:
            raise ValueError("Input exceeds 8 MiB")
        output = convert(json.loads(raw), args.namespace)
        if args.input.resolve() == args.output.resolve():
            raise ValueError("Output must differ from the input")
        with args.output.open("x", encoding="ascii", newline="\n") as f:
            f.write(output)
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        print("Snapshot export failed: invalid input, limits, or output already exists.", file=sys.stderr)
        return 1
    print("Snapshot created locally. No network request was made.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
