# Майстерня автомобілів

Моделі у `Content/Models/Vehicles/Fleet` створено в Blender за розмірами шасі RivWay і візуальними орієнтирами з різних ракурсів. Ігрова геометрія приблизна. Салони мають спільні елементи керування, власні варіанти оздоблення та приладових панелей. Дані про рух і відмінності між заводськими та ігровими величинами наведено в [характеристиках](Cars.md).

Поточні [джерела, габарити моделей і порівняння кузовів](Coachwork.md) охоплюють усі двадцять основних автомобілів.

## Візуальні орієнтири до переробки кузовів

Для кожного авто звірено види спереду, ззаду й збоку. Для оцінки глибини та параметрів камери використано MoGe-2. Відстань між осями задає масштаб. Для перевірки проєкції в Blender машину рендерили на прозорому тлі у вихідній роздільності бокового фото та порівнювали з обведеним вручну силуетом. IoU — відношення площі перетину масок до площі їх об’єднання. Воно залежить від перспективи, рисунка коліс і положення камери. Оцінка не вимірює якість салону чи точність розмірів у трьох вимірах.

Середнє значення для двадцяти кузовів у контрольній серії становило 0,844. Приховані частини кузова, інтер’єри, поліцейські обвіси та оздоблення змодельовані наближено. Фотографії й тимчасові сітки глибини не постачаються з грою.

| Автомобіль | Візуальні джерела | IoU бокового силуету |
|---|---|---:|
| Dodge Challenger R/T Scat Pack | [Галерея](https://www.caranddriver.com/dodge/challenger/photos) | 0,780 |
| BMW M4 Competition | [Галерея](https://www.caranddriver.com/photos/g35799640/2021-bmw-m4-competition-drive-gallery/) | 0,853 |
| Porsche 911 GT3 | [Галерея](https://www.caranddriver.com/photos/g36164993/2022-porsche-911-gt3-drive-gallery/) | 0,882 |
| Audi RS 5 Sportback Competition | [Галерея](https://www.caranddriver.com/photos/g41462662/2023-audi-rs5-competition-drive-gallery/) | 0,896 |
| Chevrolet Corvette Stingray Z51 | [Галерея](https://www.caranddriver.com/news/g28410220/2020-chevy-corvette-c8-photos-info-gallery/) | 0,884 |
| Pagani Huayra Roadster BC | [Галерея](https://www.caranddriver.com/photos/g37963466/pagani-huayra-roadster-bc-by-the-numbers-gallery/) · [Додаткові ракурси](https://www.roadandtrack.com/reviews/a38293477/pagani-huayra-roadster-bc-review/) | 0,818 |
| Ferrari F8 Tributo | [Галерея](https://www.caranddriver.com/photos/g32703148/2020-ferrari-f8-tributo-us-drive-gallery/) | 0,833 |
| McLaren 750S | [Галерея](https://www.caranddriver.com/photos/g45822751/2024-mclaren-750s-drive-gallery/) | 0,851 |
| Bugatti Chiron Super Sport | [Галерея](https://www.caranddriver.com/photos/g37789314/2021-bugatti-chiron-super-sport-drive-gallery/) · [Додаткові ракурси](https://www.caranddriver.com/photos/g39452791/2022-bugatti-chiron-super-sport-by-the-numbers-gallery/) | 0,862 |
| Lamborghini Revuelto | [Галерея](https://www.caranddriver.com/photos/g43380041/2024-lamborghini-revuelto-revealed-gallery/) | 0,832 |
| Dodge Charger Scat Pack | [Галерея](https://www.caranddriver.com/dodge/charger-2023/photos) | 0,853 |
| BMW M5 Competition | [Галерея](https://www.caranddriver.com/bmw/m5-2023/photos) | 0,813 |
| Porsche Panamera Turbo S | [Галерея](https://www.caranddriver.com/photos/g34103104/2021-porsche-panamera-turbo-s-drive-gallery/) | 0,831 |
| Audi RS 6 Avant | [Галерея](https://www.caranddriver.com/audi/rs6-avant-2021/photos) | 0,864 |
| Chevrolet Corvette ZR1 | [Галерея](https://www.roadandtrack.com/new-cars/future-cars/a13517850/2019-chevrolet-corvette-zr1-release-date-specs-photos/) | 0,854 |
| Pagani Utopia | [Галерея](https://www.caranddriver.com/photos/g63305481/2024-pagani-utopia-drive-gallery/) · [Додаткові ракурси](https://www.roadandtrack.com/photos/g63229970/2024-pagani-utopia-original-photos-by-road-and-track/) | 0,830 |
| Ferrari 812 Competizione | [Галерея](https://www.caranddriver.com/photos/g38189323/2022-ferrari-812-competizione-drive-gallery/) · [Додаткові ракурси](https://www.roadandtrack.com/reviews/a38201038/ferrari-812-competizione-first-drive/) | 0,833 |
| McLaren Senna | [Галерея](https://www.caranddriver.com/reviews/a25293693/2019-mclaren-senna-supercar-drive/) | 0,840 |
| Bugatti Divo | [Галерея](https://www.caranddriver.com/bugatti/divo) · [Додаткові ракурси](https://www.roadandtrack.com/car-shows/monterey-car-week/a22803030/bugatti-divo-debut-photos-specs-price/) | 0,895 |
| Lamborghini Huracán STO | [Галерея](https://www.caranddriver.com/photos/g38580008/2021-lamborghini-huracan-sto-by-the-numbers-gallery/) | 0,778 |

### Цивільні авто

| Машина | Ракурси | IoU |
|---|---|---:|
| Ford Maverick XLT Hybrid | [Галерея](https://www.caranddriver.com/photos/g39529032/2022-ford-maverick-hybrid-by-the-numbers-gallery/) | 0,840 |
| Renault Clio V | [Спереду](https://www.autotrack.nl/auto/renault/clio/review-bf-2019) · [Ззаду](https://www.largus.fr/geneve/nouvelle-renault-clio-5-2019-apres-linterieur-voici-lexterieur-9603390.html) · [Збоку](https://www.largus.fr/geneve/nouvelle-renault-clio-5-2019-apres-linterieur-voici-lexterieur-9603390-11585374-photos.html) | 0,903 |
| Mercedes-Benz E 450 4MATIC | [Галерея](https://www.caranddriver.com/photos/g33585249/2021-mercedes-benz-e450-4matic-europe-drive-gallery/) | 0,868 |
| Škoda Octavia Combi | [Спереду](https://autonotizen.de/fahrberichte/skoda-octavia-combi-tdi-first-edition-test-fahrt-2020) · [Ззаду](https://www.skoda-storyboard.com/en/octavia_combi_015/) · [Збоку](https://www.skoda-storyboard.com/en/125-let-skode/125-years-of-skoda-iconic-cars/) | 0,899 |
| Toyota Corolla XLE | [Галерея](https://www.caranddriver.com/photos/g26521649/2020-toyota-corolla-sedan-drive-gallery/) | 0,926 |
| Honda CR-V Hybrid | [Галерея](https://www.caranddriver.com/photos/g31679539/2020-honda-cr-v-hybrid-drive-gallery/) | 0,924 |
| Nissan Leaf Plus | [Галерея](https://www.caranddriver.com/photos/g36888040/2021-nissan-leaf-plus-ev-of-the-year-contenders-gallery/) | 0,881 |
| Volkswagen Golf 1.4 TSI | [Галерея](https://www.caranddriver.com/photos/g25137832/2019-volkswagen-golf-hatchback-details-gallery/) | 0,910 |
| Kia Soul GT-Line | [Галерея](https://www.caranddriver.com/photos/g26470889/2020-kia-soul-first-drive-gallery/) | 0,875 |
| ЗАЗ 968М | [Галерея](https://glavcom.ua/techno/auto/stariy-zaporozhec-prodayut-za-cinoyu-suchasnogo-pozashlyahovika-foto-773454.html) | 0,744 |

Для десяти машин середній IoU бокових масок становить 0,877. Найбільша розбіжність у ЗАЗ. Після додаткового калібрування камери за площиною дороги з карти глибини та центрами коліс той самий ЗАЗ дає 0,859. Для зіставності в таблиці залишено початковий вимір за спільною методикою. Найбільше відрізняються звиси, просвіт під кузовом і форма задньої арки. Модель має коротшу базу, низький задній диван, ручний важіль передач, ребристе скло фар і жалюзі над двигуном. У Maverick борти з’єднано з підлогою відкритої платформи.

## Як улаштовані моделі

- `Tools/autoshop/coach.py` читає довжину й ширину з `VehicleContact.h`, а колісну базу, колію, радіус шин, висоту й колір з `Garage.h` та `CivilFleet.h`. Координати в метрах, X уперед, Y праворуч, Z угору. Експорт переводить їх у сантиметри Unreal.
- `shell.py`, `panels.py`, `fascia.py`, `lamps.py`, `vents.py` та `aero.py` задають зовнішні деталі. `cabin.py` створює салон, `rims.py` формує колеса, гальма й поліцейське оснащення. `commuter.py` відповідає за емблеми, оптику й кузовні деталі цивільних машин. Три моделі для стоянок збирає `Tools/scenery/boulevard.py` з тих самих кузовів Clio, Octavia та Corolla.
- Задню чверть вікон, ширину стійок, стики крил із ліхтарями та радіуси заокруглення бамперів підігнано до різних кузовів. Для восьми цивільних авто профіль диска поєднує оброблену лицьову поверхню з темними кишенями між спицями.
- `occupants.py` будує костюм, шолом, цивільний одяг і рухомі частини рук водія. У гаражі салон порожній. На дорозі положення плечей залежить від сидіння й даху, зап’ястя слідують за ободом, положення ліктів обчислюється між плечем і зап’ястям.
- Кузови й колеса мають по чотири рівні деталізації. Колеса зберігають орієнтацію написів з обох боків. Керма, супорт, стрілка, світлова балка та захист бампера мають по два рівні.
- `FleetView.cpp` зчитує радіус і зміщення гальмівного диска з точки `BrakeOuter` на колесі. Супорт повертається з керованою віссю. Під час гальмування змінюється яскравість задніх вогнів.
- У салоні довжину кожної стрілки задає відстань від осі до крайньої позначки на шкалі. Тахометр використовує оберти з панелі водія, шкала швидкості на самому приладі проградуйована в км/год. Стрілки з’являються під час їзди з видом із салону. Для трафіку окремі рухомі стрілки не створюються.
- `M_Coach` використовує колір вершини, шорсткість і металевість з UV1, світіння та затінення з UV2. Від’ємні позначки світіння вибирають плетіння карбону чи стільники решітки. Для фарби `M_Enamel` канал UV1 містить координати вздовж і поперек усього кузова. `M_Glazing` керує прозорістю вікон та лінз.

## Як відтворити й перевірити

1. Запусти Blender з `--background --factory-startup --python-exit-code 1 --python Tools/fleet.py`. З’являться FBX і JSON у `Saved/Scenery/Vehicles`. Для окремої пари додай `-- M4 WheelM4`. З `Tools/check_fleet.py` замість генератора Blender перевірить усі рівні геометрії, трикутники, UV, дотичні, симетрію та точки кріплення. `Tools/check_carriers.py` перевіряє зазори дисків і супортів в обох орієнтаціях на всіх LOD.
2. Запусти з тими ж параметрами `Tools/fleet_preview.py`. Двадцять прозорих зображень 1440×688 потраплять у `Saved/Scenery/Portraits`. Для додаткових ракурсів використовуй `-- review F8` або `-- cabin M5`. `-- close Chiron` показує колесо, оптику й моторний відсік. Для перевірки цивільного авто передай його ідентифікатор, наприклад `-- review ZAZ`. Зображення цивільних машин у меню не завантажуються.
3. Параметри UnrealEditor-Cmd наведено в [описі модулів](IslandKit.md). Для оновлення матеріалів запусти `Tools/scenery/surfaces.py` з `RIVWAY_TASK=Cars` та `Tools/finish_materials.py`. Далі запусти `Tools/import_fleet.py`. Для зміни однієї пари використай `Tools/scenery/import_world.py` із `RIVWAY_TASK=Vehicles M4 WheelM4`.
4. Режим `RIVWAY_TASK=Verify` для `Tools/import_fleet.py` перевіряє збережені ресурси, LOD, секції матеріалів, UV та 19 точок кріплення кожного кузова. Для всіх 266 рівнів перевіряються кількість трикутників у рушії, відповідність вихідній сітці та пороги перемикання за розміром на екрані. Режим `Portraits` оновлює тільки портрети.
5. В Unreal використовуй `-RenderOffscreen -unattended` і один із наборів `-RivWayGallery=Cars`, `-RivWayGallery=Details` або `-RivWayGallery=MotorPool`. Вони знімають автомобілі в гаражі, деталі крупним планом та цивільні, службові й спортивні машини на дорогах. Набір `-RivWayGallery=Cabins` дає ракурси із місця водія при 115,2 км/год і 4 250 об/хв. Кадри в `Saved/Screenshots/Gallery` не входять до Git.

6. Для автономної галереї підготуй усі портрети й запусти `python -I Tools/fleet_gallery.py`. Параметр `--views` приймає шлях до теки зі знімками `Cars` та `MotorPool`. Готовий файл лежить у `Saved/Tests/FleetGallery.html`.

## Контакт між автомобілями

Основний контур лежить на висоті бампера. Для поліцейського варіанта враховано виступ захисної дуги. `VehicleContact.h` перетинає інтервали руху за вісьмома напрямками кожного кузова, з незалежними відстанями до передньої та задньої частин. Перевірка проходить увесь відрізок переміщення за крок симуляції. Для удару на куті обертальний момент залежить від ділянки контакту. Розрахунок спільний для водія, ботів і двох мережевих гравців.

Дзеркала перевіряються окремо на кінцевій позиції. `Tools/measure_mirrors.py` вимірює корпус кожного дзеркала та перерізає трикутники всіх інших моделей на цій висоті. Дотик до дзеркала м’яко розводить машини вбік без шкоди та очок за таран. Якщо дзеркала проходять одне над одним, залишається вільний простір.

Після зміни кузова запусти `Tools/measure_fleet.py` і `Tools/measure_mirrors.py` у Blender. Перенеси `BodyContour.inl` і `MirrorContour.inl` із `Saved/Scenery` до `Source/RivWay`, повтори обидва запуски з `-- verify` і запусти тести `ContactTests`, `BoundaryTests` та `ConvoyTests`.

`Tools/check_fleet.py` на кожному рівні деталізації обертає навколо осі шини контрольний об’єм із запасом 4 мм по радіусу і 5 мм із кожного боку. Для 30 кузовів це 480 перевірок перетину з елементами салону. Додаткові промені ззаду виявляють краї обшивки багажника, що виступають крізь кузов. `Tools/measure_fleet.py` перед записом перевіряє довжину на трьох висотах із захисною дугою та без неї.

## Рослинність острова

Для розгалуження, будови хвої, форми крони та кори моделей використовувалися ботанічні описи й ракурси з довідника NC State Extension. Хвойні охоплюють [ялину](https://plants.ces.ncsu.edu/plants/picea-abies/), [дуґласію](https://plants.ces.ncsu.edu/plants/pseudotsuga-menziesii/), [секвою](https://plants.ces.ncsu.edu/plants/sequoia-sempervirens/) і [модрину](https://plants.ces.ncsu.edu/plants/larix-decidua/). Для листяних орієнтирами були [цукровий клен](https://plants.ces.ncsu.edu/plants/acer-saccharum/), [білий дуб](https://plants.ces.ncsu.edu/plants/quercus-alba/), [береза](https://plants.ces.ncsu.edu/plants/betula-pendula/) та [верба](https://plants.ces.ncsu.edu/plants/salix-babylonica/). Геометрія, фактури й атласи створюються у проєкті з вихідних скриптів.

Ширину розеток та висоту травостою звірено з картками [юкки](https://plants.ces.ncsu.edu/plants/yucca-filamentosa/), [таволги японської](https://plants.ces.ncsu.edu/plants/spiraea-japonica/), [конюшини](https://plants.ces.ncsu.edu/plants/trifolium-repens/), [вівса](https://plants.ces.ncsu.edu/plants/avena-sativa/), [соняшника](https://plants.ces.ncsu.edu/plants/helianthus-annuus/) й [маку польового](https://plants.ces.ncsu.edu/plants/papaver-rhoeas/). Один трав’яний префаб часто містить цілу групу рослин. Ширина його ділянки залежить також від відстані між стеблами.

## Породи та вивітрювання

Для форми окремих уступів і характеру тріщин слугували орієнтирами фотографії та пояснення Служби національних парків США. Базальтові стовпи побудовано за прикладами [стовпчастої окремості](https://www.nps.gov/subjects/volcanoes/columnar-jointing.htm). Заокруглення брил і розміщення тріщин звірено з [гранітними утвореннями Джошуа-Трі](https://www.nps.gov/jotr/learn/nature/geologicformations.htm). У сухій долині напрямок шарів і відтінки породи спираються на описи [пісковику навахо](https://www.nps.gov/zion/learn/nature/navajo.htm) та [його забарвлення](https://www.nps.gov/zion/learn/nature/navajo-colors.htm). Геометрію і процедурні шари створюють скрипти RivWay. Для фактури поверх породи нанесено карти фотограмметрії.

## Дорожні огорожі

Розташування стійок, загнуті краї профілю, накладки, шайби та форма буфера спираються на схеми та знімки з [посібника FHWA з огляду W-подібних огорож](https://highways.dot.gov/safety/rwd/provide-safe-recovery/safetyedge/w-beam-guardrail-repair-guide-highway-and-street-0) і [креслення з’єднання секцій](https://highways.dot.gov/federal-lands/std-drawings/Std617-32.pdf). Розміри ігрових модулів узгоджено з поперечним профілем дороги RivWay. Власна геометрія метизів і покриттів міститься в `steelwork.py`, `roadframes.py` і `craft_maps.py`.

## Мости

Поперечні зв’язки, пластини, пояси балок і ребра жорсткості змодельовані за [ілюстраціями сталевих мостів FHWA](https://www.fhwa.dot.gov/bridge/Lrfd/fhwanhi04041_steel.pdf). Вигляд шаруватої опорної частини уточнено за [фото й схемами опор](https://highways.dot.gov/media/361#page=14). Кожна опора має дві незалежні вертикальні стійки. Розмір секцій підібрано під місцевий рельєф RivWay.

Захисні кожухи вант, демпфери й сталеві стакани спираються на [фотографії вузлів мосту у звіті FHWA](https://highways.dot.gov/media/49311#page=122) та [огляд вант Penobscot Narrows](https://www.fhwa.dot.gov/publications/research/infrastructure/structures/bridge/14067/003.cfm). Для верхньої розв’язки орієнтирами були [фотографії монтажу сталевої арки й підвісок](https://www.fhwa.dot.gov/bridge/pubs/nhi15044.pdf#page=344). Проліт і нахили RivWay розраховані за координатами доріг.

## Тунелі

Приклади розташування обладнання, сервісних шаф і кабельних трас є в [посібнику FHWA для огляду тунелів](https://www.fhwa.dot.gov/bridge/inspection/tunnel/tomie/hif15005.pdf#page=99). Для масштабу світильників, стін і в’їзних сигналів використано [матеріали WSDOT про тунель SR 99](https://apps.wsdot.wa.gov/construction-planning/search-projects/sr-99-tunnel). Скрипт `bores.py` створює деталі у двох типорозмірах поперечного профілю.

## Морське узбережжя

Форма мисів, стовпів, склепіння і надводних уступів спирається на огляд [берегових утворень Кенай-Фіордс](https://www.nps.gov/articles/unique-features-of-the-kenai-fjords-coast.htm) та [матеріал про морські печери](https://www.nps.gov/subjects/caves/sea-or-littoral-caves.htm). Колір мокрих уступів і відмітки припливу звірено з [прибережною зоною парку Олімпік](https://www.nps.gov/olym/learn/nature/tidal-life.htm).

Геометрія оптики й ліхтарної кімнати маяків натхненна [Old Point Loma](https://www.nps.gov/places/old-point-loma-lighthouse-watch-room-and-lantern-room.htm) і [панорамами Cape Hatteras](https://home.nps.gov/articles/000/hatteras-panos-exterior.htm). Конструкція причалів, захисні накладки, характер деревини й наростів біля води звірені з [оглядом гавані Монтерея](https://media.fisheries.noaa.gov/dam-migration/uscgmonterey_2017iha_sea.pdf).

Орієнтирами для кабіни й такелажу вітрильника стали [фото Oceanis 37](https://www.beneteau.com/en-us/oceanis-2005-2014/oceanis-37). Палубу траулера звірено зі [знімками дослідницьких суден](https://www.fisheries.noaa.gov/feature-story/ships-we-have-known) та [фото кормового підйомника Gloria Michelle](https://media.fisheries.noaa.gov/2021-06/NEFSC_2021LOA_APP_OPR1.pdf#page=187). Для трюмів контейнеровоза використано [габарити вантажних контейнерів](https://www.maersk.com/~/media_sc9/maersk/local-information/files/europe/italy/export/equipment-flyer.pdf#page=2).

## Вітрини й фасади

Форми заглиблених входів, рам, нижніх захисних панелей і фрамуг звірено з [оглядом вітрин Служби національних парків США](https://www.nps.gov/orgs/1739/upload/its-13-missing-altered-storefronts.pdf#page=1). Пропорції вивісок і тентів над кафе й крамницями можна порівняти з [фото у виданні про збереження торгових фасадів](https://www.nps.gov/orgs/1739/upload/preservation-brief-11-storefronts.pdf#page=3). Кімнати, меблі й обладнання станцій змодельовані для гри.

## Фотограмметрія

Окремий [перелік карт матеріалів](Materials.md) містить назви, авторів і посилання на фотограмметричні знімання поверхонь. Рельєф і геометрія скель створюються засобами RivWay.

## Простір під естакадами

Орієнтирами для ігрових майданчиків, проходів, озеленення та металевої скульптури стали [фото Underpass Park](https://www.waterfrontoronto.ca/our-projects/underpass-park), [матеріали авторів проєкту](https://www.planpart.ca/underpass-park) й [огляд The Bentway](https://www.waterfrontoronto.ca/our-projects/bentway-project-under-gardiner). Схема перехресть, кольори й форми об’єктів розроблені під геометрію центральної розв’язки RivWay.
