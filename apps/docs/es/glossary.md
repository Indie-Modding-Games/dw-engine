# Glosario

Términos del proyecto y su nombre en el código. Si un término no está aquí, se añade con el PR que lo introduce.

| Término | Significado | En el código |
|---|---|---|
| Acción | Lo que el jugador quiere hacer (`confirm`, `move`…), independiente del dispositivo ([ADR 0014](adr/0014-gamepads-and-input.md)) | `dwe::input` |
| ADR | Registro de una decisión de arquitectura ([adr/](adr/index.md)) | — |
| Asset | Cualquier pieza de contenido: modelo, textura, mapa, texto, script, sonido | `dwe::assets` |
| Base | La capa de contenido que se genera a partir del disco del usuario | `content/base/` |
| Cocinar | Convertir un asset fuente al formato que carga la GPU | `dwx cook` |
| Contrato del Digimon | Esqueleto y lista de animaciones que todo Digimon debe tener | `dwx validate` |
| Decomp | El proyecto que reconstruyó el código C del juego original. Aquí es la referencia | — |
| Delta / receta | Lo que se distribuye en lugar de un asset derivado del original; se aplica sobre la base del usuario | — |
| ECS | Entidades, componentes y sistemas: el modelo del mundo ([ADR 0012](adr/0012-ecs-with-entt.md)) | `dwe::scene` |
| Ficha de referencia | Resumen de cómo funcionaba un sistema del original ([reference/](reference/index.md)) | `apps/docs/reference/` |
| Fuente (estado) | Asset en formato abierto y editable | — |
| ID de asset | Nombre estable de un asset, como `map/file_city_01/background` | — |
| Modo de juego | Una forma de jugar elegida al empezar una partida: un preajuste de rulesets y, opcionalmente, opciones fijas ([variantes de juego](architecture/game-variants.md)) | `dwe::game::modes` |
| Variante de juego | Un modo de juego que ofrece una de las dos experiencias principales ([variantes de juego](architecture/game-variants.md)) | `dwe::game::modes::ClassicMode`, `dwe::game::modes::FolderMode` |
| Tipo de guardado | La variante elegida al crear una partida nueva y guardada en ella; reemplaza la antigua activación de contenido oculto ([variantes de juego](architecture/game-variants.md#elegir-una-variante)) | `PlayStart::modeId`, `mode.id` |
| Paquete | Una capa de contenido con su manifiesto (`pack.yaml`) | `dwe::assets::PackManifest` |
| Partner | El Digimon que cría el jugador | `dwe::game::partner` |
| Pilar de diseño | Frase del GDD que dice qué de la esencia del juego no se toca | — |
| Alta definición | Cómo el motor afina los fondos del campo y las texturas de los modelos al ejecutar ([alta definición](architecture/high-definition.md)) | `dwe::render` |
| Remaster | La capa de contenido por encima de la base: imágenes ampliadas por `dwx upscale` y el arte o la música en HD que traiga un paquete | — |
| Ruleset | Conjunto de reglas y valores del juego, como datos ([ADR 0010](adr/0010-own-rules-with-rulesets.md)) | `packages/content/packs/game/rules/<id>/` |
| Tamer | El personaje que controla el jugador | — |
| VFS | Sistema de ficheros virtual que apila los paquetes | `dwe::assets` |
| Warp | El punto de un mapa que lleva a otro | `dwe::game::field` |
