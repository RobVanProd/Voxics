#!/usr/bin/env python3
"""Observe the stock prefix; no new rows or changes to physics."""
from hashlib import sha256
from pathlib import Path
import subprocess
import sys

raw = subprocess.check_output([sys.executable, Path(__file__).with_name("peak_copy.py")])
if sha256(raw).hexdigest() != "8796559d53ad321c92ce6de4a3010654a4d3e074682ccf5677bbf474c9c8c0ba":
    raise SystemExit("re-audit peak taps")
source = raw.decode("ascii")
old = "tick_+1==31 || tick_+1==33 || tick_+1==34"
if source.count(old) != 1:
    raise SystemExit("re-audit tap sites")
print(source.replace(old, "tick_+1>=34 && tick_+1<=136"), end="")
