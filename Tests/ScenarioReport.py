"""Summarise a Test-Scenarios.cmd CSV using the current game's route names."""
import argparse
import csv
import math
import re
from collections import Counter, defaultdict
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[1] / "Source" / "RivWay"
TITLE = "# RivWay · Тестовий водій"


def catalogue():
    # The CSV stores stable event indices and mesh keys. Read the same labels
    # that Unreal uses rather than maintaining a separate list of routes.
    text = (SOURCE / "Dashboard.h").read_text(encoding="utf-8")

    def labels(name):
        group = text.split(f"auto {name}=RivText::Labels(", 1)[1].split(");", 1)[0]
        return re.findall(r'TEXT\("([^"]+)"\)', group)

    road = (SOURCE / "RoadSession.h").read_text(encoding="utf-8")
    kinds = road.split("enum class Event {", 1)[1].split("}", 1)[0]
    local = dict(zip((key.strip() for key in kinds.split(",")), labels("Kinds"), strict=True))
    # District(index) is a free drive, interleaved with races. Keep the
    # exact order of the array so all saved IDs still match the HUD.
    entries = road.split("constexpr Destination Events[]={", 1)[1].split("};", 1)[0]
    keys = [kind or "Cruise" for kind in re.findall(
        r'^\s*(?:\{Event::(\w+),|District\(\d+\))', entries, re.M)]
    events = [(name, local[key], key == "Cruise")
              for name, key in zip(labels("Events"), keys, strict=True)]
    garage = (SOURCE / "Garage.h").read_text(encoding="utf-8")
    cars = {key: f"{make} {model}" for make, model, key in
            re.findall(r'^\s*\{"([^"]+)","([^"]+)","([^"]+)",\d{4},', garage, re.M)}
    if not cars or not events:
        raise ValueError("Empty RivWay catalogue")
    return events, cars


def report(path):
    match = re.fullmatch(r"cases-(\d+)-(\d+)\.csv", path.name)
    if not match:
        raise ValueError("Expected cases-FIRST-LAST.csv")
    first, last = map(int, match.groups())
    events, cars = catalogue()
    by_event = defaultdict(list)
    models, rates = Counter(), Counter()
    seen, failures, gold = set(), [], set()
    distance = fastest = 0.
    contacts = crashes = medals = starts = 0
    with path.open(encoding="utf-8-sig", newline="") as src:
        for row in csv.DictReader(src):
            case, event, hz, medal = (int(row[col]) for col in ("case", "event", "hz", "medal"))
            if case in seen or not first <= case <= last:
                raise ValueError(f"Duplicate or unexpected case {case}")
            if not 0 <= event < len(events) or hz <= 0 or medal not in range(4):
                raise ValueError(f"Invalid event, frequency or medal in case {case}")
            result = row["result"]
            if not re.fullmatch(r"[a-zA-Z0-9_]+", result or ""):
                raise ValueError(f"Missing or invalid result in case {case}")
            seen.add(case)
            name, _, cruise = events[event]
            car = cars[row["model"]]
            models[car] += 1
            rates[hz] += 1
            if result != "PASS":
                failures.append((case, result, name, car, hz))
                continue
            km, speed = float(row["distance_m"]) / 1000, float(row["civilian_kmh"])
            if not math.isfinite(km + speed) or min(km, speed) < 0:
                raise ValueError(f"Invalid telemetry in case {case}")
            distance += km
            fastest = max(speed, fastest)
            contacts += int(row["contacts"])
            crashes += int(row["crashes"])
            if not cruise:
                starts += 1
                medals += medal > 0
                if medal == 3:
                    gold.add(event)
            by_event[event].append((medal, case))
    if not seen or len(seen) != last - first + 1:
        raise ValueError(f"Incomplete CSV: expected {last - first + 1} rows, received {len(seen)}")
    total = sum(not cruise for _, _, cruise in events)
    n = len(seen)
    km_text = f"{distance:.1f}".removesuffix(".0").replace(".", ",")
    speed_text = f"{fastest:.1f}".removesuffix(".0").replace(".", ",")
    out = [TITLE, "", f"[Вихідні дані]({path.name}) · Сценарії {first}–{last}", "",
           f"**{n - len(failures)} з {n} перевірок пройдено. Технічних збоїв — {len(failures)}.**", "",
           "Програна подія або аварія може бути коректним результатом. "
           "У статистику заїздів входять лише сценарії, які пройшли технічні перевірки.", ""]
    if failures:
        out.extend(["## Повторити збої", "", "| Випадок | Причина | Маршрут | Авто | Гц | Команда |",
                    "|---:|---|---|---|---:|---|"])
        for case, result, name, car, hz in sorted(failures):
            out.append(f"| {case} | {result} | {name} | {car} | {hz} | " +
                       f"`Test-Scenarios.cmd 1 {case}` |")
        out.append("")
    out.extend(["## Результати заїздів", "",
                f"- З медаллю завершено {medals} з {starts} стартів. "
                f"Кількість подій із золотом — {len(gold)} із {total}.",
                f"- Кількість перевірок у вільній їзді — {n - len(failures) - starts}.",
                f"- Загальна відстань {km_text} км. Найвища швидкість цивільного авто {speed_text} км/год.",
                f"- Зафіксовано {contacts} контактів і {crashes} аварій.",
                "- Частоти керування " + ", ".join(f"{hz} Гц × {rates[hz]}" for hz in sorted(rates)) + ".",
                "", "## Автомобілі", "", "| Модель | Сценаріїв |", "|---|---:|"])
    out.extend(f"| {model} | {models[model]} |" for model in cars.values())
    out.extend(["", "## Маршрути", "",
                "Спочатку показано події з найменшою часткою золота. Остання колонка містить "
                "номери сценаріїв із найнижчою та найвищою медаллю. Для повторення виконай "
                "`Test-Scenarios.cmd 1 НОМЕР` із кореневої теки проєкту.", "",
                "| ID | Маршрут | Тип | Пройдено | Медалі | Золото | Випадки |", "|---:|---|---|---:|---:|---:|---|"])
    rows = []
    for event, runs in by_event.items():
        name, kind, cruise = events[event]
        wins = sum(m == 3 for m, _ in runs)
        awards = sum(m > 0 for m, _ in runs)
        counts = "— | —" if cruise else f"{awards} | {wins}"
        sample = " / ".join(str(c) for c in dict.fromkeys((min(runs)[1], max(runs)[1])))
        rows.append((cruise, wins / len(runs), event,
                     f"| {event} | {name} | {kind} | {len(runs)} | {counts} | {sample} |"))
    out.extend(line for *_, line in sorted(rows))
    return "\n".join(out) + "\n", len(failures)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("csv", type=Path)
    path = cli.parse_args().csv
    try:
        content, failures = report(path)
        dest = path.with_suffix(".md")
        if dest.exists() and not dest.read_text(encoding="utf-8").startswith(TITLE + "\n"):
            raise ValueError("Refusing to replace an unrelated file")
        dest.write_text(content, encoding="utf-8")
    except (IndexError, KeyError, TypeError, ValueError, OSError, csv.Error) as exc:
        cli.error(str(exc))
    print(f"RivWay report: {dest} | failures={failures}")
    return int(failures != 0)


if __name__ == "__main__":
    raise SystemExit(main())
