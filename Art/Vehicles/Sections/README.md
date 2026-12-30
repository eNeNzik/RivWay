# Перерізи кузова

За замовчуванням гра показує деталізовані кузови RivWay з підігнаними перерізами. F7 на дорозі або в гаражі перемикає весь парк на сітки Mint з вирізаними колесами й вікнами та назад. Щоб почати з другого набору, додайте `-RivWayDonors`. Параметр `-RivWayCoachwork` має пріоритет і вибирає RivWay. Вибір діє до виходу з гри. Усі 30 машин використовують спільні для обох варіантів шасі, динамічні диски й шини та окремі супорти.

В обох наборах окреме прозоре скло підтримує тонування. У Mint салон для зовнішніх камер підігнано до внутрішньої поверхні кузова. З місця водія гра завжди показує повний салон RivWay із робочими приладами. У другому наборі текстури Mint можуть містити розмиті ділянки та намальовані відблиски. Шви, ручки, оптика й решітки додатково промальовуються в координатах кузова. Зміна кузова зберігає фізику, стан авто й мережеві дані.

Кожен JSON містить метадані вихідного GLB, його SHA-256 та радіальні зміщення кузова в міліметрах. Це орієнтири форми зі стандартних моделей Mint, згенерованих за допомогою Mint Modeler. Назви в першій колонці позначають автомобілі RivWay. Точність заводських креслень ці джерела не гарантують.

## Як відтворити обидва набори

Для звичайного експорту через `Tools/fleet.py` достатньо JSON з репозиторію. Для повторного вимірювання збережіть оригінальні статичні GLB за посиланнями нижче в `Saved/Tests/donors/` під іменами з колонки «Файл». Наприклад, для GT3 потрібен `Saved/Tests/donors/GT3.glb`. Не переекспортуйте файл перед перевіркою.

З кореня проєкту запустіть Blender 5.2 у фоновому режимі. Перша команда лише перевіряє джерела. Друга перезаписує вибрані JSON, включно з ручними правками. Щоб обробити всі 30 авто, приберіть ключі `GT3 M4` в обох командах.

```powershell
blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python Tools/fit_donors.py -- --check GT3 M4
blender --background --factory-startup --disable-autoexec --python-exit-code 1 --python Tools/fit_donors.py -- GT3 M4
```

Скрипт працює локально. Він перевіряє SHA-256 вихідного файлу та кількість трикутників до запису змін. Якщо видавець оновив модель, для відтворення потрібна попередня копія з тим самим SHA-256. Режим `--check` перевіряє лише вхідні дані. Після підгонки перегляньте зміни в `offset_mm` з урахуванням округлення до 0,1 мм.

Для нового ключа без JSON додайте калібрування осей у `HUBS` та запис у `Saved/Tests/donors/license.json`. Це масив об’єктів із полями `key`, `file`, `title`, `url`, `author`, `license`, `download`. Укажіть ліцензію CC0 та ім’я файлу відносно маніфесту. Старі каталоги `mint`, `muscle` і `mintcivil` з власними маніфестами також підтримуються. Для наявних ключів пріоритет мають метадані з репозиторію.

### Матеріали та скло

Команда `blender -b --factory-startup --python-exit-code 1 -P Tools/autoshop/surface_tiles.py` створює три безшовні карти 1024×1024. У лінійному BC7 `T_Trim_ORM` канали R, G і B містять мікрофактуру шкіри, перфорованої тканини та металізованої фарби відповідно. Дві карти нормалей у BC5 зберігають рельєф лаку й шкіри. Карти спільні для парку, тож гра тримає всі рівні деталізації цих текстур у пам'яті. Додаткові карти 2048×2048 на машинах Mint завантажуються окремо. Для обраної машини безпосередньо під час відображення її кузова гра запитує повну роздільність.

У командлеті Unreal запустіть `Tools/scenery/surfaces.py` із `RIVWAY_TASK=VehicleTiles Cabin CabinGlass`, потім `Tools/finish_materials.py` із `RIVWAY_TASK=Enamel`. Після перевірки обох наборів у запакованій грі виконайте `python -I Tools/check_vehicle_surfaces.py Trim4060 TrimDonors --before Wheels4060` з відповідними назвами запусків `Tools/bench_graphics.py`. Першому запуску потрібні сцени `WheelAudit+Cars+Cabins+FleetChase`, другому — `WheelAudit+Cars` із `--option RivWayDonors`. Переглядач використовує початкові кадри 1920×1080. Якщо попередніх знімків немає, пропустіть `--before Wheels4060` для перевірки матеріалів без побудови сторінки.

### Вирізання коліс та вікон

Після перевірки вихідних GLB запустіть Blender для кожного з кроків нижче. Повторний експорт перезаписує тимчасові файли, тому вимірювання кріплень має відбуватися після нього.

```powershell
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/cut_fleet.py
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/cut_fleet.py -- --check
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/measure_donors.py -- verify
blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/donor_preview.py
```

Вирізи на кожній осі враховують вихідні розміри шин та положення контактної плями. На межах трикутників інтерполюються UV. Замість статичних шин створюються підкрилки. Контури вікон і дверей визначені в `Tools/autoshop/donor_stations.py`, ширина кабін та побудова скла й ущільнювачів — у `Tools/autoshop/donor_glass.py`. Після редагування кузова звірте `Saved/Scenery/DonorPanels.inl` із `Source/RivWay/DonorPanels.inl` і перенесіть оновлені виміри для слідів пошкоджень. Режим `verify` виявить зміни в цих вимірах.

У фоновому Unreal Editor відкрийте поточний RivWay.uproject із `-run=pythonscript`, абсолютним шляхом до `Tools/import_donors.py` у `-script=`, `-unattended -nullrhi -NoShaderCompile` і `-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0`. Перший запуск без змінної `RIVWAY_DONORS` збирає всі кузови та LOD, другий із `Previews` імпортує 20 портретів, третій із `Verify` перевіряє записані ресурси. Для тестування збірки використовуйте `-RivWayGallery=WheelAudit -RivWayGalleryHold=30 -RivWayWheelPair -RenderOffscreen -unattended -ResX=1920 -ResY=1080 -ForceRes`. Скрипт `Tools/check_wheel_audit.py` перевіряє журнал і пари знімків.

Окрім основного кольору, використано вбудовані карти нормалей і канали ORM для затінення, шорсткості та металевості. Зелений канал нормалі інвертується під час імпорту в Unreal. Команда Blender `Tools/cut_fleet.py -- --textures` відновлює файли текстур із перевірених GLB. Режим імпорту `RIVWAY_DONORS=Finish` оновлює параметри матеріалів, карти нормалей і ORM, зберігаючи геометрію.

### Підгонка кузовів RivWay

`Tools/fit_donors.py` суміщає центри коліс із осями шасі, масштабує ширину й висоту та порівнює перерізи вихідної сітки з поверхнями кузова і скла RivWay. У `offset_mm` є 49 рядків від корми до носа. Кожен рядок містить 25 значень через 5° від 0° до 120°, починаючи з вертикалі вгору від точки на висоті 32% висоти авто. Виміри з обох боків усереднюються. Скрипт відкидає зону коліс, обмежує відхилення та згладжує результат.

`Tools/autoshop/resurface.py` інтерполює зміщення кубічними B-сплайнами для всіх LOD кузова. У ділянках арок і салону вплив зменшується. Колеса, текстури й інтер’єр вихідного GLB не переносяться.

## Джерела

| Ключ | Сторінка моделі | Файл | Автор | Ліцензія |
|---|---|---|---|---|
| `Challenger` | [Matte Black Coupe](https://mint.gg/free-3d-models/matte-black-coupe) | [Challenger.glb](https://mint.gg/free-3d-models/download/matte-black-coupe.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `Charger` | [Drift Sedan](https://mint.gg/free-3d-models/drift-sedan) | [Charger.glb](https://mint.gg/free-3d-models/download/drift-sedan.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `Chiron` | [Purple Sports Car](https://mint.gg/free-3d-models/purple-sports-car) | [Chiron.glb](https://mint.gg/free-3d-models/download/purple-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `Clio` | [Cream Hatchback Car](https://mint.gg/free-3d-models/cream-hatchback-car) | [Clio.glb](https://mint.gg/free-3d-models/download/cream-hatchback-car.glb) | Mint | [CC0 1.0][cc0] |
| `Corolla` | [Blue Sedan Car](https://mint.gg/free-3d-models/blue-sedan-car) | [Corolla.glb](https://mint.gg/free-3d-models/download/blue-sedan-car.glb) | Mint | [CC0 1.0][cc0] |
| `CRV` | [Compact SUV](https://mint.gg/free-3d-models/compact-suv) | [CRV.glb](https://mint.gg/free-3d-models/download/compact-suv.glb) | Mint | [CC0 1.0][cc0] |
| `Divo` | [Orange Sports Car](https://mint.gg/free-3d-models/orange-sports-car) | [Divo.glb](https://mint.gg/free-3d-models/download/orange-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `E450` | [Red Sedan Car](https://mint.gg/free-3d-models/red-sedan-car) | [E450.glb](https://mint.gg/free-3d-models/download/red-sedan-car.glb) | Mint | [CC0 1.0][cc0] |
| `F8` | [Red Sports Car](https://mint.gg/free-3d-models/red-sports-car) | [F8.glb](https://mint.gg/free-3d-models/download/red-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `F812` | [Silver Sports Car](https://mint.gg/free-3d-models/silver-sports-car) | [F812.glb](https://mint.gg/free-3d-models/download/silver-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `Golf` | [Blue Hatchback Car](https://mint.gg/free-3d-models/blue-hatchback-car) | [Golf.glb](https://mint.gg/free-3d-models/download/blue-hatchback-car.glb) | Mint | [CC0 1.0][cc0] |
| `GT3` | [Blue Sports Car](https://mint.gg/free-3d-models/blue-sports-car) | [GT3.glb](https://mint.gg/free-3d-models/download/blue-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `Huayra` | [Green Sports Car](https://mint.gg/free-3d-models/green-sports-car) | [Huayra.glb](https://mint.gg/free-3d-models/download/green-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `Leaf` | [White Electric Hatchback](https://mint.gg/free-3d-models/white-electric-hatchback) | [Leaf.glb](https://mint.gg/free-3d-models/download/white-electric-hatchback.glb) | Mint | [CC0 1.0][cc0] |
| `M4` | [White Compact Coupe](https://mint.gg/free-3d-models/white-compact-coupe) | [M4.glb](https://mint.gg/free-3d-models/download/white-compact-coupe.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `M5` | [Silver Sedan Car](https://mint.gg/free-3d-models/silver-sedan-car) | [M5.glb](https://mint.gg/free-3d-models/download/silver-sedan-car.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `M750` | [Gray Sports Car](https://mint.gg/free-3d-models/gray-sports-car) | [M750.glb](https://mint.gg/free-3d-models/download/gray-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `Maverick` | [Electric Pickup Truck](https://mint.gg/free-3d-models/electric-pickup-truck) | [Maverick.glb](https://mint.gg/free-3d-models/download/electric-pickup-truck.glb) | Mint | [CC0 1.0][cc0] |
| `Octavia` | [Station Wagon](https://mint.gg/free-3d-models/luxury-station-wagon) | [Octavia.glb](https://mint.gg/free-3d-models/download/luxury-station-wagon.glb) | Mint | [CC0 1.0][cc0] |
| `Panamera` | [Four-Door Fastback Sedan](https://mint.gg/free-3d-models/four-door-fastback-sedan) | [Panamera.glb](https://mint.gg/free-3d-models/download/four-door-fastback-sedan.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `Revuelto` | [Supercar](https://mint.gg/free-3d-models/supercar) | [Revuelto.glb](https://mint.gg/free-3d-models/download/supercar.glb) | Mint | [CC0 1.0][cc0] |
| `RS5` | [Green Sedan Car](https://mint.gg/free-3d-models/green-sedan-car) | [RS5.glb](https://mint.gg/free-3d-models/download/green-sedan-car.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `RS6` | [Gray Station Wagon](https://mint.gg/free-3d-models/gray-station-wagon) | [RS6.glb](https://mint.gg/free-3d-models/download/gray-station-wagon.glb) | Mint (Mint Modeler) | [CC0 1.0][cc0] |
| `Senna` | [Track-Only Hypercar](https://mint.gg/free-3d-models/track-only-hypercar) | [Senna.glb](https://mint.gg/free-3d-models/download/track-only-hypercar.glb) | Mint | [CC0 1.0][cc0] |
| `Soul` | [Yellow Subcompact Crossover](https://mint.gg/free-3d-models/yellow-subcompact-crossover) | [Soul.glb](https://mint.gg/free-3d-models/download/yellow-subcompact-crossover.glb) | Mint | [CC0 1.0][cc0] |
| `Stingray` | [Yellow Sports Car](https://mint.gg/free-3d-models/yellow-sports-car) | [Stingray.glb](https://mint.gg/free-3d-models/download/yellow-sports-car.glb) | Mint | [CC0 1.0][cc0] |
| `STO` | [Widebody Supercar](https://mint.gg/free-3d-models/widebody-supercar) | [STO.glb](https://mint.gg/free-3d-models/download/widebody-supercar.glb) | Mint | [CC0 1.0][cc0] |
| `Utopia` | [Electric Hypercar](https://mint.gg/free-3d-models/electric-hypercar) | [Utopia.glb](https://mint.gg/free-3d-models/download/electric-hypercar.glb) | Mint | [CC0 1.0][cc0] |
| `ZAZ` | [Two-Door Sedan](https://mint.gg/free-3d-models/two-door-sedan) | [ZAZ.glb](https://mint.gg/free-3d-models/download/two-door-sedan.glb) | Mint | [CC0 1.0][cc0] |
| `ZR1` | [Black Sports Car](https://mint.gg/free-3d-models/black-sports-car) | [ZR1.glb](https://mint.gg/free-3d-models/download/black-sports-car.glb) | Mint | [CC0 1.0][cc0] |

[cc0]: https://creativecommons.org/publicdomain/zero/1.0/
