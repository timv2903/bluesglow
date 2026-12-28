"""Merges the gcov data of all test programs (called by coverage.sh).

A header counts once, however many programs include it: a line is reached if one of them
reaches it. Prints a table and writes the unreached lines to <build>/coverage.txt.
"""
import json
import os
import subprocess
import sys

root, build = sys.argv[1:3]
lines = {}   # file -> line -> how often
for folder, _, files in os.walk(build):
    for name in files:
        if not name.endswith(".gcda"):
            continue
        out = subprocess.run(["gcov", "--json-format", "--stdout", os.path.join(folder, name)], cwd=build, capture_output=True, text=True).stdout
        for doc in out.splitlines():
            for f in json.loads(doc)["files"]:
                path = os.path.relpath(os.path.join(build, f["file"]), root)
                if path.startswith(("dsp/", "plugin/")):
                    count = lines.setdefault(path, {})
                    for l in f["lines"]:
                        count[l["line_number"]] = count.get(l["line_number"], 0) + l["count"]

total = reached = 0
with open(os.path.join(build, "coverage.txt"), "w") as report:
    for path in sorted(lines):
        source = open(os.path.join(root, path), encoding="utf-8").read().splitlines()
        missing = sorted(n for n, c in lines[path].items() if c == 0)
        total += len(lines[path])
        reached += len(lines[path]) - len(missing)
        print(f"{path:32} {len(lines[path]):5} lines  {100 - 100 * len(missing) / len(lines[path]):6.1f} %")
        for n in missing:
            report.write(f"{path}:{n}: {source[n - 1].strip()}\n")
print(f"{'total':32} {total:5} lines  {100 * reached / total:6.1f} %   (unreached lines: {os.path.join(build, 'coverage.txt')})")
