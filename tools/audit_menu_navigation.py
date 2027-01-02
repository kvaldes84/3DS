from pathlib import Path

menu = Path("source/menu.c").read_text(encoding="utf-8")
if "selected_circuit == 0u" not in menu:
    raise SystemExit("Circuit up-navigation wrap guard missing")
if "? (unsigned)CIRCUIT_COUNT - 1u" not in menu:
    raise SystemExit("Circuit up-navigation does not wrap to the final circuit")
if "(selected_circuit + 1u) % CIRCUIT_COUNT" not in menu:
    raise SystemExit("Circuit down-navigation does not wrap to the first circuit")
if "CIRCUIT_COUNT" not in menu or "circuit_ids[selected_circuit]" not in menu:
    raise SystemExit("Circuit navigation is not driven by the circuit roster")
print("Menu circuit navigation audit passed.")
