# Карти матеріалів RivWay

## Небо

Для світла й фону використано дві HDR-панорами з [ліцензією CC0](https://polyhaven.com/license).

| Карта | Джерело | Автори |
| --- | --- | --- |
| `Env_Clear` | [Kloofendal 48d Partly Cloudy (Pure Sky)](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky) | Greg Zaal, обробка неба Jarod Guest |
| `Env_Cloud` | [Kloofendal Overcast (Pure Sky)](https://polyhaven.com/a/kloofendal_overcast_puresky) | Greg Zaal |

Підготовлені кубічні карти BC6H входять до проєкту. Для звичайної збірки доступ до мережі не потрібен. Для повторного імпорту запусти `python -I Tools/scenery/sky_light.py --download` й виконай `Tools/scenery/sky_light.py` у командлеті Unreal. Скрипт перевіряє SHA-256 вихідних панорам і зменшує яскравість статичного сонячного диска. Для локальної перевірки без імпорту використай `RIVWAY_TASK=Verify`.

## Поверхні

Зразки поверхонь походять із [бібліотеки Poly Haven за ліцензією CC0](https://polyhaven.com/license). У таблиці наведено розмір ділянки з оригінального знімання у метрах. Під час проєкції великих пластів і окремих включень масштаб змінюється незалежно від розміру моделі.

| Назва в грі | Знімання | Автори | Роздільність | Ширина, м |
| --- | --- | --- | ---: | ---: |
| `Clifftop` | [Aerial Rocks 04](https://polyhaven.com/a/aerial_rocks_04) | Rob Tuytel | 4K | 80 |
| `BrokenRock` | [Rocky Terrain 03](https://polyhaven.com/a/rocky_terrain_03) | Amal Kumar | 2K | 90 |
| `Marble` | [Marble Cliff 05](https://polyhaven.com/a/marble_cliff_05) | Amal Kumar | 2K | 20,002 |
| `Hillside` | [Aerial Grass Rock](https://polyhaven.com/a/aerial_grass_rock) | Rob Tuytel | 2K | 15 |
| `WildGrass` | [Leafy Grass](https://polyhaven.com/a/leafy_grass) | Charlotte Baglioni | 2K | 2 |
| `ForestFloor` | [Forrest Ground 01](https://polyhaven.com/a/forrest_ground_01) | Rob Tuytel | 2K | 2 |
| `DryBed` | [Dry Ground Rocks](https://polyhaven.com/a/dry_ground_rocks) | Rob Tuytel | 2K | 4 |
| `Ochre` | [Cliff Side](https://polyhaven.com/a/cliff_side) | James Ray Cock, Jenelle van Heerden, Dario Barresi | 2K | 1,83 |
| `DarkRock` | [Rock Face 04](https://polyhaven.com/a/rock_face_04) | Dimitrios Savva | 2K | 2 |
| `Lichen` | [Lichen Rock](https://polyhaven.com/a/lichen_rock) | Rico Cilliers | 2K | 2 |
| `Conifer` | [Pine Bark](https://polyhaven.com/a/pine_bark) | Dimitrios Savva | 2K | 2 |
| `Platanus` | [Bark Platanus](https://polyhaven.com/a/bark_platanus) | Dimitrios Savva | 2K | 1,5 |
| `Sequoia` | [Metasequoia Bark](https://polyhaven.com/a/metasequoia_bark) | Charlotte Baglioni | 2K | 1,94 |
| `Palm` | [Palm Bark](https://polyhaven.com/a/palm_bark) | Charlotte Baglioni | 2K | 1,86 |
| `Racing` | [Asphalt Track](https://polyhaven.com/a/asphalt_track) | Dimitrios Savva | 2K | 2 |
| `Asphalt` | [Asphalt 04](https://polyhaven.com/a/asphalt_04) | Jenelle van Heerden, Sergej Majboroda | 2K | 4,04 |
| `Apron` | [Brushed Concrete 04](https://polyhaven.com/a/brushed_concrete_04) | Amal Kumar | 2K | 2,001 |
| `Pavers` | [Concrete Pavement 02](https://polyhaven.com/a/concrete_pavement_02) | Charlotte Baglioni | 2K | 1,8 |
| `Firebrick` | [Factory Brick](https://polyhaven.com/a/factory_brick) | Rob Tuytel | 2K | 1,5 |
| `Plaster` | [White Stucco](https://polyhaven.com/a/white_stucco) | Amal Kumar | 2K | 1,998 |
| `CedarBoards` | [Japanese Cedar Planks](https://polyhaven.com/a/japanese_cedar_planks) | Charlotte Baglioni, Rico Cilliers | 2K | 1,13 |
| `Precast` | [Concrete Slab Wall 02](https://polyhaven.com/a/concrete_slab_wall_02) | Amal Kumar | 2K | 2,102 |
| `Shutter` | [Painted Metal Shutter](https://polyhaven.com/a/painted_metal_shutter) | Dario Barresi, Rico Cilliers, Charlotte Baglioni | 2K | 2 |
| `RoofSlate` | [Roof Slates 02](https://polyhaven.com/a/roof_slates_02) | Rob Tuytel | 2K | 3 |
| `Terracotta` | [Clay Roof Tiles 03](https://polyhaven.com/a/clay_roof_tiles_03) | Amal Kumar | 2K | 2,6 |
| `Hangar` | [Hangar Concrete Floor](https://polyhaven.com/a/hangar_concrete_floor) | Dimitrios Savva | 2K | 2 |

## Матеріали ландшафту

`Tools/scenery/uplands.py` проєктує текстури одразу на три площини. Для пласких ділянок і поверхонь зрізу використовуються окремі проєкції. Межі, ухил і напрямок шарів спільні для кольору, нормалі, шорсткості й затінення дрібних заглиблень.

- `M_Land` поєднує поверхні відповідно до клімату, висоти, стоку, опуклості й ухилу. На вершині сніг залишається в заглибленнях, а з крутого схилу виступає порода.
- `M_BankSoil` покриває укоси, насипи і ділянки біля порталів. Круті зрізи відкривають каміння, а на пологих ділянках тримається трава. Шар матеріалу не зміщує точки контакту з дорогою.
- `M_Crag` враховує тип мінералу, лишайник, висоту над морем і відстань від води. Нахил породи та її колір закладені в геометрії. Дрібні включення мають спільний фізичний масштаб у різних префабах.

## Дерева та дорожнє покриття

- `M_Bark` огортає стовбур уздовж осі гілки. У шві збігаються кінці повного оберту. Кора хвойних, платана, секвої та пальми дає чотири поверхні. У берези окремий шар світлої кори. Дерева одного виду мають різні зміщення текстури.
- `M_Road` змішує старий асфальт із дрібним асфальтом автомагістралей. `lanes.py` додає заплатки, полірування в коліях і вологу. Під навісами станцій і на майданчиках перед боксами лежить шорсткий бетон зі швами й локальними плямами біля місць зупинки. Основа та фарба використовують спільну сітку дороги.
- `M_Pavers` поєднує фактуру плитки зі швами тротуару. Усі три матеріали можна зібрати після імпорту сканів із `RIVWAY_TASK=Trunks Asphalt Hardscape`. Щоб оновити силуети й листя, скористайся [інструкцією для дерев](IslandKit.md).

## Фасади й вікна

- `M_Cladding` використовує вісім наборів поверхонь для цегли, штукатурки, дерева, бетону, ролет, сланцю, черепиці та листової сталі. Матеріал вибирається для кожної грані за альфа-каналом кольору вершини. Висота швів кладки прив’язана до локальних координат будівлі. Поворот або перенесення префаба зберігає стики.
- `M_Window` обчислює точку, в якій промінь від камери зустріне стіну, підлогу чи стелю кімнати. Другий шар на глибині 2,05 м показує меблі. У русі змінюється взаємне положення предметів і дальньої стіни. Модель враховує відблиск на склі, пил, теплі й холодні джерела світла та положення жалюзі.
- Дві карти 4096 × 4096 містять 16 кімнат, змодельованих у `rooms.py`. Прозорість меблів записана в альфа-каналі `T_Furniture`. У `T_Recess` збережена дальня частина кімнати. Це вид за склом, зайти всередину таких будинків не можна. [Порядок оновлення](IslandKit.md#фасади-й-кімнати) охоплює будівлі в місті, гараж, заправку й поліцейський пункт.

## Відтворення

Для запуску, перевірок і пакування достатньо збережених ресурсів `Content/World/Surfaces`. Гра не завантажує текстури з мережі. Нижче кроки для тих, хто оновлює матеріали.

1. Маніфест `Tools/scenery/polyhaven.json` фіксує назви джерел, авторів, розміри та SHA-256 оригіналів. Запусти `python -I Tools/scenery/haven.py --download` для отримання відсутніх файлів з Poly Haven. Без параметра `--download` скрипт перевіряє тільки локальні дані. Назви матеріалів можна передати окремими аргументами.
2. Запусти `Tools/scenery/surfaces.py` як [командлет Unreal](IslandKit.md#генерація-моделей) із `RIVWAY_TASK=Scans`. Для вибіркового імпорту використовуй, наприклад, `Scans Only=Marble Only=Ochre`.
3. У наступному процесі встанови `RIVWAY_TASK=VerifyScans Landscape Bank Crag`. Перевірка читає фактичну роздільність і стиснення з ресурсів Unreal. Канал Base містить колір sRGB, N містить нормалі DirectX, ORM містить лінійні значення затінення, шорсткості та металевості.
4. Запусти режими `-RivWayGallery=Nature`, `Boulders`, `Cuttings`, `Contact`, `Sites` і `Harbour`. Перевір журнал на помилки компіляції шейдерів. Командлет імпорту можна запускати без GPU, для галереї потрібна звичайна відеокарта.
