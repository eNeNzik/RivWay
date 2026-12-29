# Майстерня автомобілів

Моделі у `Content/Models/Vehicles/Fleet` створено в Blender за розмірами шасі RivWay і візуальними орієнтирами з різних ракурсів. Ігрова геометрія приблизна. Салони мають спільні елементи керування, власні варіанти оздоблення та приладових панелей. Дані про рух і відмінності між заводськими та ігровими величинами наведено в [характеристиках](Cars.md).

## Візуальні орієнтири

Фотографії використано для порівняння форм. Рік у назві галереї іноді відповідає ринковому модельному року. Усі поверхні кузова, диски, прилади, оптика й інші деталі будуються з власної геометрії.

| Галерея | Що відрізняє модель у грі |
|---|---|
| [Porsche Cayman 981](https://www.caricos.com/cars/p/porsche/2014_porsche_cayman/images/25.html) | Округлі передні крила, подвійні лінзи, бічні повітрозабірники й два центральні патрубки |
| [BMW M3 GTS](https://www.caricos.com/cars/b/bmw/2011_bmw_m3_gts/) | Розділена решітка, кільця у фарах, каркас безпеки, чорне антикрило |
| [Mercedes-Benz SLS AMG Black Series](https://www.caricos.com/cars/m/mercedes-benz/2013_mercedes-benz_sls_amg_black_series/) | Довгий капот, зміщена назад кабіна, вентиляційні отвори в крилах |
| Audi R8 V10 plus [ззаду](https://www.caricos.com/cars/a/audi/2013_audi_r8_v10_plus/images/124.html) і [зсередини](https://www.caricos.com/cars/a/audi/2013_audi_r8_v10_plus/images/19.html) | Широкі накладки за дверима, парні круглі шкали, скло над двигуном і горизонтальні жалюзі |
| [Ferrari 458 Spider](https://www.ferrari.com/en-EN/auto/458-spider) | Відкритий салон, обтічники за сидіннями, три виходи вихлопу й довгі ряди світлодіодів |
| [Ferrari 599 GTO](https://noticias.coches.com/fotos-de-coches/ferrari-599-gto-2010/65614) | Рельєф капота, круглі задні ліхтарі, дві пари патрубків |
| [Lamborghini Aventador LP 700-4](https://www.caricos.com/cars/l/lamborghini/2012_lamborghini_aventador_lp700-4/images/4.html) | Кутасті боковини, Y-подібні світлові елементи, секції над моторним відсіком |
| [Porsche 918 Spyder](https://www.caricos.com/cars/p/porsche/2014_porsche_918_spyder/images/1.html) | Верхні виходи вихлопу, чотири світлові точки на фару, салатові супорти |
| [McLaren P1](https://www.caricos.com/cars/m/mclaren/2014_mclaren_p1/) | Вигнуті контури оптики, повітрозабірник над кабіною, тонкі задні світлові дуги |
| [Lamborghini Veneno](https://www.caricos.com/cars/l/lamborghini/2013_lamborghini_veneno/) | Центральний кіль, двоплощинне антикрило, канали в дифузорі, червона крайка сплітера |

## Як улаштовані моделі

- `Tools/autoshop/coach.py` читає довжину й ширину з `VehicleContact.h`, а колісну базу, колію, радіус шин, висоту й колір з `Garage.h`. Координати в метрах, X уперед, Y праворуч, Z угору. Експорт переводить їх у сантиметри Unreal.
- `shell.py`, `panels.py`, `fascia.py`, `lamps.py`, `vents.py` та `aero.py` задають зовнішні деталі. `cabin.py` створює салон, `rims.py` формує колеса, гальма й поліцейське оснащення. Для трьох цивільних кузовів передбачено власні колеса й салони.
- `occupants.py` будує костюм, шолом, цивільний одяг і рухомі частини рук водія. У гаражі салон порожній. На дорозі положення плечей залежить від сидіння й даху, зап’ястя слідують за ободом, положення ліктів обчислюється між плечем і зап’ястям.
- Кузови й колеса мають по чотири рівні деталізації. Колеса зберігають орієнтацію написів з обох боків. Керма, супорт, стрілка, світлова балка та захист бампера мають по два рівні.
- `FleetView.cpp` зчитує радіус і зміщення гальмівного диска з точки `BrakeOuter` на колесі. Супорт повертається з керованою віссю. Під час гальмування змінюється яскравість задніх вогнів. Для 918 струмені нітро виходять угору з моторного відсіку.
- У салоні довжину кожної стрілки задає відстань від осі до крайньої позначки на шкалі. Тахометр використовує оберти з панелі водія, шкала швидкості на самому приладі проградуйована в км/год. Стрілки з’являються під час їзди з видом із салону. Для трафіку окремі рухомі стрілки не створюються.
- `M_Coach` використовує колір вершини, шорсткість і металевість з UV1, світіння та затінення з UV2. Від’ємні позначки світіння вибирають плетіння карбону чи стільники решітки. Для фарби `M_Enamel` канал UV1 містить координати вздовж і поперек усього кузова. `M_Glazing` керує прозорістю вікон та лінз.

## Як відтворити й перевірити

1. Запусти Blender з `--background --factory-startup --python-exit-code 1 --python Tools/fleet.py`. З’являться FBX і JSON у `Saved/Scenery/Vehicles`. Для окремої пари додай `-- Cayman Wheel`. З `Tools/check_fleet.py` замість генератора Blender перевірить 130 рівнів геометрії, трикутники, UV, дотичні, симетрію та точки кріплення. `Tools/check_carriers.py` перевіряє зазори дисків і супортів в обох орієнтаціях на всіх LOD.
2. Запусти з тими ж параметрами `Tools/fleet_preview.py`. Десять прозорих зображень 1440×688 потраплять у `Saved/Scenery/Portraits`. Для додаткових ракурсів використовуй `-- review Spider` або `-- cabin GTS`. `-- close R8` показує колесо, оптику й моторний відсік.
3. Параметри UnrealEditor-Cmd наведено в [описі модулів](IslandKit.md). Для оновлення матеріалів запусти `Tools/scenery/surfaces.py` з `RIVWAY_TASK=Cars` та `Tools/finish_materials.py`. Далі запусти `Tools/import_fleet.py`. Для зміни однієї пари використай `Tools/scenery/import_world.py` із `RIVWAY_TASK=Vehicles Cayman Wheel`.
4. Режим `RIVWAY_TASK=Verify` для `Tools/import_fleet.py` перевіряє збережені ресурси, LOD, секції матеріалів, UV та 19 точок кріплення кожного кузова. Режим `Portraits` оновлює тільки портрети.
5. В Unreal використовуй `-RenderOffscreen -unattended` і один із наборів `-RivWayGallery=Cars`, `-RivWayGallery=Details` або `-RivWayGallery=MotorPool`. Вони знімають автомобілі в гаражі, деталі крупним планом та цивільні, службові й спортивні машини на дорогах. Набір `-RivWayGallery=Cabins` дає десять ракурсів із місця водія при 115,2 км/год і 4 250 об/хв. Кадри в `Saved/Screenshots/Gallery` не входять до Git.

## Контакт між автомобілями

Основний контур лежить на висоті бампера. Для поліцейського варіанта враховано виступ захисної дуги. `VehicleContact.h` перетинає інтервали руху за вісьмома напрямками кожного кузова, з незалежними відстанями до передньої та задньої частин. Перевірка проходить увесь відрізок переміщення за крок симуляції. Для удару на куті обертальний момент залежить від ділянки контакту. Розрахунок спільний для водія, ботів і двох мережевих гравців.

Дзеркала перевіряються окремо на кінцевій позиції. `Tools/measure_mirrors.py` вимірює корпус кожного дзеркала та перерізає трикутники всіх інших моделей на цій висоті. Дотик до дзеркала м’яко розводить машини вбік без шкоди та очок за таран. Якщо дзеркала проходять одне над одним, залишається вільний простір.

Після зміни кузова запусти `Tools/measure_fleet.py` і `Tools/measure_mirrors.py` у Blender. Перенеси `BodyContour.inl` і `MirrorContour.inl` із `Saved/Scenery` до `Source/RivWay`, повтори обидва запуски з `-- verify` і запусти тести `ContactTests`, `BoundaryTests` та `ConvoyTests`.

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
