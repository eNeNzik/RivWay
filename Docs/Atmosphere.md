# Погода, освітлення й частинки

## Як увімкнути дощ або ніч

У **Налаштуваннях** вибери **Графіка** й натисни **Enter**. Два нижні рядки працюють незалежно. Наприклад, можна зафіксувати захід сонця і залишити автоматичну зміну погоди.

| Час доби | Погода |
| --- | --- |
| Автоматично, ранок, день, захід сонця, ніч | Автоматично, ясно, вітер, дощ, мряка, гроза, піщана буря |

В автоматичному режимі доба триває 24 хвилини їзди. Світла частина довша за ніч. Гараж і пауза в одиночному заїзді зупиняють годинник. Новий запуск починається після обіду. Вибір режимів зберігається на цьому ПК. Кожен гравець у лобі обирає власну погоду. Час доби й погода змінюють освітлення, частинки та звуки довкілля. Вибір погоди не змінює зчеплення шин.

Спочатку набігають хмари, потім посилюється вітер і починається дощ. Заглибини на дорозі заповнюються поступово. Після зливи мокрий асфальт та калюжі ще деякий час відбивають світло. Відбиття використовують видиму на екрані геометрію й колір неба. За межами екрана окремі дерева й автомобілі у калюжах не відтворюються.

Мряка залишає на склі й фарбі дрібні краплі. Під час грози спалах на мить освітлює хмари та дорогу. Грім долинає із затримкою, яка залежить від відстані до блискавки. У тунелі нові краплі на авто не потрапляють, а вода, що залишилася на кузові, поступово стікає.

У пустелі дощу немає навіть у режимі **Гроза**. Вітер несе пісок низько над полотном. Під час піщаної бурі пориви підіймають вищі хмари пилу й скорочують видимість. На полях здіймаються полова й пилок, увечері видно світляків. У горах вітер піднімає пелюстки та листя. Фари вмикаються у сутінках, під час дощу й у тунелях. Дорожні ліхтарі освітлюють найближчі ділянки після заходу сонця.

## Світло й тіні

Небо і розсіяне освітлення використовують дві [панорами](Materials.md#небо). Хмарність визначає їхню частку. Пряме світло сонця та місяця, хмари, зорі й атмосферна імла змінюються протягом доби. У хмарну погоду тіні стають м’якшими. На листі й траві кількість світла, що проходить крізь пластину, залежить від її товщини. Жилки й основи пагонів пропускають менше світла.

`CanopyShade.h` обчислює затінення ґрунту, схилів і трави за розташуванням і шириною крон. Фоновий потік оновлює ділянку 384 × 384 м на фіксованій світовій сітці. Плавний спад від 103 до 162 м приховує край ділянки. На відеокарту передається одна одноканальна текстура 512 × 512.

Пучки ближнього світла виходять з точок `HeadL` і `HeadR` обраної машини. Вони підсвічують туман, бризки й піщинки. Найближчі машини трафіку ділять до чотирьох коротших світлових пучків. Під час огляду збоку світлоповертання розмітки слабшає.

На високій якості води вікно 1920 × 1080 використовує окрему камеру відбиття 1024 × 640. При 2560 × 1440 з оптимізацією розмір становить 1280 × 800. Камера захоплює видиме озеро, річку або море. Спокійне озеро краще зберігає силует берега. На хвилях відбиття згладжуються за рівнем збурення.

## Під час заїзду

Сліди на асфальті залишаються після різкого гальмування та під час ковзання. На сипкому покритті задні шини продавлюють колію. Пісок дає світлий шлейф, від землі відлітають темні крупинки й суха трава, від щебеню — дрібні камінці. Коли лише два колеса на узбіччі, пил іде з відповідного боку. На швидкості з чистого полотна підіймається слабка завіса.

Для кожного колеса гра визначає покриття і глибину води. Коли лише одна шина проїжджає через калюжу, сплеск видно й чути з цього боку. Там, де стоїть вода, від дощових крапель розходяться кола. На вологому асфальті залишаються низькі бризки, а на гравії вода швидко вбирається.

На порогах, арках, кормі й дисках осідає бруд. Покриття залежить від проїханих метрів, частки піску, швидкості та заносу. Перетин робочого проїзду ремонтної станції змиває нашарування. Тест охоплює обидва напрямки й проїзд за один крок симуляції. Косметичний стан діє протягом виїзду, у гаражі автомобіль чистий. Сусідні машини та другий гравець мають свої сліди й шлейфи. Клієнт відтворює їх за видимим рухом без додаткових мережевих пакетів.

На високій та ультра якості листя, крилатки, хвоя, пелюстки, полова й пух злітають із розташованих поблизу дерев, кущів та трав. У власному профілі це залежить від рівня деталізації світу. Рух враховує напрям вітру та повітряний потік від проїзду машин. Перекотиполе котиться на відкритих ділянках пустелі. Нечасті зграї мають від одного до чотирьох птахів. Ці об’єкти не змінюють керування та не завдають пошкоджень.

Вода має темне дно, світлішу берегову смугу та рухомі відбиття берега. Низький шар хмар зміщується окремо від верхнього. На полотні контраст блиску залежить від вологості, стану асфальту й розмітки. Пилові узбіччя, трава й бетон залишаються матовими.

### Що видно в точці удару

Матеріал визначає та поверхня, до якої торкнувся кузов. Наприклад, якщо перед дерев’яною огорожею поставили бетонну плиту, від удару відколюється бетон. Сила удару, напрямок ковзання і вологість впливають на шлейф та звук. Ці ефекти не змінюють розрахунок зіткнення.

| Поверхня | Ефект |
| --- | --- |
| Сталевий відбійник | Під час сильного контакту відскакують іскри. Ковзання залишає подряпину й супроводжується скреготом. |
| Інший автомобіль | Розлітаються уламки скла й фарби обох кузовів. |
| Камінь або бетон | З’являються світлі уламки та хмара мінерального пилу. |
| Деревина | Від дошки відлітають довгі тріски й дрібний пил. |
| Ґрунт зі щебенем | Від насипу відскакують камінці та грудки землі. |
| Заросле узбіччя | Вітер підхоплює стебла й листя. |
| Пісок | Легкі зерна затримуються в повітрі й зміщуються за вітром. |
| Пластиковий дорожній буфер | Відлітають вигнуті смужки пластику. |

Під дощем з мокрих поверхонь зриваються краплі. Кількість іскор та сухого пилу зменшується. У пустелі ті самі ефекти залежать від сухого покриття.

## Відтворення

- `WeatherCycle.h` задає годинник, фронти й час висихання. `RainCover.h` використовує координати навісів, верхніх доріг і тунелів. `WeatherScene.cpp` оновлює освітлення, а `Skyfall.h` формує краплі та сухі частинки у світових координатах. Код шейдерів неба, калюж і частинок розташований у `Tools/scenery/weather_material.py`.
- `ImpactSurface.h` знаходить точку удару за контурами кузовів та дорожніх об’єктів. `ImpactPlume.h` визначає склад викиду для кожного матеріалу. `TyreEffects.cpp` зберігає уламки окремо від слідів шин. `RoadAudio.cpp` передає мікшеру місце й силу контакту.

- `TyreSurface.h` визначає контакт чотирьох шин із трикутниками полотна. `TyreEffects.cpp` збирає шлейфи та уламки в одну секцію, а освітлені відбитки всіх коліс в іншу. `M_Tread` використовує нормалі BC5 та маску BC1 із затіненням, шорсткістю і щільністю відбитка. Рельєф візуальний, геометрія дороги та зчеплення не змінюються. `RoadFilm` у матеріалі кузова використовує координати конкретної деталі.
- `BreezeModel.h` задає властивості частинок, місця для перекотиполя та розміри птахів. `WindScene.cpp` використовує наявні групи інстансів. Геометрія рухомих крил і силуетів описана у `RivFlight.h`.
- Щоб оновити перекотиполе, запусти з кореня проєкту `blender --background --factory-startup --python-exit-code 1 --python Tools/scenery/rangeland.py -- Tumbleweed`. Скрипт також обчислює 128 радіусів опори для `TumbleContact.inl`.
- Для команди Unreal `-run=pythonscript` встанови `RIVWAY_ASSETS` у шлях до проєкту. Запусти `Tools/scenery/import_world.py` з `RIVWAY_TASK=Rural Tumbleweed`, а для поверхонь — `Tools/scenery/surfaces.py` з `RIVWAY_TASK=Sky Water Asphalt WindLife Squall`. Для кузова виконай `Tools/finish_materials.py` з `RIVWAY_TASK=Enamel`. Для шлейфів і уламків виконай `Tools/tyre_material.py`. Для протектора спочатку запусти `python -I Tools/scenery/tread.py`, потім той самий файл через командлет Unreal. Для перевірки готових ресурсів встанови `RIVWAY_TASK=Verify`.

## Перевірка світла у збірці Windows

У PowerShell з кореня проєкту задай різні префікси для двох збірок, наприклад `DecBefore` і `DecAfter`. Залиш однакові роздільність, налаштування, маршрути та тривалість. Під час вимірювань закрий інші програми, які суттєво завантажують GPU.

```powershell
$prefix = 'DecAfter'
$package = @('--package','../RivWay-Win64/Windows/RivWay.exe','--project','../RivWay-Win64/Windows/RivWay','--percent','0','--optimize','1')
$build = $package + @('--detail','3','--size','1920x1080')
$fixed = @('--option','benchmark','--option','fps=60')
$road = @('--reel','Traverse@33x2','--frames','244','--option','RivWayLightAudit')
python -I Tools/bench_graphics.py "${prefix}Light" @build @fixed --reel Climate+Strikes+Weather --frames 144 --option RivWayLightAudit
python -I Tools/bench_graphics.py "${prefix}Air" @build @fixed --reel Wildlife+Tracks+WheelPass --frames 192
python -I Tools/bench_graphics.py "${prefix}Tread" @build @fixed @road
python -I Tools/bench_graphics.py "${prefix}Ink" @build @fixed --reel RouteSigns --frames 120 --option RivWayMarkerAudit --option RivWayRasterAudit --option RivWayBurst=1 --option RivWayLightAudit
python -I Tools/bench_graphics.py "${prefix}Run" @build --reel RoadViews+Rolling+Traverse --frames 210 --option RivWayTimings --option RivWayRasterAudit --option RivWayTimeOfDay=2 --option RivWayWeather=1
```

Для нової збірки перевір вимкнений та максимальний ефекти, а також фари інших авто.

```powershell
python -I Tools/bench_graphics.py LightOff @build @fixed @road --option RivWayGrade=0 --option RivWayMotion=0
python -I Tools/bench_graphics.py LightFilm @build @fixed @road --option RivWayGrade=2 --option RivWayMotion=10
python -I Tools/bench_graphics.py LightTraffic @build @fixed @road --option RivWayTimeOfDay=4 --option RivWayWeather=3
python -I Tests/CheckDriveLight.py --climate Saved/Tests/DecAfterLight.log --drive Saved/Tests/DecAfterTread.log --off Saved/Tests/LightOff.log --film Saved/Tests/LightFilm.log --traffic Saved/Tests/LightTraffic.log --race Saved/Tests/DecAfterInk.log
python -I Tools/clarity_report.py --lighting DecBefore DecAfter --optics LightOff LightFilm LightTraffic
```

Відкрий `Saved/Tests/Lighting.html` поряд із каталогами знімків. Для таблиці швидкодії скрипт бере тільки серію `Run` із фактичним часом кадрів. Решта серій використовує фіксований крок симуляції для порівняння зображення.

Перевір кожен профіль окремо. На Low додаткова камера відбиттів вимкнена. На Medium і High її ціль становить 768 × 480. Листя та полова в повітрі з’являються на High і Ultra. Дощ, пісок та пилок залишаються на всіх рівнях.

```powershell
foreach ($level in 0..3) {
    $name = "ClimateLevel$level"
    python -I Tools/bench_graphics.py $name @package @fixed --size 1920x1080 --detail $level --reel Climate+Wildlife+Weather --frames 100 --option RivWayLightAudit --option RivWayRasterAudit
    python -I Tests/CheckAtmosphere.py "Saved/Tests/$name.log"
    python -I Tests/CheckDriveLight.py --climate "Saved/Tests/$name.log" --climate-level $level
}
```

### Автомасштаб і повне коло

Для порівняння з режимом «Авто · 60 FPS» передай назву додаткової серії параметром `--scaling`. Вкладка «Автомасштаб» показує ділянки від найважчої до найлегшої за швидкодією із масштабом 100%. Відсоток під знімком розраховано за шириною основного 3D-кадру на кожному кроці цього проїзду.

```powershell
$timing = @('--option','RivWayTimings','--option','RivWayRasterAudit')
$day = @('--option','RivWayTimeOfDay=2','--option','RivWayWeather=1')
$rain = @('--option','RivWayTimeOfDay=4','--option','RivWayWeather=3')
$adaptive = @('--detail','4','--option','RivWayAA=1','--option','RivWayDistance=3','--option','RivWayShadows=3','--option','RivWayWater=2','--option','RivWayFilter=2','--option','RivWayFrames=0','--option','RivWayReflex=1','--option','RivWayScale=7')
$lap = $timing + @('--reel','RouteSigns@6x1','--frames','10407')
python -I Tools/bench_graphics.py LightAutoRun @package @adaptive @timing @day --size 1920x1080 --reel RoadViews+Rolling+Traverse --frames 210
python -I Tools/bench_graphics.py LightWetAutoRun @package @adaptive @timing @rain --size 1920x1080 --reel RoadViews+Rolling+Traverse --frames 210
python -I Tests/CheckDriveLight.py --scaling Saved/Tests/DecAfterRun.log Saved/Tests/LightAutoRun.log
python -I Tools/bench_graphics.py LightLap @build @lap @day
python -I Tools/bench_graphics.py LightLapAuto @package @adaptive @lap @day --size 1920x1080
python -I Tools/bench_graphics.py LightLapQHD @package @adaptive @lap @day --size 2560x1440
python -I Tools/bench_graphics.py LightLapWet @build @lap @rain
$groves = @('--reel','RoadViews+Rolling+Plots','--frames','136','--option','RivWayLightAudit','--option','RivWayRasterAudit','--option','RivWayNoWind')
python -I Tools/bench_graphics.py LightGroves @build @fixed @day @groves
python -I Tools/bench_graphics.py LightNoGroves @build @fixed @day @groves --option RivWayNoCanopyShade
python -I Tests/CheckDriveLight.py --canopy Saved/Tests/LightNoGroves.log Saved/Tests/LightGroves.log
$signs = @('--size','desktop','--reel','RouteSigns','--frames','120','--option','RivWayMarkerAudit','--option','RivWayRasterAudit','--option','RivWayBurst=1','--option','RivWayLightAudit')
$scaled = $adaptive -replace 'RivWayScale=7','RivWayScale=2'
python -I Tools/bench_graphics.py LightNative @package @fixed @signs --detail 3
python -I Tools/bench_graphics.py LightScaled @package @fixed @signs @scaled
python -I Tests/CheckMarkers.py Saved/Tests/LightNative.log --compare Saved/Tests/LightScaled.log
python -I Tools/clarity_report.py --lighting DecBefore DecAfter --optics LightOff LightFilm LightTraffic --scaling LightAutoRun --night LightWetAutoRun --marker-scale LightNative LightScaled --canopy LightNoGroves LightGroves --race LightLap --race LightLapAuto --race LightLapQHD --race LightLapWet
```

Для кожного `--race` звіт перевіряє порядок 6 932 кадрів, проїзд через усі 27 точок і швидкість на кожному кроці. Клацни рядок таблиці, щоб змінити заїзд на графіку. Пересувай повзунок графіка, щоб звірити час кадру, швидкість і масштаб сцени в одному місці.

## Перевірка частинок

`Tests/RunTests.cmd` містить тести фізичного розташування слідів, накопичення бруду, типів насіння та переміщення перекотиполя. Для перевірки в рушії збережи однакову кількість кадрів на кожен ракурс.

```powershell
$options = @('--detail','3','--size','1920x1080','--percent','100','--frames','162','--option','NoSteam')
python -I Tools/bench_graphics.py Weather --reel Weather+Climate+Strikes @options
python -I Tools/bench_graphics.py WetStrikes --reel Strikes @options --option RivWayWeather=3 --option RivWayWeatherTime=151
python -I Tests/CheckAtmosphere.py Saved/Tests/Weather.log Saved/Tests/WetStrikes.log --weather-views Saved/Tests/WeatherViews
$hits = @('--reel','RaceContact@0x1+RaceContact@2x1','--detail','3','--size','1920x1080','--percent','100','--frames','180','--option','NoSteam','--option','benchmark','--option','fps=60','--option','RivWayBurst=12','--option','RivWayTimeOfDay=2','--option','RivWayWeatherTime=151')
python -I Tools/bench_graphics.py RaceDry @hits --option RivWayWeather=1
python -I Tools/bench_graphics.py RaceWet @hits --option RivWayWeather=5
python -I Tests/CheckAtmosphere.py Saved/Tests/RaceDry.log Saved/Tests/RaceWet.log
$sound = @('--reel','RaceContact@3x1','--frames','480','--option','NoSteam','--option','benchmark','--option','fps=60','--option','RivWayRaceMix','--option','RivWayTimeOfDay=2','--option','RivWayWeatherTime=151')
python -I Tools/bench_graphics.py MixDry @build @sound --option RivWayWeather=1
python -I Tools/bench_graphics.py MixWet @build @sound --option RivWayWeather=5
python -I Tests/CheckAtmosphere.py Saved/Tests/MixDry.log Saved/Tests/MixWet.log
python -I Tools/bench_graphics.py Rubber --reel Tracks --frames 240 --detail 3 --percent 0
python -I Tools/bench_graphics.py Air --reel Wildlife --frames 192 --detail 3 --percent 0
python -I Tools/bench_graphics.py Fast --reel WheelPass --frames 144 --detail 3 --percent 0
python -I Tools/bench_graphics.py Tread --reel Traverse@33x2 --frames 244 --detail 3 --percent 100 --size 1920x1080 --option benchmark --option fps=60
python -I Tests/CheckAtmosphere.py Saved/Tests/Rubber.log Saved/Tests/Air.log Saved/Tests/Fast.log --wheel-views Saved/Tests/FastViews --wildlife-views Saved/Tests/AirViews --tread-views Saved/Tests/TreadViews
```

`Climate` перевіряє однакові ракурси вдень, під час дощу й уночі, зокрема за примусового дощу над піском. Дев’ять ракурсів `Strikes` охоплюють вісім типів матеріалу й окрему ділянку дорожніх робіт. Для порівняння сухих і мокрих ударів передай обидва журнали одному запуску `CheckAtmosphere.py`. Додатково скрипт перевіряє краплі на зображеннях `PoolWake` і `DryWake`. Для окремого перегляду в русі використай `--reel Traverse --option RivWayTimeOfDay=4 --option RivWayWeather=3`. Для обох параметрів нуль означає автоматичний режим, інші числа відповідають порядку в таблиці. `RivWayWeatherTime` задає секунди від початку добового циклу. Ці параметри командного рядка діють лише в ізольованих тестах.

Для `--tread-views` потрібен окремий проїзд `Traverse@33x2` при 60 кроках симуляції за секунду. Слід на кадрі `Route3_26` залишає бот. Якщо почати проїзд раніше, його траєкторія зміниться. Тест звіряє яскравість 180 поперечних перерізів сліду з асфальтом з обох боків і виявляє розриви.

У серії `RaceContact` тестовий водій зі швидкості понад 200 км/год потрапляє в аварію на зустрічній смузі. Перша серія з 12 кадрів охоплює зіткнення з авто, друга — удар об парапет за 0,55 с. Перевірка зіставляє типи матеріалів, іскри та бризки, відстежує зміну ракурсу за самими знімками. У денному проїзді перевіряється, що парапет не затуляє передню частину авто в момент удару і через вісім кадрів після нього. Камера піднімається по дузі з урахуванням реальної довжини секцій та рівня дороги. Уламки кузова ще можуть бути в кадрі під час другого удару. Запис серії PNG сповільнює відтворення. Для [вимірювання FPS за гонку](Graphics.md) використай окремий проїзд без `RivWayBurst`.

У тесті `RaceContact@3x1` з параметром `RivWayRaceMix` мікшер обробляє 800 стереосемплів на кожний крок симуляції. Частота запису становить 48 кГц. У файлах `Saved/Tests/MixDryViews/RivWayRace.wav` і `Saved/Tests/MixWetViews/RivWayRace.wav` можна прослухати двигуни, рух машин довкола та обидва удари. Скрипт перевіряє стереоканали, кількість семплів та крок, на якому кожен контакт потрапив у мікшер. Додай `--option RivWayRaceMusic`, щоб почути й музику.

Щоб перевірити мікшер за всю гонку, вибери `--reel RaceContact@1x1 --frames 11080 --option RivWayTimings --option RivWayRaceMix --option RivWayRaceMusic`. Передай журнал у `Tests/CheckAtmosphere.py`. У цьому проїзді обидва удари припадають на кадри 9 855 і 9 882 з урахуванням прогріву. Перевірка зіставляє кроки симуляції з блоками звуку, виявляє пропуски під час гонки й перевіряє напрямок кожного удару. Звуковий пристрій під час такого виміру вимкнений, обчислення мікшера відбувається синхронно з кожним кроком.

Для синхронного відео можна додати `--option RivWayBurst=360` до одного проїзду. При 480 кроках перший кадр `Rejoined_b359` відповідає кроку 115 (нумерація з нуля), останній `Rejoined` — кроку 474. Потрібні семпли від 92 000 включно до 380 000 невключно. Режим діє лише в тестовому проїзді. Запис іде безпосередньо з мікшера. Мікрофон та системний звук не використовуються.

`WheelPass` показує гонщика й патруль збоку на швидкості 82 м/с. Порівняй кожен прямий проїзд із заносом. На асфальті пил залишається слабким, під час заносу додається дим уздовж траєкторії коліс. З `--wheel-views` тест порівнює яскравість асфальту у 27 перерізах шлейфа та в контрольній смузі поза ним. Біля самої камери частинки в повітрі поступово стають прозорими. Для перевірки кадрів потрібні Pillow і NumPy.

`Tracks` перевіряє 12 сцен. На кадрах `MudClose` та `Washed` камера, авто й фарба однакові. Другий проїзд зачіпає ремонтну зону. `Wildlife` має дев’ять ракурсів із прискореною появою птахів і перекотиполя для огляду зблизька. Камера супроводжує політ лише в цьому тесті. З `--wildlife-views` скрипт додатково шукає силует у центрі кадрів `Gulls`, `Rooks`, `Swifts` та `Hawk`. Для перевірки низької й середньої якості в цьому сценарії вкажи `--detail 0` і `--detail 1`. Тест вимагає, щоб дрібні рослинні частинки зникли на обох рівнях.
