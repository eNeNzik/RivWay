"""Check the three RivWay UI languages without loading Unreal."""
from pathlib import Path
import json
import re

ROOT = Path(__file__).resolve().parents[1] / "Source" / "RivWay"
pairs = {}
formats = re.compile(r"%(?:[ .+0-9-]*[difs]|%)")
for line in (ROOT / "Messages.inl").read_text(encoding="utf-8").splitlines():
    if line.startswith("//") or not line.strip():
        continue
    match = re.fullmatch(r"\s*LINE\((.+)\)", line)
    assert match, line
    uk, en, ru = json.loads("[" + match[1] + "]")
    assert uk not in pairs and en.strip() and ru.strip(), uk
    assert formats.findall(uk) == formats.findall(en) == formats.findall(ru), uk
    assert not re.search(r"[А-яІіЇїЄєҐґёЁ]", en) or uk in ("Українська", "Русский"), uk
    pairs[uk] = en, ru

assert list(pairs) == sorted(pairs), "Sort the dictionary by the Ukrainian key"
used = set()
for file in ROOT.iterdir():
    if file.suffix not in (".h", ".cpp") or file.name == "RivText.cpp":
        continue
    source = file.read_text(encoding="utf-8")
    for key in re.findall(r'\b(?:RIV_)?TEXT\("([^"\n]+)"\)', source):
        if re.search(r"[А-яІіЇїЄєҐґёЁ]", key) and key != "НАСТРОЙКИ":
            used.add(key)
            assert key in pairs, (file.name, key)
assert len(used) == len(pairs), sorted(set(pairs)-used)
print(f"Translations PASS: {len(used)} labels x 3 languages, unique keys and matching format arguments")
