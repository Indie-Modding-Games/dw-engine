# net

La red entre dos máquinas (`dwe::net`, capa `base`): un enlace entre dos pares con un carril fiable y otro sin
garantías, WebRTC para conectarlos por internet, lockstep para simulaciones deterministas y el cliente del servidor de
señalización. Depende de `core` y, por dentro, de libdatachannel; no sabe nada del juego. Lo usa el versus en línea
([versus](../game/versus.md)).

## Piezas

| Pieza | Qué hace |
|---|---|
| `PeerLink` | Un extremo de la conexión con el otro par, con dos carriles (`Lane`): `Reliable` (cada mensaje llega una vez y en orden) y `Unreliable` (puede llegar tarde, desordenado o nunca). Nada bloquea: `poll(now)` lo mueve y los mensajes esperan en él. Dice su estado (`Connecting`, `Open`, `Failed`), por qué falló (`PeerFailure`), cuándo oyó al otro por última vez, el código de la sala y si el otro ya llegó a ella |
| `RtcPeerLink` | El enlace de verdad: WebRTC con canales de datos (libdatachannel). `host(settings, open)` crea una sala en el servidor de señalización y ofrece; `join(settings, code, open)` entra con el código y responde. Intercambian sus candidatos ICE por el servidor y, cuando los dos canales están abiertos, le dicen al servidor que cierre la sala y siguen de par a par. Carril fiable: canal `control` (fiable y ordenado); sin garantías: canal `inputs` (desordenado, sin reenvíos). Manda un byte `0x00` cada 250 ms por `inputs` para que el otro sepa que sigue ahí |
| `RtcSettings` | El servidor de señalización (`ws://` o `wss://`; vacío = no hay), los servidores ICE (`stun:` y `turn:`), `relayOnly` (solo candidatos de relevo: el otro par nunca sabe la dirección de esta máquina) y cuánto pueden tardar los dos en abrir una ruta una vez están en la sala (30 s). Los relevos que da el servidor con `room` o `joined` (`IceServer`, credenciales de corta vida) se suman a los servidores ICE como URLs `turn:` UDP (`relayUrls`): el agente ICE de libdatachannel no hace relevo por TCP ni TLS |
| `RoomSession`, `RoomPhase` | La fase de una sala (`room_session.hpp`): Connecting, Open, Connected, Ready, Playing, Closed. `observe(link)` sigue al enlace (su código, el otro par, su fallo); los flujos dicen `markReady`, `markPlaying` y `close`. El anfitrión de una sala pública manda cada uno al directorio con su token (`stateUrl`, un `SignalRequest` cada vez); un aviso que falla queda en el registro y la sala sigue. Solo una sala hecha pública (`RoomSessionDesc::listed`) manda avisos: una sala privada de más de dos plazas también recibe token, para sus siguientes plazas, y no manda ninguno |
| `SignalClient`, `SignalSocket`, `openWebSocket` | El lado del juego del protocolo de señalización ([versus-signal](https://github.com/Indie-Modding-Games/dw-engine/tree/main/apps/versus-signal)): rutas `/v1/host` (con `PublicHost`: nombre, icono, clave de compatibilidad y modo de una sala pública) y `/v1/join/<código>`, mensajes JSON `room` (con el token de una sala pública y los relevos), `peer`, `joined` (con los relevos), `signal`, `done` y `error`. `SignalRequest`, `RoomListRequest` y `ServerInfoRequest` preguntan una cosa al servidor por un socket propio (un aviso de estado, la lista pública, `/v1/info`). El socket es el cliente WebSocket de libdatachannel; los tests ponen uno en memoria |
| `normalizedRoomCode` | Los códigos de sala: cuatro caracteres de `23456789ABCDEFGHJKLMNPQRSTUVWXYZ` (sin 0, 1, O ni I, que se confunden). Acepta minúsculas, espacios y guiones; lo que no puede ser un código no se manda |
| `DatagramLink`, `ChannelPeerLink` | Un enlace de datagramas sin garantías (ninguno pasa de `MaxDatagram`, 1200 bytes) y un `PeerLink` encima: un byte de carril delante y un `ReliableChannel` para el carril fiable. Lo usa el enlace de pruebas |
| `LoopbackNetwork` | Dos pares simulados en un proceso para los tests (`link(side)`, código de sala `TEST`), con su reloj (`advance`) y `LinkConditions`: latencia, variación (que desordena), pérdida y duplicados con semilla, y `cut()` para un par que se va sin avisar |
| `ReliableChannel` | Mensajes que llegan una vez y en orden sobre un `DatagramLink`: número de secuencia, acuse del último en orden más una máscara de los 32 siguientes, reenvío a los 120 ms sin acuse y un acuse vacío cada 250 ms en silencio |
| `Lockstep` | Una simulación determinista en dos máquinas: cada lado manda solo sus entradas, programadas `inputDelay` ticks por delante; un tick se juega cuando se conocen las dos. Las entradas van por el carril sin garantías y cada mensaje repite todas las que el otro aún no ha confirmado (hasta 32) junto con el acuse de las suyas, así que perder o desordenar mensajes no para el combate. Tras cada tick los dos mandan una suma de su estado por el carril fiable y el primer tick en que no coinciden es una desincronización que para la partida. Los mensajes llevan el número de combate (`run`): los de otro combate se ignoran |
| `WireWriter` / `WireReader` | Enteros little-endian, textos con longitud y lectura que falla limpio si el mensaje es corto |

Los mensajes del lockstep empiezan con `0x40` (entradas) y `0x41` (suma); los del versus usan `0x10`-`0x14`.

## Fallos

`PeerFailure` dice por qué un enlace no abrió o se cerró, y el versus enseña un mensaje para cada uno:

| Fallo | Cuándo |
|---|---|
| `NoServer` | El juego no tiene servidor de señalización configurado |
| `ServerUnreachable` | No se pudo conectar con el servidor, o cortó la conexión antes de tiempo |
| `WrongCode` | No hay sala con ese código (o ya caducó) |
| `RoomFull` | La sala ya tiene a sus dos jugadores |
| `TimedOut` | La sala caducó esperando al invitado, o los dos no abrieron una ruta en 30 s |
| `NoRoute` | ICE falló: no hay ruta entre las dos redes (sin relevo del servidor, o con uno que no respondió) |
| `Closed` | La conexión se cerró después de abrirse |
| `Refused` | El servidor rechazó la sala: demasiadas salas, demasiadas en poco tiempo desde esta dirección, o un apodo que no acepta |
| `NoRelay` | Solo por relevo está activado y el servidor no dio ningún relevo |

Un aviso de «desconectado» de WebRTC no cierra el enlace: puede volver solo, y el silencio del versus (8 s) decide.

## Por qué WebRTC y libdatachannel

La primera versión usaba UDP directo con la dirección IP en el código de unión: por internet había que abrir un puerto
en el router. WebRTC atraviesa la mayoría de los NAT con STUN (`stun:stun.cloudflare.com:3478`, en
`versus/network.yaml`), cifra con DTLS y da los dos tipos de canal que hacen falta. libdatachannel (MPL-2.0) es una
librería pequeña en C++ con API en C, sin la pila de medios de un navegador, y trae su propio cliente WebSocket para
la señalización. Se usa su API en C (`rtc.h`) porque el proyecto compila sin excepciones.

- **TLS con Mbed TLS.** El port de vcpkg usa OpenSSL, que no compila en la imagen de Linux (le faltan las cabeceras
  del kernel) ni en la compilación cruzada a Windows. `vendors/vcpkg-ports/libdatachannel` es el port de vcpkg con
  `USE_MBEDTLS=ON`, y `vendors/vcpkg-ports/mbedtls` el de Mbed TLS con DTLS-SRTP activado (lo pide libdatachannel).
  Del código de libdatachannel solo cambian dos cosas pequeñas, en parches del port: unos `#include <algorithm>` que
  pide la libc++ de macOS y `ws-ca-certificates.patch` (abajo).
- **Licencias.** libdatachannel y libjuice son MPL-2.0: se pueden enlazar sin cambiar la licencia del proyecto, y los
  ficheros suyos que cambian siguen siendo MPL-2.0 y públicos (los parches del port). El aviso de terceros dice dónde
  está su código y dónde los cambios. usrsctp (BSD-3), plog (MIT), nlohmann-json (MIT) y Mbed TLS (Apache-2.0) entran
  en el mismo aviso. Los textos están en `packages/tooling/package/licenses/` y los junta
  `packages/tooling/package/third_party_notices.py`.

## El certificado del servidor de señalización

El cliente WebSocket comprueba el certificado de un servidor `wss://`: tiene que ser válido para el nombre del
servidor de la URL y venir de una autoridad de confianza. Si no, el socket falla y el versus lo cuenta como
`ServerUnreachable`. Así nadie en medio puede hacerse pasar por el servidor y emparejar mal a los jugadores.

- **Raíces de confianza** (`trustedSignalRoots`, `trusted_roots.hpp`): primero las que trae el juego, las raíces de
  las autoridades con las que Cloudflare firma los certificados del servidor desplegado (Let's Encrypt, Google Trust
  Services, SSL.com y Sectigo, que usa para sus certificados de reserva); luego las del sistema: el fichero de raíces
  de Linux (Debian, Fedora, openSUSE...) o de macOS (`/etc/ssl/cert.pem`) y el almacén `ROOT` de Windows.
- **Por qué raíces y no el certificado del servidor.** El del servidor se renueva cada pocos meses y fijarlo
  rompería el juego en cada renovación; las raíces duran décadas (la primera que caduca, en 2035). Las propias del
  juego hacen que conecte aunque el sistema no las tenga (Windows llena su almacén según las va necesitando); las del
  sistema, que un servidor propio (`--versus-server`) con cualquier certificado público también funcione. Cuando una
  raíz del juego se acerque a su fin, se añade la que la sustituye.
- **Cómo.** libdatachannel con Mbed TLS no tiene las raíces del sistema: sin ellas no puede comprobar nada (y en
  Windows ni lo intenta). `ws-ca-certificates.patch` deja que su API en C reciba las raíces (`caCertificatePemFile`,
  como ya hace su API en C++) y que Windows también compruebe contra ellas. El juego se las da siempre.
- `ws://` (sin TLS) sigue valiendo para un servidor de pruebas local.

## Límites

- Sin los secretos de TURN del servidor no hay relevo: dos redes que no dejan ruta directa (algunos NAT simétricos,
  redes de empresa) acaban en `NoRoute`. Con ellos, el servidor da credenciales de corta vida con cada sala. Solo
  relevos UDP: una red que bloquea todo UDP sigue sin poder conectar.
- El servidor de señalización está desplegado en `wss://dwe-versus-signal.regamelabs.workers.dev`
  (`versus/network.yaml`); `--versus-server` lo cambia al arrancar.

## Tests

`dwe_net_tests` (etiqueta `net`): el canal sobre un enlace limpio y sobre uno malo (latencia, pérdida, duplicados y
desorden), reenvío, silencio y corte, mensajes ajenos y demasiado grandes; el lockstep de dos pares con un 25 % de
pérdida, la repetición y el acuse de las entradas, mensajes de otro combate, los ticks sin entrada, la
desincronización en su tick y los mensajes dañados; los códigos de sala; el cliente de señalización contra un servidor
en memoria con las reglas del de verdad (pareja y reenvío, código que no existe, sala llena, servidor caído, invitado
que se va, `/v1/info`, la lista pública, una sala rechazada, avisos de estado y relevos); las fases y avisos de la sesión
de sala (`room_session_tests.cpp`, también solo por relevo con y sin relevos); y dos `RtcPeerLink` de verdad que se conectan en la misma máquina por ese servidor en memoria (sin red ni
STUN) y hablan por los dos carriles.

El certificado del servidor (`tls_tests.cpp`): un servidor TLS local (el de libdatachannel) con certificados de prueba
sintéticos (`test_certificates.hpp`). Abre con un certificado para su nombre firmado por una raíz de confianza; falla
con uno para otro nombre, con uno firmado por una raíz que el juego no conoce y con uno autofirmado. Con
`DWE_VERSUS_LIVE_SERVER=wss://dwe-versus-signal.regamelabs.workers.dev` (opcional, necesita internet) comprueba el
servidor desplegado: hace una sala con todas las raíces y con solo las del juego, y falla con una raíz ajena.
