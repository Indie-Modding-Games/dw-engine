# Glosario de la traducción al español

Los términos que se repiten en la traducción de los textos del original, para que digan siempre lo mismo. Cómo se
traduce y cómo se mantiene al día está en [Traducir los textos del original](translate.md). Un término nuevo que se
repite se añade aquí con la traducción que lo usa por primera vez.

## Decisiones del responsable de diseño

Decisión del responsable de diseño, 2026-10-20:

1. Los nombres de objeto se traducen.
2. Se tutea al jugador.
3. `HP` y `MP` se quedan como en el original.
4. Las etapas van en español: Bebé, Entrenamiento, Novato, Campeón, Ultra.
5. Las pantallas que el original parte en columnas por píxel usan en la UI del motor sus propias claves de
   localización; la traducción de esos huecos, columna a columna, queda solo como respaldo.
6. Las letras del español (`ñ`, vocales con tilde) en la pantalla de nombre llegan después, con la UI de nombre del
   motor; los huecos del original se quedan con a–z.
7. Cuando el inglés del original está roto (el aviso de batalla de una orden nueva), se traduce la intención, no el literal, y se conservan
   todos los códigos de control.
8. Los nombres de las técnicas se traducen (2026-10-21), con palabras propias que describen el ataque, no con los
   nombres de ninguna serie; una errata del original se traduce por su intención.

## Reglas generales

- **Español latinoamericano neutro.** Sin voseo ni regionalismos marcados; ante la duda, la palabra que se entiende en
  toda la región («carnada», «banana», «refrigerador»).
- **Se tutea al jugador**, como hace el inglés («¿Quieres guardar?»).
- **Los nombres de los Digimon se quedan en inglés**, tal como los escribe el original, erratas incluidas
  (algunos con erratas del original). No se escriben en el paquete: se ven en inglés porque la clave falta.
  Cuando aparecen dentro de otro texto se copian letra por letra («¡Digievoluciona a `species_i`!»).
- **Se dejan como el original:** las siglas `HP` y `MP`, la moneda `Bits`, las letras de los grados del torneo, el
  nombre propio `Overdell` y las marcas `GOOD` y `BAD` del curling, que están dibujadas en la pista.
- **Signos de apertura** `¿` y `¡` siempre, salvo cuando el original pega el texto detrás de otro y la apertura
  quedaría en medio (`" se enfermó."` va detrás del nombre del compañero).
- **Etiquetas sin tocar:** las `{color:N}`, `{br}`, `{wait}` y los números `{0}`, `{1}` de cada cadena siguen igual
  (los números pueden cambiar de orden; ver [Traducir](translate.md#reglas-del-texto)).
- **Mayúsculas:** como el original. Los títulos del menú del principio van en mayúsculas («NUEVA PARTIDA»).
- **Género neutro cuando el sujeto es un Digimon cualquiera:** «se lastimó», «se enfermó» en vez de «está herido».

## Juego y crianza

| Inglés | Español | Nota |
|---|---|---|
| Digimon | Digimon | invariable en plural |
| Partner | compañero | |
| Tamer | domador | «nivel de domador» |
| Digivolve | digievolucionar | «¡Digievoluciona a `species_i`!» |
| Fresh / In-Training / Rookie / Champion / Ultimate | Bebé / Entrenamiento / Novato / Campeón / Ultra | etapas |
| Digi-Egg / Fresh / In-Training / Rookie / Champion / Ultimate / Mega / Ultra | Digihuevo / Bebé I / Bebé II / Infantil / Maduro / Perfecto / Supremo / Súper Supremo | etapas canónicas: solo con la opción `canonical_stages` (apagada por defecto; `apps/docs/modules/apps/game.md`, «Etapas canónicas»); sin ella valen las de la decisión 4, también en el árbol (antes decía «Definitivo») |
| Raise | criar, crianza | |
| Full (hambre) | saciar, lleno | «Sacia un poco al Digimon» |
| Tiredness | cansancio | |
| Discipline (Disc.) | disciplina (disc.) | |
| Happiness | felicidad | |
| Weight | peso | |
| Life / life span | vida | |
| Virus (Vir.) | virus (vir.) | |
| Sick, sickness | enfermo, enfermedad | |
| Wound | herida | |
| Status errors | estados alterados | |
| Coma | coma | |
| Poison / Confusion / Stun / Flat | veneno / confusión / aturdido / aplastado | abreviados «vene», «conf», «atur», «apla» |
| Potty | baño | «ir al baño» |
| Rest / sleep | descanso, dormir | |
| Training | entrenamiento | |
| Medal | medalla | |
| Card | carta | las cartas Digimon |
| Bits | Bits | la moneda |

## Atributos

| Inglés | Español | Abreviatura |
|---|---|---|
| HP | HP | |
| MP | MP | |
| Offense, Off. Power | Ataque | Atq |
| Defense, Def. Power | Defensa | Def |
| Speed | Velocidad | Vel |
| Brains | Inteligencia | Int |
| Abilities, skills | habilidades | |

## Batalla y técnicas

| Inglés | Español | Nota |
|---|---|---|
| Technique, Tech | técnica, téc. | |
| Mastered / Unmastered | dominada / sin dominar | |
| Set technique | fijar técnica | |
| Battle | batalla | |
| Run | Huir / ¡Huye! | orden / grito |
| Attack | Atacar / ¡Ataca! | |
| Your Call, Auto | A tu modo, Automático | |
| Moderate | Moderado / ¡Con calma! | |
| Distance | Distancia | |
| Defensive | Defensiva / ¡Defiende! | |
| Change | Cambiar / ¡Cambia! | |
| Change target | ¡Cambia de blanco! | «¡Otro blanco!» si no cabe |
| Go all the way, Give it all you got | ¡Con todo! | |
| Hang in there, Put up with it | ¡Aguanta! | |
| Technique mastered | técnica dominada | |

## Objetos

| Inglés | Español | Nota |
|---|---|---|
| Item | objeto | |
| Use / Move / Sort / Drop | Usar / Mover / Orden / Tirar | menú del inventario |
| Recovery | recuperación, recup. | |
| Floppy, Disk | disquete, disco | |
| Chip | chip | |
| Mushroom (mushrm) | hongo | |
| Berry | baya | |
| Banana | banana | |
| Meat | carne | |
| Bait | carnada | pesca |
| Fishing rod | caña | |
| Key | llave | |

Los nombres de objeto se traducen y caben en unos 12 caracteres, como los del original.

## Lugares

| Inglés | Español |
|---|---|
| File City | Ciudad File |
| Mt. | Monte (Mte. si no cabe) |
| Drill Tunnel | Túnel Taladro |
| Great Canyon | Gran Cañón |
| Freezeland | Tierra Helada |
| Gear Savanna | Sabana Engranaje |
| Toy Town | Pueblo Juguete |
| Factorial Town | Pueblo Factorial |
| Beetle Land | Tierra Escarabajo |
| Trash Mountain | Montaña de Basura |
| Grey Lord's Mansion | Mansión del Señor Gris |
| Misty Trees | Árboles Brumosos |
| Ancient Dino Region | Región Dino Antigua |
| Overdell | Overdell |

Los nombres de mapa se centran en 24 caracteres con espacios, como el original.

## Torneos

| Inglés | Español |
|---|---|
| Tournament | torneo |
| Grade D… | Clase D… |
| Cup | Copa |
| Version 1 Cup | Copa Versión 1 |
| Fire / Grapple / Thunder Wind / Cool / Nature / Metalic / Filth | Fuego / Lucha / Trueno-Viento / Frío / Naturaleza / Metal / Mugre |
| Dino / Wing / Animal / Human / Beetle | Dino / Ala / Animal / Humana / Escarabajo |

## Menús y sistema

| Inglés | Español |
|---|---|
| New game / Continue | Nueva partida / Continuar |
| Save / Load / Delete / Copy | Guardar / Cargar / Borrar / Copiar |
| Data file | archivo |
| Format | formatear |
| Memory Card | tarjeta de memoria (o «la tarjeta») |
| Slot | ranura |
| Register, registration | registrar, registro |
| Select / Cancel | Elegir / Cancelar |
| Yes / No | Sí / No |
| Pause | Pausa |
| Name | Nombre |
| Player | Jugador |
| Directional Pad | botones de dirección |
| Press X | Presiona X |
| Game mode / variant | Modo de juego / variante |
| Classic Enhanced / Folder Mode | Clásico Mejorado / Modo Folder |
| Fixed in {variant} (opción fijada) | Fija en {variant} |
| Open to new players (co-op) | Abierto a nuevos jugadores |
| Player (nombre en línea por defecto) | Jugador |
| Bits (etiqueta de la moneda en los menús) | Bits |
| Naming page of accented letters | ÁÉÍ (Á É Í Ó Ú Ñ Ü) |
| The game's log (donde van los detalles de un error) | registro del juego |
| Unknown variant (modo de una partida que no está instalado) | Variante desconocida |
| Key caps of the classic prompts (`prompt.cap.*`) | ESC, TAB, SUPR, INSERT, INICIO, FIN, REPAG, AVPAG, BLOQMAY, MAYUS, CTRL, ALT, ALTGR |

## Historia

Los diálogos de los scripts de eventos (`text/es/story_<n>.yaml`). La línea de quien habla
(`{color:7}<nombre> {color:1}\n`) se copia igual y los nombres de los personajes siguen en inglés.

| Inglés | Español | Nota |
|---|---|---|
| Digivice | Digivice | |
| Merit, Merit points | méritos, puntos de mérito | la tienda de cartas |
| Card, Trading card | carta, carta coleccionable | |
| Tournament Schedule | Calendario de torneos | |
| Enter (a tournament), Register | inscribirse | |
| Qualifications | Requisitos | |
| Battle Royal | batalla campal | |
| X joins the city! | ¡X se une a la ciudad! | en dos líneas si no cabe |
| Begin / Explain / Quit | Empezar / Explicar / Salir | los entrenamientos |
| Explain again / Bonus Try | Explicar otra vez / Intento extra | |
| Slot game | Tragamonedas | |
| Vending Machine | máquina expendedora | precios en cifras: «Carne: 300 Bits» |
| Elevator | elevador | |
| Ogre mode | Modo Ogro | |
| Dimensional Key Chain | Llavero Dimensional | |
| Lake Guardian | Guardián del Lago | |
| Glacial / Speedy Time Zone | Zona de Tiempo Glacial / Veloz | |
| Market manager | Encargado del mercado | |
| Come again. | Vuelve pronto. | las tiendas |
| See ya (opción) | Adiós | |
