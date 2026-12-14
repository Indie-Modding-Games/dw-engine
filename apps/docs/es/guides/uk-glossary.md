# Glosario de la traducción al ucraniano

Los términos que se repiten en la traducción al ucraniano (código `uk`), para que digan siempre lo mismo. Cubre los
textos del motor (`packages/content/packs/game/localization/uk/`) y los del original
(`packages/content/packs/uk-translation/text/uk/`, con el mismo flujo que el español: [Traducir los textos del
original](translate.md)). Un término nuevo que se repite se agrega aquí con la traducción que lo usa primero.

## Decisiones

1. Ucraniano estándar moderno, amable y sencillo, como un juego de aventuras para niños: frases cortas, palabras de
   todos los días.
2. Al jugador se le trata de ти (imperativo de ти en las órdenes: Вибери, Натисни); las etiquetas sueltas de menú quedan
   en infinitivo o sustantivo (Зберегти, Скасувати).
3. Los nombres de especies y de personajes quedan en inglés, en letras latinas, erratas incluidas, sin declinar: la
   frase se arma para que el nombre quede en su forma base (у Jijimon, дім Jijimon, Дигіеволюція в Greymon!).
4. Los nombres de las técnicas quedan en inglés, en letras latinas (no hay una convención ucraniana asentada).
5. El sustantivo común Digimon va en cirílico y se declina: Дигімон, Дигімона, Дигімони, Дигімонів.
6. HP, MP y Bits quedan en letras latinas; Bits no se declina nunca (300 Bits). Overdell queda igual. Los números
   conservan las cifras del original.
7. Los nombres de objetos, lugares, medallas, torneos y música se traducen con palabras propias (listas abajo); todo
   texto que nombra un objeto o un lugar usa exactamente estos nombres (declinados en la frase cuando es natural).
8. Tipografía: comillas «ялинки», apóstrofo ' en palabras como м'ясо, tres puntos ... como el original, mayúsculas donde
   el original las usa.
9. Ajuste: el ucraniano ocupa un 20 % más que el inglés. Objetos de unos 12 caracteres, líneas de historia de 30
   columnas, 4 filas. Se acorta con un sinónimo o una abreviatura con punto (відн., макс., Атк), nunca cortando una
   palabra.
10. Plurales en los textos del motor: tres formas {n:one|few|many} ({days} {days:день|дні|днів}); Bits no cambia. Los
    textos de la historia no tienen etiqueta de plural: se usan dos puntos o la cifra (М'ясо: 300 Bits).
11. Género tras un marcador o un nombre de especie: redacción neutra o masculina (concuerda con Дигімон).
12. La línea del hablante `{color:7}<nombre> {color:1}\n` se copia tal cual; etiquetas, marcadores y códigos de control
    se conservan exactos.

## Términos

| Inglés | Українська |
|---|---|
| Digimon | Дигімон |
| partner | напарник |
| Tamer | приборкувач |
| Digivolve | дигіеволюціонувати |
| digivolution | дигіеволюція |
| Digi-Egg | Дигіяйце |
| raise | ростити, виховання |
| hunger / full | голод / ситість |
| tiredness | втома |
| discipline (Disc.) | дисципліна (дисц.) |
| happiness | щастя |
| weight | вага |
| life / lifespan | життя |
| virus (Vir.) | вірус (вір.) |
| sick / sickness | хворий / хвороба |
| injury / wound | рана |
| status errors | недуги |
| coma | кома |
| poison / confusion / stun / flat | отрута / сум'яття / оглушення / сплющений |
| potty / toilet | туалет |
| poop | какашка |
| rest / sleep | відпочинок / сон |
| training | тренування |
| medal | медаль |
| card (Digimon card) | картка |
| Bits | Bits |
| evolution tree | дерево еволюції |
| HP | HP |
| MP | MP |
| Offense (Off) | Атака (Атк) |
| Defense (Def) | Захист (Зах) |
| Speed | Швидкість (Швид) |
| Brains | Інтелект (Інт) |
| technique / tech | прийом |
| finisher / final technique | коронний прийом |
| mastered / unmastered | освоєно / не освоєно |
| battle | бій |
| Run! | Тікай! |
| Attack! | Атакуй! |
| Your Call / Auto | Сам вирішуй / Авто |
| Moderate | Помірно |
| Distance | Дистанція |
| Defensive / Defense! | Захист / Захищайся! |
| Change | Змінити / Міняй! |
| Change target! | Зміни ціль! |
| Hang in there! | Тримайся! |
| Give it all you got! | З усіх сил! |
| item | предмет |
| Use / Move / Sort / Drop | Використати / Перемістити / Сортувати / Викинути |
| recovery | відновлення (відн.) |
| floppy / disk | дискета / диск |
| chip | чип |
| mushroom | гриб |
| berry | ягода |
| meat | м'ясо |
| bait | наживка |
| fishing rod | вудка |
| key | ключ |
| tournament | турнір |
| cup | кубок |
| grade | клас |
| arena | арена |
| recruit / join the city | приєднатися до міста |
| prosperity | процвітання |
| shop | крамниця |
| Item Keeper / storage | склад предметів |
| New game / Continue | Нова гра / Продовжити |
| Save / Load / Delete / Copy | Зберегти / Завантажити / Видалити / Копіювати |
| Memory Card | карта пам'яті |
| slot | слот |
| Select / Cancel | Вибрати / Скасувати |
| Yes / No | Так / Ні |
| Pause | Пауза |
| Name | Ім'я |
| Player | Гравець |
| Options | Налаштування |
| Skin (UI) | оформлення |
| Room (online) | кімната |
| Host / Guest | хост / гість |
| Co-op | кооператив |
| Directional Pad | хрестовина |
| Press X | Натисни X |
| stages Fresh/In-Training/Rookie/Champion/Ultimate | Малюк / Учень / Новачок / Чемпіон / Ультра |
| canonical stages Digi-Egg/Baby I/Baby II/Child/Adult/Perfect/Ultimate/Super Ultimate | Дигіяйце / Малюк I / Малюк II / Дитина / Дорослий / Досконалий / Вищий / Надвищий |
| File City | Місто Файл |
| Toy Town | Місто Іграшок |
| Factorial Town | Місто Факторіал |
| Mt. | гора (г. if it does not fit) |
| Jijimon, Agumon, ... (all Digimon/character names) | unchanged, Latin |
| Tamer level | рівень приборкувача |
| Year / Day | Рік / День |
| Protagonist (species title boys) | Головний герой |
| Market Manager (species title tens) | Керівник ринку |
| Dimensional Key Chain | Брелок вимірів |
| Speedy Time Zone | Швидкісний край |
| Iceberg Beach | Крижаний пляж |
| File Island | Острів Файл |
| specialties Fire/Battle/Air/Earth/Ice/Mech/Filth | ВОГОНЬ / БОРОТЬБА / ПОВІТРЯ / ЗЕМЛЯ / ЛІД / МЕХ / БРУД |
| Steel Heart | Сталеве серце |
| Mega (stage) | Мега |
| music titles | `Тема: <lugar>` (las versiones de noche añaden (ніч)); las largas quitan 'Тема:' |

## Títulos de nivel

Аматор, Новачок, Початківець, Середній, Просунутий, Ветеран, Першокласний, Супер, Майстер, Геній, Легенда.

## Objetos

| Inglés | Українська |
|---|---|
| sm.recovery | Відн. мал. |
| med.recovery | Відн. серед. |
| lrg.recovery | Відн. вел. |
| sup.recovery | Супервідн. |
| MP Floppy | Дискета MP |
| Medium MP | MP середній |
| Large MP | MP великий |
| Double flop | Дискета x2 |
| Various | Універсал |
| Omnipotent | Всесильне |
| Protection | Оберіг |
| Restore | Оживлювач |
| Sup.restore | Оживлювач+ |
| Bandage | Бинт |
| Medicine | Ліки |
| Off. Disk | Диск Атк |
| Def. Disk | Диск Зах |
| Hispeed dsk | Диск Швид |
| Omni Disk | Омнідиск |
| S.Off.disk | С.диск Атк |
| S.Def.disk | С.диск Зах |
| S.speed.disk | С.диск Швид |
| Auto Pilot | Автопілот |
| Off. Chip | Чип Атк |
| Def. Chip | Чип Зах |
| Brain Chip | Чип Інт |
| Quick Chip | Чип Швид |
| HP Chip | Чип HP |
| MP Chip | Чип MP |
| DV Chip A | Чип DV A |
| DV Chip D | Чип DV D |
| DV Chip E | Чип DV E |
| Port. potty | Горщик |
| Trn. manual | Посібник |
| Rest pillow | Подушка |
| Enemy repel | Відлякувач |
| Enemy bell | Дзвоник |
| Health shoe | Кросівки |
| Meat | М'ясо |
| Giant Meat | Гора м'яса |
| Sirloin | Вирізка |
| Supercarrot | Супер-морква |
| Hawk radish | Редис-яструб |
| Spiny green | Колючий лист |
| Digimushrm | Дигігриб |
| Ice mushrm | Крижаний гриб |
| Deluxmushrm | Гриб-люкс |
| Digipine | Дигіананас |
| Blue apple | Синє яблуко |
| Red Berry | Червона ягода |
| Gold Acorn | Зол. жолудь |
| Big Berry | Ягодище |
| Sweet Nut | Солод. горіх |
| Super veggy | Супер-овоч |
| Pricklypear | Опунція |
| Orange bana | Помар. банан |
| Power fruit | Плід сили |
| Power Ice | Лід сили |
| Speed Leaf | Швидколист |
| Sage Fruit | Плід мудреця |
| Muscle Yam | Ямс-силач |
| Calm berry | Ягода спокою |
| Digianchovy | Дигіанчоус |
| Digisnapper | Дигілуціан |
| DigiTrout | Дигіфорель |
| Black trout | Чорна форель |
| Digicatfish | Дигісом |
| Digiseabass | Дигіокунь |
| Moldy Meat | Гниле м'ясо |
| Happymushrm | Гриб щастя |
| Chain melon | Диня-ланцюг |
| Grey Claws | Сірі кігті |
| Fireball | Вогняна куля |
| Flamingwing | Вогнекрило |
| Iron Hoof | Зал. копито |
| Mono Stone | Монокамінь |
| Steel drill | Сталевий бур |
| White Fang | Біле ікло |
| Black Wing | Чорне крило |
| Spike Club | Булава |
| Flamingmane | Вогнегрива |
| White Wing | Біле крило |
| Torn tatter | Лахміття |
| Electo ring | Електрокільце |
| Rainbowhorn | Райдужний ріг |
| Rooster | Півень |
| Unihorn | Ріг єдинорога |
| Horn helmet | Рогатий шолом |
| Scissor jaw | Щелепи-ножиці |
| Fertilizer | Добриво |
| Koga laws | Закони Кога |
| Waterbottle | Фляга |
| North Star | Півн. зоря |
| Red Shell | Черв. мушля |
| Hard Scale | Тверда луска |
| Bluecrystal | Синій кристал |
| Ice crystal | Льодокристал |
| Hair grower | Волосоріст |
| Sunglasses | Темні окуляри |
| Metal part | Мет. деталь |
| Fatal Bone | Кістка долі |
| Cyber part | Кібердеталь |
| Mega Hand | Мегарука |
| Silver ball | Срібна куля |
| Metal armor | Металоброня |
| Chainsaw | Бензопила |
| Small spear | Малий спис |
| X Bandage | Бинт X |
| Ray Gun | Променемет |
| Gold banana | Зол. банан |
| Mysty Egg | Таємне яйце |
| Red Ruby | Черв. рубін |
| Beetlepearl | Жукоперлина |
| Coral charm | Кор. амулет |
| Moon mirror | Місяч. дзерк. |
| Blue Flute | Синя флейта |
| old fishrod | Стара вудка |
| Amazing rod | Супер-вудка |
| Leomonstone | Камінь Leomon |
| Mansion key | Ключ маєтку |
| Gear | Шестерня |
| Rain Plant | Дощоцвіт |
| Steak | Стейк |
| Frig Key | Ключ холод. |
| AS Decoder | Дешифратор |
| Giga Hand | Гігарука |
| Noble Mane | Горда грива |
| Metalbanana | Металобанан |

## Lugares

| Inglés | Українська |
|---|---|
| Native Forest | Рідний ліс |
| Coela Point | Мис Коела |
| Dragon Eye Lake | Озеро Драконяче Око |
| Drill Tunnel Entrance | Вхід до Бур-тунелю |
| Digimon Bridge | Міст Дигімонів |
| Tropical Jungle | Тропічні джунглі |
| Mangrove Region | Мангровий край |
| Path Thru Mt. Panorama | Стежка через г. Панорама |
| Entrance to File City | Вхід до Міста Файл |
| Mt. Panorama Plains | Рівнина г. Панорама |
| Foot of Mt. Panorama | Підніжжя г. Панорама |
| Mt. Panorama Spore Area | Г. Панорама: спори |
| Drill Tunnel | Бур-тунель |
| Drill Tunnel 2nd floor | Бур-тунель, 2 поверх |
| Drill Tunnel 3rd floor | Бур-тунель, 3 поверх |
| Residential Area | Житловий квартал |
| Underground Pond | Підземний ставок |
| Lava Cave | Лавова печера |
| Overdell | Overdell |
| Overdell Cemetery | Цвинтар Overdell |
| Great Canyon Entrance | Вхід у Великий каньйон |
| Great Canyon Top Area | Великий каньйон: верх |
| Great Canyon Bridge | Міст Великого каньйону |
| Fortress Entrance | Вхід до фортеці |
| Great Canyon Bot. Area | Великий каньйон: низ |
| Ogre Fortress | Фортеця Огра |
| Monochrome Shop | Крамниця Монохром |
| Grey Lord's Mansion | Маєток Сірого Лорда |
| Mansion Basement | Підвал маєтку |
| Underground Lab | Підземна лабораторія |
| Gear Savanna | Савана Шестерень |
| Ancient Dino Region | Давній Діно-край |
| Ancient Glacial Region | Давній льодовий край |
| Ancient Speedy Region | Давній швидкісний край |
| Freezeland | Крижаний край |
| Ice Sanctuary | Крижане святилище |
| Green Gym | Зелений спортзал |
| Leomon Ancestor's Cave | Печера предків Leomon |
| Misty Trees | Туманний гай |
| Great Canyon | Великий каньйон |
| Freezeland | Крижаний край |
| Geko Swamp | Болото Геко |
| Volume Villa | Вілла Гучність |
| File City | Місто Файл |
| Item Keeper | Склад предметів |
| Centar Clinic | Клініка Центар |
| Restaurant | Ресторан |
| Item Shop | Крамниця предметів |
| Jijimon's house | Дім Jijimon |
| Secret Item Shop | Таємна крамниця |
| Toy Town | Місто Іграшок |
| Secret Beach Cave | Печера таємного пляжу |
| Factorial Town | Місто Факторіал |
| Birdra Transport | Транспорт Бірдра |
| Arena Lobby | Вестибюль арени |
| Treasure Hunt | Пошук скарбів |
| Trash Mountain | Сміттєва гора |
| Sewer | Каналізація |
| Beetle Land | Земля Жуків |
| Mt. Infinity | Гора Нескінченність |
| Digimon Curling | Дигімон-керлінг |
| Toy Mansion | Іграшковий маєток |
| Costume House | Дім костюмів |
| Robot House | Дім роботів |
| Mansion 2nd floor | Маєток, 2 поверх |
| Mansion Attic | Горище маєтку |
| Mansion Basement | Підвал маєтку |
| Back Dimension | Прихований вимір |
| Kunemon's Bed | Ліжко Kunemon |
| Amida Forest | Ліс Аміда |

## Torneos

| Inglés | Українська |
|---|---|
| Grade D | Клас D |
| Grade C | Клас C |
| Grade B | Клас B |
| Grade A | Клас A |
| Grade S | Клас S |
| Grade R | Клас R |
| Version 1 Cup | Кубок Версії 1 |
| Version 2 Cup | Кубок Версії 2 |
| Version 3 Cup | Кубок Версії 3 |
| Version 4 Cup | Кубок Версії 4 |
| Version 0 Cup | Кубок Версії 0 |
| Fire Cup | Кубок Вогню |
| Grapple Cup | Кубок Боротьби |
| Thunder Wind Cup | Кубок Грому й Вітру |
| Cool Cup | Кубок Холоду |
| Nature Cup | Кубок Природи |
| Metalic Cup | Кубок Металу |
| Filth Cup | Кубок Бруду |
| Dino Cup | Кубок Діно |
| Wing Cup | Кубок Крил |
| Animal Cup | Кубок Звірів |
| Human Cup | Кубок Людей |
| Beetle Cup | Кубок Жуків |

## Medallas

| Inglés | Українська |
|---|---|
| Grade Cup | Кубок Класів |
| Version Cup | Кубок Версій |
| Type Cup | Кубок Типів |
| Special Cup | Особливий Кубок |
| 100 Times | 100 перемог |
| Technique Master | Майстер прийомів |
| Digimon Master | Майстер Дигімонів |
| Max Abilities | Усе на максимум |
| Perfect Curling | Ідеальний керлінг |
| 100 Fish | 100 риб |
| Ending | Фінал |
| Town Flourishing | Квітуче місто |
| Card Complete | Усі картки |
| Bits Maxed | Максимум Bits |
| 10 Years | 10 років |
