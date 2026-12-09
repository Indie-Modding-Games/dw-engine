# Minijuegos de entrenamiento: propuesta de funcionalidad

**Estado:** propuesta de diseño; las mecánicas y parámetros de recompensa aún requieren aprobación.  
**Alcance:** modo Folder. La propuesta no cambia las reglas actuales de entrenamiento multijugador.  
**Público:** colaboradores de diseño, jugabilidad, ingeniería, interfaz y contenido.

## Resumen de la propuesta

Sustituir el tiempo pasivo de entrenamiento por un minijuego breve vinculado a la estadística elegida. El jugador practica una habilidad legible, recibe respuesta inmediata y ve cómo su desempeño afecta el resultado. El juego cooperativo opcional añade una bonificación grupal predecible.

El diseño es modular: cada estadística tiene tres mecánicas candidatas, pero los bocetos son exploratorios y no implican implementar las dieciocho. La primera etapa debería validar una mecánica y el modelo de interacción común antes de ampliar el catálogo.

### Por qué vale la pena

- **Vuelve activo el entrenamiento:** el jugador realiza una acción durante la sesión.
- **Conecta la actividad con el crecimiento:** HP, MP, offense, defense, speed y brains tienen fantasías de práctica distintas.
- **Premia el dominio de forma predecible:** el multiplicador propuesto depende del desempeño y no de una tirada aleatoria.
- **Da un beneficio compartido al cooperativo:** una bonificación de grupo pequeña y explícita recompensa entrenar en compañía.
- **Permite elegir la inversión:** tres niveles propuestos intercambian más tiempo de juego y una actividad más larga por un factor de ganancia mayor.

## Principios de diseño

1. **Un objetivo claro a la vez.** Indicar qué hacer antes de que empiece la ventana de acción.
2. **Señales legibles y respuesta inmediata.** Mostrar objetivo, indicación de control y acierto o error dentro del área de juego.
3. **Controles consistentes.** Reutilizar acciones abstractas e iconografía en todos los minijuegos.
4. **Primero la habilidad, luego la puntuación.** Validar interacción y ritmo antes de añadir rangos, récords o competencia.
5. **Errores justos.** El jugador debe entender el error; la penalización exacta queda pendiente de ajuste.
6. **Sesiones breves.** La duración real propuesta va de 20 segundos a 3 minutos, según el nivel y el juego.

## Flujo de sesión

1. Elegir un curso para el compañero activo.
2. Elegir el nivel y revisar su coste de tiempo de juego y duración real estimada.
3. Leer una instrucción breve y ver el control necesario.
4. Jugar al minijuego seleccionado. Se repiten pulsos, obstáculos, símbolos o pasos de rompecabezas hasta alcanzar el objetivo o el límite de la sesión.
5. Mostrar el resultado inmediato y después el cálculo de puntuación y recompensa.

El prototipo debe comunicar objetivo, señal actual, control y progreso o tiempo cuando corresponda. En la primera validación de mecánicas no debería mostrar puntuación ni rango. Una etapa posterior puede introducir la conversión de puntuación a recompensa, una vez ajustada la actividad.

## Niveles de entrenamiento y recompensa

Cada nivel propone una hora adicional de compromiso dentro del juego y multiplica la ganancia base del curso. La duración real del minijuego es independiente del tiempo de juego.

| Nivel | Tiempo de juego propuesto | Duración real propuesta | Factor del nivel |
|---|---:|---:|---:|
| 1 | 1 hora | 20–60 segundos | ×1 |
| 2 | 2 horas | 40–120 segundos | ×2 |
| 3 | 3 horas | 100–180 segundos | ×3 |

El desempeño propone un multiplicador determinista de **×0,5 a ×4**. Los umbrales y la conversión de puntuación todavía no están definidos. El juego en grupo propone un término separado, para que desempeño y cantidad de participantes sigan siendo factores independientes y comprensibles:

| Participantes | Bonificación de grupo propuesta |
|---:|---:|
| 1 | Sin bonificación (término grupal igual a cero) |
| 2 | ×2 |
| 3 | ×2,5 |
| 4 | ×3 (máximo) |

La fórmula propuesta es:

```text
Ganancia final = [(ganancia base × multiplicador de desempeño)
                  + (ganancia base × bonificación de grupo)] × factor del nivel
```

`Ganancia base` significa la ganancia normal del curso elegido. En solitario, el término grupal es cero. La bonificación de grupo se suma como término separado; no se multiplica por el desempeño. Si alguien se desconecta durante la sesión, la propuesta conserva la bonificación de grupo ya calculada para esa sesión.

**Ejemplo solo ilustrativo:** si la ganancia base es 10, el desempeño es ×2, dos participantes dan una bonificación de ×2 y se elige el nivel 1, el resultado es `(10 × 2 + 10 × 2) × 1 = 40`. No es un valor de balance confirmado.

## Catálogo de minijuegos candidatos

Cada concepto cuenta con una lámina exploratoria de baja fidelidad con tres variantes. Elijan una opción por estadística para la primera entrega.

### HP

![Tres conceptos de minijuegos de HP: ritmo, control del esfuerzo y secuencia direccional](../../architecture/assets/training-minigames/01-hp.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Ritmo | Pulsar la acción cuando un marcador cruza la zona objetivo. | Velocidad, ancho de ventana, cantidad de pulsos, consecuencia del fallo. |
| Control del esfuerzo | Corregir una aguja móvil hacia el centro y mantenerla en un rango seguro. | Fuerza de corrección, efecto de mantener, ritmo y respuesta visual. |
| Empuje constante | Repetir una secuencia direccional breve para avanzar una barra. | Longitud y orden de la secuencia, manejo de errores, repeticiones. |

### MP

![Tres conceptos de minijuegos de MP: memoria elemental, ruta de energía y carga de runas](../../architecture/assets/training-minigames/02-mp.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Memoria elemental | Observar una secuencia de símbolos y reproducirla. | Símbolos, crecimiento de secuencia, reintentos, manejo de errores. |
| Ruta de energía | Observar una ruta en una cuadrícula de nodos y seleccionar sus nodos en orden. | Tamaño, bifurcaciones, tiempo de vista previa, error. |
| Carga de runas | Activar las runas mostradas en orden para llenar un medidor. | Cantidad de runas, ritmo, pérdida de carga, reintentos. |

### Offense

![Tres conceptos de minijuegos de offense: impacto al objetivo, saco de entrenamiento y tiro a placas](../../architecture/assets/training-minigames/03-offense.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Impacto al objetivo | Golpear un objetivo móvil cuando entra en la zona de impacto. | Velocidad, ventana de impacto, cantidad de objetivos, respuesta al fallo. |
| Saco de entrenamiento | Golpear cuando un indicador cruza la zona central para mover el saco. | Velocidad, tamaño de zona, intentos, progresión. |
| Tiro a placas | Apuntar con controles direccionales y disparar a una placa. | Orden y aviso del objetivo, tiempo para apuntar, reglas de disparo. |

### Defense

![Tres conceptos de minijuegos de defense: bloquear impacto, guardia direccional y mantener guardia](../../architecture/assets/training-minigames/04-defense.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Bloqueo de impacto | Bloquear un proyectil dentro de una ventana de impacto. | Velocidad, ancho de ventana, separación, consecuencia del fallo. |
| Guardia direccional | Elegir guardia izquierda, centro o derecha antes del ataque anunciado. | Anticipación, límite de entrada, longitud de secuencia, reintentos. |
| Mantener guardia | Mantener defensa durante los impactos y soltarla entre ellos. | Ritmo, tolerancia, cantidad de impactos, penalización. |

### Speed

![Tres conceptos de minijuegos de speed: esquivar carriles, puertas de reflejos y recoger o esquivar](../../architecture/assets/training-minigames/05-speed.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Esquivar carriles | Cambiar entre dos carriles para evitar un obstáculo que se acerca. | Anticipación, velocidad, frecuencia, respuesta de carril. |
| Puertas de reflejos | Seguir una señal direccional antes de que la puerta alcance al jugador. | Direcciones, anticipación, velocidad, cantidad de señales. |
| Recoger o esquivar | Elegir una bifurcación para recoger un anillo o evitar un obstáculo. | Cantidad de tramos, rutas, ubicación de objetos y obstáculos. |

### Brains

![Tres conceptos de minijuegos de brains: patrón incompleto, pares de símbolos y conectar la luz](../../architecture/assets/training-minigames/06-brains.png)

| Candidato | Interacción principal | Preguntas de ajuste |
|---|---|---|
| Patrón incompleto | Elegir la pieza que completa un patrón visual. | Tipos de patrón, opciones, progresión, reintentos. |
| Pares de símbolos | Revelar fichas y emparejarlas; las parejas erróneas se ocultan tras una pausa. | Tamaño de cuadrícula, cantidad de pares, duración de vista, límite de tiempo. |
| Conectar la luz | Rotar piezas de una cuadrícula para conectar inicio y destino. | Tamaño, tipos de pieza, piezas fijas, reglas de giro. |

## Interacción e interfaz compartidas

- Usar un área de juego 2D sencilla, con objetivo, señal y progreso claros.
- Mostrar el control requerido antes de empezar y mantener consistente su indicador.
- Diferenciar acierto y error de inmediato; no depender solo del color.
- Usar iconos compartidos para acción/confirmación, direcciones, selección, pulso móvil, éxito, error y progreso.
- Mantener legibles el objetivo y el estado esencial al tamaño esperado; evitar decoración que compita con las señales.
- Mapear teclado y mando mediante la capa de acciones del proyecto. Las teclas físicas finales dependen de plataforma y entrada.
- Añadir una señal de práctica breve o un primer pulso de baja presión cuando la mecánica lo necesite.

## Límites de Folder y cooperativo

El sistema de niveles y la recompensa grupal se proponen solo para el modo Folder. Se entrena al compañero activo; no se añade un selector de compañeros. El alcance inicial de la bonificación grupal es el campo de entrenamiento y cualquiera de las seis estadísticas.

La duración y las reglas de tiempo del entrenamiento multijugador actual quedan explícitamente fuera de alcance. Antes de implementar, hay que conciliar las 1–3 horas propuestas por nivel con el coste y comportamiento temporal actual del cooperativo. Consulta la [arquitectura del entrenamiento cooperativo](coop-training.md). Comparar puntuaciones entre jugadores es una opción posterior, no un requisito del primer prototipo.

## Plan de entrega sugerido

1. **Primera mecánica:** elegir un candidato, definir ventanas y fallos, e implementar el ciclo jugable mínimo.
2. **Revisión de usabilidad:** ajustar instrucciones, legibilidad de señales, respuesta, accesibilidad y duración mediante partidas reales.
3. **Cobertura de estadísticas:** añadir una actividad validada por estadística y reutilizar las convenciones comunes.
4. **Progresión:** definir umbrales, topes, cancelación y costes de nivel; después conectar la fórmula de recompensa.
5. **Extensión cooperativa:** especificar participación, desconexiones, comparación de puntuaciones y compatibilidad con las reglas de tiempo actuales.

Cada etapa debe tener una decisión de diseño y criterios de aceptación explícitos antes de ampliar el alcance.

## Decisiones necesarias antes de implementar

| Decisión | Propuesta actual | Necesaria antes de |
|---|---|---|
| Primer minijuego | Tres conceptos por estadística; ninguno elegido. | Primera mecánica |
| Duración por nivel | Rangos propuestos; faltan reglas por partida y temporizador. | Primera mecánica |
| Conversión de puntuación | Desempeño determinista de ×0,5 a ×4; umbrales sin definir. | Progresión |
| Topes y redondeo | La ganancia normal del curso es la base; el tope y redondeo final no están especificados. | Progresión |
| Fallo y cancelación | Se requiere respuesta clara; penalización y premio al salir sin definir. | Mecánica / progresión |
| Coste de tiempo por nivel | Se proponen 1, 2 o 3 horas de juego. | Revisión de progresión y cooperativo |
| Participación grupal | Bonificación para 1–4 personas; falta definir cuándo se fija la elegibilidad. | Cooperativo |
| Comparación de puntuaciones | Posible en multijugador; presentación y desempates sin definir. | Cooperativo |
| Accesibilidad y entrada | Acciones abstractas; asignaciones, ajustes de ritmo y opciones pendientes. | Usabilidad |

## Material de origen

Esta propuesta unificada consolida las seis láminas por estadística y el borrador del sistema de entrenamiento de `design-proposals/training-minigames/`. Las imágenes se conservan aquí como referencia compartida para las versiones en ambos idiomas. Es una propuesta; no afirma que estas mecánicas o valores de recompensa ya estén implementados.
