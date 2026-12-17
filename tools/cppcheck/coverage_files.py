"""Record source and header paths before Cppcheck removes temporary addon dumps."""

import json
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


for arg in sys.argv[1:]:
    if not arg.endswith(".dump"):
        continue
    dump = Path(arg)
    files = []
    with dump.open("rb") as stream:
        for _, element in ET.iterparse(stream, events=("start",)):
            if element.tag == "tok":
                break
            if element.tag == "file":
                files.append(element.attrib["name"])
    dump.with_suffix(".coverage.json").write_text(json.dumps(files), encoding="utf-8")
