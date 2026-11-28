"""Losslessly archive explicitly selected, completed guard-owned color atlases."""

import argparse
import gzip
import json
from pathlib import Path
import sys

REPO = Path(__file__).resolve().parents[1]
if str(REPO) not in sys.path:
    sys.path.insert(0,str(REPO))
from tools import research_storage
from tools.clipped_highlight_reference import digest
from tools.halation_reference import save_json


def archive(output,paths):
    output = research_storage.validate_output(REPO,output)
    root = (REPO/"test-outputs").resolve()
    paths = [Path(p).absolute() for p in paths]
    if not paths or len(set(paths))!=len(paths):
        raise ValueError("Select distinct explicit atlas paths")
    for path in paths:
        if (path.name!="color-atlas.json" or path.parent.parent!=root
                or not path.is_file() or path.with_suffix(".json.gz").exists()):
            raise ValueError("Only top-level completed research color atlases are eligible")
        for ancestor in (path,path.parent,root):
            if research_storage.is_link(ancestor):
                raise ValueError("Refusing linked atlas or ancestor")
        guard = json.loads((path.parent/".dfee-research-run.json").read_text())
        if guard["status"]!="complete" or "tools/portra_color_reference.py" not in guard["command"]:
            raise ValueError("Atlas producer is not the completed known research runner")
    output.mkdir()
    records = []
    for path in paths:
        data = path.read_bytes()
        json.loads(data)
        destination = path.with_suffix(".json.gz")
        destination.write_bytes(gzip.compress(data,mtime=0))
        if gzip.decompress(destination.read_bytes())!=data:
            raise ValueError("Archive byte verification failed")
        records.append({"original":str(path),"retained":str(destination),
            "original_sha256":digest(path),"archive_sha256":digest(destination),
            "original_bytes":len(data),"archive_bytes":destination.stat().st_size})
        path.unlink()
        save_json(output/"report.json",{"schema":"dfee.lossless-atlas-retention.v1","records":records})
    print({"reclaimed_bytes":sum(r["original_bytes"]-r["archive_bytes"] for r in records)})


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output",required=True,type=Path)
    parser.add_argument("--files",required=True,nargs="+",type=Path)
    args = parser.parse_args()
    archive(args.output,args.files)
