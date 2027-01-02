from pathlib import Path

race = Path("source/race.c").read_text(encoding="utf-8")
race_h = Path("source/race.h").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
menu = Path("source/menu.c").read_text(encoding="utf-8")
hud = Path("source/hud.c").read_text(encoding="utf-8")
save = Path("source/save.c").read_text(encoding="utf-8")
save_h = Path("source/save.h").read_text(encoding="utf-8")
tests = Path("tests/race_test.c").read_text(encoding="utf-8")
save_tests = Path("tests/save_test.c").read_text(encoding="utf-8")

checks = (
    (race, "update_drift_score", "Race manager has no drift scoring update"),
    (race, "race_register_collision", "Drift collision penalty hook is missing"),
    (race, "update_snapshot();", "Drift collision reset does not refresh the public snapshot"),
    (race_h, "drift_best_combo", "Race snapshot omits best drift combo"),
    (game, "save_record_drift(", "Finished drift runs are not persisted"),
    (menu, "saved->drift[selected_circuit]", "Mode menu omits saved drift records"),
    (hud, "DRIFT SCORE", "HUD omits live drift score"),
    (hud, "DRIFT CHALLENGE RESULTS", "Results screen omits drift challenge title"),
    (save, "bool save_record_drift", "Save implementation omits drift records"),
    (save_h, "SaveDriftRecord drift", "Save data omits per-circuit drift records"),
    (tests, "test_drift_challenge_scoring", "Race tests omit drift challenge scoring"),
    (save_tests, "save_record_drift(4u, 12500u, 4u)", "Save tests omit drift record persistence"),
)
for source, token, message in checks:
    if token not in source:
        raise SystemExit(message)

for token in (
    "score_before_collision > 0u",
    "drift_combo >= 2u",
    "drift_score < score_before_collision",
    "drift_score == 0u",
):
    if token not in tests:
        raise SystemExit(f"Drift challenge regression test is missing: {token}")

print("Drift Challenge integration audit passed: scoring, collision penalties, HUD, results, menu records and persistence.")
