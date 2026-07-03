#!/usr/bin/env python3
# desc: Python — lists the runnable scripts in this folder
import os
import json

LANG_ICONS = {".py": "🐍", ".sh": "🐚"}

script_path = os.environ.get("SCRIPT_FILENAME") or os.path.abspath(__file__)
script_dir = os.path.dirname(script_path)
self_name = os.path.basename(script_path)


def read_desc(path):
	try:
		with open(path, "r", errors="replace") as f:
			lines = [next(f, "").rstrip("\n") for _ in range(2)]
	except OSError:
		return ""

	for line in lines:
		stripped = line.strip()
		if stripped.startswith("#!"):
			continue
		if stripped.startswith("# desc:"):
			return stripped[len("# desc:"):].strip()
	return ""


scripts = []

for name in sorted(os.listdir(script_dir)):
	ext = os.path.splitext(name)[1]

	if name == self_name or ext not in LANG_ICONS:
		continue

	full = os.path.join(script_dir, name)

	if not os.path.isfile(full):
		continue

	scripts.append({
		"name": name,
		"lang": LANG_ICONS[ext],
		"desc": read_desc(full) or "No description provided",
		"url": "/cgi-bin/" + name,
	})

body = json.dumps(scripts, indent=2)

print("Content-Type: application/json")
print(f"Content-Length: {len(body)}")
print()
print(body)
