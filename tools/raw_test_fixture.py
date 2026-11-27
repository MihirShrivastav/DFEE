"""Read-only RAW fixture lookup for tests; never copies a photo into the repo."""

import os
from pathlib import Path


def raw_fixture(local_directory, extension=".arw"):
    configured = os.environ.get("DFEE_TEST_RAW_DIR")
    directory = Path(configured) if configured else Path(local_directory)
    candidates = [p for p in directory.iterdir() if p.is_file() and p.suffix.lower() == extension.lower()]
    if not candidates:
        raise FileNotFoundError(f"No {extension} fixture in {directory}; set DFEE_TEST_RAW_DIR to a read-only RAW collection")
    return min(candidates, key=lambda p: (p.stat().st_size, p.name)).resolve()
