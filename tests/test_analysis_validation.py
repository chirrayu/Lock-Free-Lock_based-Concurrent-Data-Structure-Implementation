#!/usr/bin/env python3
"""In-memory edge cases for the CSV validation logic.

No synthetic CSV files are written. Real committed rows are copied into memory
and deliberately corrupted, then the validator must reject them.
"""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "analysis"))

import analyze  # noqa: E402


def expect_fail(label, action) -> None:
    try:
        action()
    except SystemExit:
        print(f"rejected: {label}")
        return
    raise AssertionError(f"validator accepted corrupted case: {label}")


pilot = analyze.load_csv(analyze.PILOT_CSV)
analyze.validate_pilot(pilot)
pins = analyze.load_csv(analyze.PIN_CSV)
analyze.validate_pins(pins)
print("real_data_valid")

expect_fail("pilot missing one row", lambda: analyze.validate_pilot(pilot.drop(pilot.index[0])))

mutated = pilot.copy()
mutated.loc[mutated.index[0], "platform"] = "Linux"
expect_fail("pilot platform not homogeneous", lambda: analyze.validate_pilot(mutated))

mutated = pilot.copy()
mutated["platform"] = "Linux"
expect_fail("pilot not labelled Windows-MSYS2", lambda: analyze.validate_pilot(mutated))

mutated = pilot.copy()
mutated.loc[mutated.index[0], "repetition"] = 1
expect_fail("pilot repetition indices altered", lambda: analyze.validate_pilot(mutated))

mutated = pilot.copy()
mutated.loc[mutated.index[0], "latency_p99_ns"] = mutated.loc[
    mutated.index[0], "latency_max_ns"
] + 1.0
expect_fail("pilot p99 above max", lambda: analyze.validate_pilot(mutated))

mutated = pilot.copy()
mutated["cpu_utilization"] = float("nan")
analyze.validate_pilot(mutated)
print("accepted: cpu_utilization N/A")

expect_fail("pin probe missing one row", lambda: analyze.validate_pins(pins.drop(pins.index[0])))

print("ANALYSIS_EDGE_PASS")
