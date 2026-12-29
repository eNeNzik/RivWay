"""Exercise reporting on out-of-order, partial and failed scenario runs."""
from pathlib import Path
from runpy import run_path
from tempfile import TemporaryDirectory

tools = run_path(str(Path(__file__).resolve().with_name("ScenarioReport.py")))
report = tools["report"]
events, cars = tools["catalogue"]()
assert len(events) == 116 and len(cars) == 20
assert sum(free for _, _, free in events) == 16
assert events[0] == ("ПОРТОВА ДАМБА", "Вільна їзда", True)
assert events[10] == ("ОЗЕРНА СТАНЦІЯ", "Вільна їзда", True)
assert events[13][0] == "ПЕРЕХОПЛЕННЯ НА ДАМБІ" and not events[13][2]
assert events[51][0] == "ЧОВНОВА СТАНЦІЯ" and events[51][2]
assert not events[-1][2]
header = "case,event,model,hz,medal,result,distance_m,civilian_kmh,contacts,crashes\n"
won = "51,1,Challenger,60,3,PASS,1234,72,1,0\n"
lost = "52,1,M4,45,0,PASS,500,54,1,1\n"
cruise = "53,0,Chiron,120,0,PASS,650,65,0,0\n"
bug = "54,6,RS5,30,0,skipped_gate,900,63,0,0\n"


with TemporaryDirectory() as folder:
    path = Path(folder) / "cases-51-54.csv"

    def run(rows):
        path.write_text(header + rows, encoding="utf-8")
        return report(path)

    content, failures = run(cruise + lost + bug + won)
    assert failures == 1
    assert "Test-Scenarios.cmd 1 54" in content and "skipped_gate" in content
    assert "КОЛО ОСТРОВА" in content and "Audi RS 5 Sportback Competition" in content
    assert "| 1 | ГОРИЗОНТ | Гонка | 2 | 1 | 1 | 52 / 51 |" in content
    assert "З медаллю завершено 1 з 2 " in content and "2,4 км" in content
    assert run(won + lost + cruise + bug) == (content, 1)
    clean, failures = run(won + lost + cruise + bug.replace("skipped_gate", "PASS"))
    assert not failures and "Повторити збої" not in clean
    full = won + lost + cruise + bug
    for bad in (won + lost + cruise, won + won + lost + cruise, full.replace("51,1,", "51,-1,"),
                full.replace("500", "nan"), full.replace("skipped_gate", "")):
        try:
            run(bad)
        except ValueError:
            continue
        raise AssertionError(f"Unexpectedly accepted {bad!r}")

print("Scenario report PASS: replay commands, medals, shuffled cases, incomplete and invalid runs")
