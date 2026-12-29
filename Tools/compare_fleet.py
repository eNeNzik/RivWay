"""Create Saved/Tests/Comparison.html from the stock and current review renders.

Run python -I Tools/compare_fleet.py [--views Saved/Screenshots/Gallery].
Images stay in their original directories. Rebuild the page if they move.
"""

import argparse
import csv
import json
import os
from pathlib import Path
import struct
from urllib.parse import quote


ROOT = Path(__file__).resolve().parents[1]
SAVED = ROOT / "Saved"
BEFORE = SAVED / "Stock/Saved/Scenery/Review"
AFTER = SAVED / "Scenery/Review"
OUTPUT = SAVED / "Tests/Comparison.html"
ANGLES = {"Tail": "Ззаду", "Front": "Спереду", "Side": "Збоку", "Above": "Згори"}
GAME = {"Rear": ("Гараж ззаду", "{key}Rear"), "Nose": ("Гараж спереду", "{key}Nose"),
        "Cabin": ("Салон", "Cabin_{key}"), "Road": ("На трасі", "Chase_{key}")}


def image_url(path):
    """Local file URLs relative to the page, including spaces and non-ASCII names."""
    return quote(Path(os.path.relpath(path, OUTPUT.parent)).as_posix())


def png_size(path):
    with path.open("rb") as stream:
        header = stream.read(24)
        if not header.startswith(b"\x89PNG\r\n\x1a\n") or header[12:16] != b"IHDR":
            raise ValueError(f"Expected a PNG image in {path}")
        stream.seek(-8, 2)
        if stream.read(4) != b"IEND":
            raise ValueError(f"Incomplete render in {path}")
    return struct.unpack(">II", header[16:24])


def catalog(views, before=BEFORE):
    header = (ROOT / "Source/RivWay/Garage.h").read_text(encoding="utf-8")
    roster = header.split("constexpr Vehicle Fleet[]={", 1)[1].split("};", 1)[0]
    rows = [next(csv.reader([line.strip().strip(",{}")])) for line in roster.splitlines()
            if line.lstrip().startswith('{"')]
    if len(rows) != 20 or len({r[2] for r in rows}) != len(rows):
        raise ValueError("Expected 20 unique playable cars in Garage.h")
    cars = []
    modes = dict(ANGLES, Zebra="Зебра")
    for fields in rows:
        make, model, key, year = fields[:4]
        shots = {}
        for angle in ANGLES:
            pair = [folder / f"{key}{angle}.png" for folder in (before, AFTER)]
            (w1, h1), (w2, h2) = map(png_size, pair)
            if abs(w1 * h2 - w2 * h1) > max(w1, w2):
                raise ValueError(f"Different aspect ratios for {key} {angle}")
            shots[angle] = list(map(image_url, pair))
        stripes = [AFTER / f"{key}{angle}.png" for angle in ("Zebra", "Hood")]
        for image in stripes:
            png_size(image)
        shots["Zebra"] = list(map(image_url, stripes))
        for view, label, parts in (("Chase", "Корма зблизька", ("Chase",)),
                                   ("Detail", "Деталі", ("Hub", "Prism"))):
            images = [AFTER / f"{key}{part}.png" for part in parts]
            if all(image.is_file() for image in images):
                for image in images:
                    png_size(image)
                modes[view] = label
                shots[view] = list(map(image_url, images))
        if views:
            for angle, (label, template) in GAME.items():
                image = views / (template.format(key=key) + ".png")
                if image.is_file():
                    png_size(image)
                    modes[angle] = label
                    shots[angle] = [image_url(image)]
        cars.append(dict(key=key, name=f"{make} {model}", year=year, shots=shots))
    return dict(cars=cars, modes=modes)


PAGE = r"""<!doctype html>
<html lang="uk">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="dark">
<title>RivWay · Кузови до і після</title>
<style>
*{box-sizing:border-box}
:root{--accent:#ffad60;--ink:#f2f5f7;--muted:#adb9c5;--line:#313c49;--base:#10151b;
  font:16px "Segoe UI",Arial,sans-serif;background:var(--base);color:var(--ink)}
body,h1,h2,p,figure{margin:0}
main{width:min(94%,1720px);margin:auto;padding-bottom:64px}
button,select{cursor:pointer;color:inherit;background:none;border:none;font:inherit}
button:focus-visible,select:focus-visible,input:focus-visible{outline:2px solid var(--accent);outline-offset:3px}
header,nav,.bar,.tools,.dialogbar,footer{display:flex;align-items:center;gap:12px}
header,.bar,nav,.dialogbar{justify-content:space-between}
header{padding:28px 0 20px;border-bottom:1px solid var(--line)}
.word{letter-spacing:-.075em;font-size:28px;font-weight:950;font-style:italic}
.word i,.number{color:var(--accent)}
.mono,figcaption,footer{font-size:12px;font-weight:650;letter-spacing:.095em;text-transform:uppercase;color:var(--muted)}
.bar{padding:28px 0 19px;flex-wrap:wrap}
h1{font-size:clamp(28px,3.2vw,50px);line-height:1.08;letter-spacing:-.04em;font-weight:650}
.bar p{color:var(--muted);line-height:1.55;max-width:55ch;font-size:15px}
nav{position:sticky;top:0;background:var(--base);z-index:2;padding:12px 0;border-bottom:1px solid var(--line);flex-wrap:wrap}
.tools{gap:5px;flex-wrap:wrap}
.tools button,select,.dialogbar button{border-radius:5px;padding:9px 13px;font-size:14px;font-weight:600}
.tools button{color:var(--muted)}
.tools button:hover,.dialogbar button:hover{background:#26313d;color:white}
.tools button[aria-pressed="true"]{background:var(--accent);color:#1d1d1f}
select{background:#1d2630;border:1px solid #455362;padding-right:8px;max-width:100%}
#cars{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:4px clamp(18px,2vw,36px)}
.car{padding:0;text-align:left;min-width:0;scroll-margin-top:var(--nav-height,128px)}
.name{display:flex;align-items:baseline;gap:12px;padding:23px 0 13px}
.name strong,h2{letter-spacing:-.02em;font-size:clamp(16px,1.45vw,23px);font-weight:600}
.year{margin-left:auto;letter-spacing:.04em}
.pair{display:grid;grid-auto-columns:minmax(0,1fr);grid-auto-flow:column;gap:2px;
  background:#1e2833;overflow:hidden;border-radius:7px}
.studio{background:radial-gradient(ellipse 39% 11% at 51% 77%,#0004,transparent),
  linear-gradient(168deg,#a5b1bc,#8593a0 47%,#b2bdc5 93%)}
.stripes{background:#778492}
.photo{position:relative;display:block;aspect-ratio:881/475}
.photo.single{aspect-ratio:16/9;background:#1d2630}
img{width:100%;height:100%;display:block;object-fit:contain}
.photo img{position:absolute;inset:0}
figcaption{position:absolute;left:10px;top:10px;padding:4px 8px;background:#10161de3;
  border-radius:3px;color:#f3f6fa;font-size:11px;pointer-events:none}
.right{left:auto;right:10px;color:var(--accent)}
.car:hover .pair{box-shadow:0 0 0 2px var(--accent)}
.car:hover .name{color:var(--accent)}
#cars.solo{grid-template-columns:1fr}
footer{border-top:1px solid var(--line);margin-top:32px;padding-top:18px;justify-content:space-between;flex-wrap:wrap}
dialog{width:min(96%,1280px);max-width:96vw;padding:14px;background:#131c25;
  border:1px solid #52606c;border-radius:12px;color:inherit}
dialog[open]{display:flex;flex-direction:column;max-height:96dvh}
dialog::backdrop{background:#05080bed}
body:has(dialog[open]){overflow:hidden}
.dialogbar{padding-bottom:12px;flex-shrink:0}
.dialogbar .tools{flex-wrap:nowrap}
.dialogbar button{font-size:22px;line-height:1;padding:8px 13px}
#angles{padding-top:12px;flex-shrink:0}
#stage{--split:50%;position:relative;border-radius:6px;overflow:hidden;height:min(67vh,58vw)}
.overlay{position:absolute;inset:0;clip-path:inset(0 calc(100% - var(--split)) 0 0)}
#wipe{position:absolute;inset:0;width:100%;height:100%;margin:0;opacity:0;cursor:ew-resize}
.divider{position:absolute;top:0;bottom:0;left:var(--split);width:2px;background:white;pointer-events:none}
.divider::after{content:"↔";font:bold 21px Arial;position:absolute;top:50%;left:50%;
  transform:translate(-50%,-50%);background:#10151b;color:white;border:2px solid white;
  border-radius:50%;width:36px;line-height:36px;text-align:center}
#stage:focus-within .divider::after{border-color:var(--accent);color:var(--accent)}
@media(max-width:1020px){#cars{grid-template-columns:1fr}.bar{align-items:start}.bar p{max-width:100%}}
@media(max-width:640px){
  main{width:93%}header{padding:14px 0}.word{font-size:23px}.mono{font-size:10px}
  .bar{padding:18px 0 10px}.bar p{font-size:13px}
  nav{gap:7px}.tools{gap:3px}.tools button,select{font-size:13px;padding:8px}
  select{width:100%}.name{gap:7px}.pair{grid-auto-flow:row}
  .dialogbar{gap:4px}.dialogbar button{padding:8px}
  #stage{height:min(42vh,70vw)}
  figcaption{left:6px;top:6px;font-size:10px}.right{left:auto;right:6px}
}
@media(max-height:500px){
  nav{position:static}
  dialog{padding:7px}.dialogbar{padding-bottom:5px}#angles{padding-top:5px}
  #angles button{padding:7px;font-size:13px}
}
</style>
<main>
  <header><div class="word">RIV<i>WAY</i></div><span class="mono">Майстерня · 20 моделей</span></header>
  <div class="bar"><h1>Кузови до і після</h1>
    <p id="note" aria-live="polite"></p>
  </div>
  <nav aria-label="Перегляд автопарку">
    <div class="tools" id="views"></div>
    <select id="filter" aria-label="Автомобіль"><option value="">Усі автомобілі</option></select>
  </nav>
  <section id="cars" aria-label="Порівняння"></section>
  <footer><span>RivWay · Windows x64</span><span>Blender · Unreal Engine 5.9</span></footer>
</main>
<dialog aria-labelledby="title">
  <div class="dialogbar"><h2 id="title" aria-live="polite"></h2>
    <div class="tools">
      <button id="prev" aria-label="Попереднє авто">←</button>
      <button id="next" aria-label="Наступне авто">→</button>
      <button id="close" aria-label="Закрити">×</button>
    </div>
  </div>
  <figure id="stage"></figure>
  <div class="tools" id="angles"></div>
</dialog>
<script>
const {cars,modes} = __FLEET__;
const $ = id => document.getElementById(id);
const dialog = document.querySelector('dialog');
let mode = 'Tail', focusCar = 0, detailAngle = 0;
const node = (tag, cls, value) => {
  const el = document.createElement(tag);
  if (cls) el.className = cls;
  if (value) el.textContent = value;
  return el;
};
const labels = () => mode === 'Zebra' ? ['Ззаду','Капот'] : mode === 'Detail' ? ['Колесо','Оптика'] : ['До','Після'];
const synchronized = () => ['Tail','Front','Side','Above'].includes(mode);
const background = () => synchronized() || mode === 'Chase' ? 'studio' : ['Zebra','Detail'].includes(mode) ? 'stripes' : '';
function controls(id) {
  for (const [key, name] of Object.entries(modes)) {
    const b = node('button','',name);
    b.dataset.mode = key;
    b.onclick = () => {
      mode = key;
      if (dialog.open) {
        if (!cars[focusCar].shots[key]) focusCar = cars.findIndex(c => c.shots[key]);
        show();
        updateControls();
        return;
      } else if ($('filter').value && !cars[+$('filter').value].shots[key]) {
        $('filter').value = '';
      }
      render();
    };
    $(id).append(b);
  }
}
function picture(car, i, large=false) {
  const image = new Image();
  image.loading = large ? 'eager' : 'lazy';
  image.alt = [car.name,modes[mode],car.shots[mode].length > 1 ? labels()[i] : ''].join(' ');
  image.src = car.shots[mode][i];
  return image;
}
function updateControls() {
  document.querySelectorAll('[data-mode]').forEach(b => b.setAttribute('aria-pressed', b.dataset.mode === mode));
}
function render() {
  const grid = $('cars'), selected = $('filter').value;
  const summary = synchronized()
    ? 'Обидві версії знято з однієї точки. Натисніть на пару й пересувайте межу, щоб порівняти деталі.'
    : mode === 'Zebra'
      ? 'Смуги на оновленому кузові показують, як змінюється кривизна поверхні. Виберіть ракурс для збільшення.'
      : mode === 'Detail' ? 'Передні колеса та фари зблизька. Виберіть деталь для збільшення.'
      : mode === 'Chase' ? 'Студійний ракурс позаду автомобіля. Виберіть автомобіль для збільшення.'
      : 'Оновлені автомобілі в Unreal Engine 5.9. Виберіть кадр для збільшення.';
  const count = cars.filter(c => c.shots[mode]).length;
  $('note').textContent = summary + (count < cars.length ? ' Доступно ' + count + ' з 20.' : '');
  updateControls();
  grid.classList.toggle('solo', selected !== '');
  grid.replaceChildren();
  cars.forEach((car,i) => {
    $('filter').options[i+1].disabled = !car.shots[mode];
    if (!car.shots[mode] || (selected !== '' && i !== +selected)) return;
    const tile = node('button','car');
    tile.id = car.key;
    tile.setAttribute('aria-label','Збільшити ' + car.name);
    tile.setAttribute('aria-haspopup','dialog');
    const text = node('span','name'), pair = node('span','pair');
    text.append(node('span','mono number',String(i+1).padStart(2,'0')),node('strong','',car.name),
                node('span','mono year',car.year));
    const single = car.shots[mode].length === 1;
    car.shots[mode].forEach((src,j) => {
      const f = node('figure','photo ' + (background() || 'single'));
      f.append(picture(car,j));
      if (!single) f.append(node('figcaption',j ? 'right' : '',labels()[j]));
      pair.append(f);
    });
    tile.append(text,pair);
    tile.onclick = e => {
      focusCar = i;
      show(e.target.closest('figure') === pair.lastChild ? 1 : 0);
      dialog.showModal();
    };
    grid.append(tile);
  });
}
function show(angle=0) {
  const car = cars[focusCar], stage = $('stage');
  const restoreFocus = stage.contains(document.activeElement);
  detailAngle = angle;
  $('title').textContent = car.name + ' · ' + car.year;
  stage.className = background();
  stage.replaceChildren();
  if (synchronized()) {
    const slider = node('input');
    slider.id = 'wipe';
    slider.type = 'range';
    slider.value = 50;
    slider.setAttribute('aria-label','Межа між версіями до і після');
    slider.oninput = () => stage.style.setProperty('--split',slider.value + '%');
    slider.oninput();
    const left = node('div','overlay ' + background());
    left.append(picture(car,0,true));
    stage.append(picture(car,1,true),left,node('span','divider'),slider,
                 node('figcaption','','До'),node('figcaption','right','Після'));
  } else if (car.shots[mode].length === 2) {
    stage.append(picture(car,angle,true),node('figcaption','',labels()[angle]));
    const flip = node('button','right',labels()[1-angle] + ' ↔');
    flip.style.cssText = 'position:absolute;bottom:12px;padding:9px;background:#10161de3;border-radius:4px';
    flip.onclick = () => show(1-angle);
    stage.append(flip);
    if (restoreFocus) flip.focus();
  } else stage.append(picture(car,0,true));
}
function step(delta) {
  do { focusCar = (focusCar + delta + cars.length) % cars.length; } while (!cars[focusCar].shots[mode]);
  show(detailAngle);
}
cars.forEach((car,i) => $('filter').add(new Option(car.name,i)));
$('filter').onchange = () => { render(); window.scrollTo(0,0); };
$('prev').onclick = () => step(-1);
$('next').onclick = () => step(1);
$('close').onclick = () => dialog.close();
dialog.onclose = () => {
  if ($('filter').value !== '') $('filter').value = focusCar;
  render();
  const tile = $(cars[focusCar].key);
  tile.focus({preventScroll:true});
  tile.scrollIntoView({block:'start'});
};
dialog.onkeydown = e => {
  if (e.target.id !== 'wipe' && ['ArrowLeft','ArrowRight'].includes(e.key)) {
    e.preventDefault();
    step(e.key === 'ArrowLeft' ? -1 : 1);
  }
};
controls('views');
controls('angles');
const nav = document.querySelector('nav');
new ResizeObserver(() => {
  const height = getComputedStyle(nav).position === 'sticky' ? nav.offsetHeight : 0;
  $('cars').style.setProperty('--nav-height', height + 'px');
}).observe(nav);
render();
</script>
</html>"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--views", type=Path, help="Directory containing optional Unreal captures")
    parser.add_argument("--previous", type=Path, help="Compare against an intermediate Review directory in a separate gallery")
    args = parser.parse_args()
    if args.views and not args.views.is_dir():
        parser.error(f"Missing capture directory {args.views}")
    data = catalog(args.views, args.previous or BEFORE)
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", "\\u003c")
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    path = OUTPUT.with_name("Refinement.html") if args.previous else OUTPUT
    html = PAGE.replace("Кузови до і після", "Зміни форми кузовів після першої серії") if args.previous else PAGE
    path.write_text(html.replace("__FLEET__", payload), encoding="utf-8")
    print(path)
    for angle in data["modes"]:
        print(angle, sum(angle in car["shots"] for car in data["cars"]))


if __name__ == "__main__":
    main()
