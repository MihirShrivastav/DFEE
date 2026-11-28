"""Supervise research commands without deleting source photos or existing evidence."""

import argparse
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time


GIB = 1024 ** 3
MIB = 1024 ** 2
MIN_FREE = 5 * GIB
MAX_GENERATED = GIB
ACTIVE_BUILDS = {"windows-msvc-vcpkg", "windows-msvc", "ninja-dev", "cie-spectral-cache"}
SOURCE_EXTENSIONS = {".jpg", ".jpeg", ".raf", ".nef", ".cr2", ".cr3", ".arw", ".dng"}


def is_link(path):
    return path.is_symlink() or (hasattr(path, "is_junction") and path.is_junction())


def tree_bytes(path):
    if not path.exists() or is_link(path):
        return 0
    if path.is_file():
        try:
            return path.stat().st_size
        except FileNotFoundError:
            return 0
    total = 0
    pending = [path]
    while pending:
        directory = pending.pop()
        if is_link(directory):
            continue
        try:
            with os.scandir(directory) as entries:
                for entry in entries:
                    try:
                        child = Path(entry.path)
                        if entry.is_symlink() or is_link(child):
                            continue
                        if entry.is_dir(follow_symlinks=False):
                            pending.append(child)
                        elif entry.is_file(follow_symlinks=False):
                            total += entry.stat(follow_symlinks=False).st_size
                    except FileNotFoundError:
                        continue  # A producer may replace a temporary report.
        except FileNotFoundError:
            continue  # Test/proxy cleanup may remove a directory after enqueueing.
    return total


def generated_bytes(repo):
    total = 0
    outputs = repo / "test-outputs"
    if outputs.exists():
        for path in outputs.iterdir():
            if path.is_file() and path.suffix.lower() in SOURCE_EXTENSIONS:
                continue
            total += tree_bytes(path)
    builds = repo / "cpp_engine/out/build"
    if builds.exists():
        for path in builds.iterdir():
            if path.is_dir() and path.name not in ACTIVE_BUILDS:
                total += tree_bytes(path)
            elif path.is_file() and path.suffix.lower() == ".pfm":
                total += tree_bytes(path)
    external = Path(os.environ.get("LOCALAPPDATA", str(repo / ".absent-localappdata"))) / "DFEE-audits"
    total += tree_bytes(external)
    return total


def validate_output(repo, output):
    root = (repo / "test-outputs").resolve()
    absolute = Path(os.path.abspath(output))
    if absolute == root or root not in absolute.parents:
        raise ValueError("Research output must be a new child directory of this workspace's test-outputs")
    for path in (absolute, *absolute.parents):
        if is_link(path):
            raise ValueError(f"Refusing linked output or ancestor: {path}")
        if path == root:
            break
    if absolute.exists():
        raise ValueError("Output already exists; use a new directory")
    if not absolute.parent.is_dir():
        raise ValueError("Output parent must exist")
    return absolute


def check_budget(free, used, run_size, limit, reserved=0):
    if free < MIN_FREE + reserved:
        raise RuntimeError("Storage reserve reached: keep at least 5 GiB free")
    if used + reserved > MAX_GENERATED:
        raise RuntimeError("Generated research artifacts exceed the 1 GiB workspace budget; clean them first")
    if run_size > limit:
        raise RuntimeError("This run exceeded its artifact budget")


def stop_process(process):
    if process.poll() is not None:
        return
    if os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"],
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait()


def run(repo, output, command, limit):
    if not 0 < limit <= MAX_GENERATED:
        raise ValueError("Run budget must be positive and no greater than 1024 MiB")
    output = validate_output(repo, output)
    check_budget(shutil.disk_usage(output.parent).free, generated_bytes(repo), 0, limit, reserved=limit)
    record = {"schema": "dfee.research-run.v1", "command": command, "output": str(output),
              "run_limit_bytes": limit, "workspace_limit_bytes": MAX_GENERATED,
              "minimum_free_bytes": MIN_FREE, "status": "running", "peak_run_bytes": 0}
    print(f"Storage guard: {limit // MIB} MiB run limit, 1 GiB workspace limit, 5 GiB reserve", flush=True)
    options = {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == "nt" else {"start_new_session": True}
    process = subprocess.Popen(command, cwd=repo, **options)
    try:
        while True:
            size = tree_bytes(output)
            record["peak_run_bytes"] = max(record["peak_run_bytes"], size)
            check_budget(shutil.disk_usage(output.parent).free, generated_bytes(repo), size, limit)
            code = process.poll()
            if code is not None:
                record["exit_code"] = code
                record["status"] = "complete" if code == 0 else "failed"
                break
            time.sleep(.5)
    except Exception as error:
        record["status"] = "stopped_by_storage_guard"
        record["error"] = str(error)
        stop_process(process)
        record["exit_code"] = 1
    finally:
        stop_process(process)
        if not output.exists():
            output.mkdir()
        # Do not follow a producer-created link when publishing the run manifest.
        if not is_link(output) and output.is_dir():
            temporary = output / ".dfee-research-run.json.tmp"
            temporary.write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
            temporary.replace(output / ".dfee-research-run.json")
    if record.get("error"):
        print(record["error"], file=sys.stderr)
    return record["exit_code"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[1])
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("status")
    command = sub.add_parser("run")
    command.add_argument("--output", required=True, type=Path)
    command.add_argument("--limit-mib", type=int, default=256)
    command.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    repo = args.repo.resolve()
    if args.action == "status":
        print(json.dumps({"generated_mib": round(generated_bytes(repo) / MIB, 2),
                          "limit_mib": MAX_GENERATED // MIB,
                          "workspace_free_gib": round(shutil.disk_usage(repo).free / GIB, 2)}, indent=2))
        return 0
    argv = args.command[1:] if args.command[:1] == ["--"] else args.command
    if not argv:
        parser.error("A research command is required after --")
    return run(repo, args.output, argv, args.limit_mib * MIB)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (ValueError, RuntimeError, OSError) as error:
        print(f"Research storage check failed: {error}", file=sys.stderr)
        raise SystemExit(1)
