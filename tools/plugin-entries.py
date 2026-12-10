#!/usr/bin/env python3
"""Emit installed plugin entries as TSV: kind, full id, plugin id, source dir."""
import tomllib
from pathlib import Path

roots = [
    Path.home() / ".config/noctalia/local-plugins",
    Path.home() / ".local/state/noctalia/plugins/materialized",
]
kinds = ("panel", "widget", "desktop_widget", "layer")
for root in roots:
    if not root.exists():
        continue
    for manifest in sorted(root.glob("**/plugin.toml")):
        try:
            data = tomllib.loads(manifest.read_text())
        except Exception:
            continue
        plugin_id = data.get("id")
        if not plugin_id:
            continue
        for kind in kinds:
            for entry in data.get(kind, []):
                entry_id = entry.get("id")
                if entry_id:
                    print(f"{kind}\t{plugin_id}:{entry_id}\t{plugin_id}\t{manifest.parent}")
