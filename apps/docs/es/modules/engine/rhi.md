# rhi

El único módulo que habla con Vulkan: 1.3 como mínimo, 1.4 cuando el controlador lo tiene
([ADR 0003](../../adr/0003-vulkan-and-sdl3.md)). Ver [render.md](../../architecture/render.md) para el conjunto.

- `Device`: GPU, cola, swapchain y frames con dynamic rendering (dos en vuelo; `Frame::slot` dice cuál). El
  swapchain se reconstruye solo al cambiar el tamaño de la ventana. Lo que se suelta mientras la GPU aún puede usarlo
  pasa por `Device::destroyLater`, que lo destruye cuando terminan los frames que pueden usarlo. Lleva el asignador de
  memoria (VMA).
- `Buffer`: memoria de GPU (rellenada con una subida que espera, `createWithData`) o del host (escrita directamente,
  `createMapped`), con dirección de GPU.
- `Image`: imágenes 2D muestreadas, de color o de profundidad; `createTexture` sube RGBA de 8 bits y `write` reemplaza
  una región, esperando a la GPU. Sin esperar: `ImageDesc::initialize = false` y `CommandList::initializeImage` /
  `writeImage` dentro del frame. `bestDepthFormat` elige el formato de profundidad. `ImageDesc::mipmapped` da la
  cadena de mips entera (`mipLevelCount`), que cada escritura rehace con blits; `ImageDesc::samples` hace targets
  multimuestreados y `maxSampleCount` dice cuántas muestras acepta la GPU.
- `BindlessTable`: el único set de descriptores del motor (texturas por índice y generación, `TextureId`, y cuatro
  samplers fijos)
  y el único pipeline layout (ese set y 128 bytes de push constants) ([ADR 0019](../../adr/0019-bindless-descriptors.md)).
- `GraphicsPipeline`: pipelines gráficos desde una `GraphicsPipelineDesc` (SPIR-V con los dos entry points, vértices,
  topología, cull, profundidad, mezcla, formatos). `validate` comprueba la descripción sin GPU. Con
  `GraphicsPipelineDesc::multisampled` (2, 4 u 8) el pipeline lleva además una variante para un pase con esas
  muestras: `CommandList::bindPipeline` usa la que corresponde al pase (`RenderingDesc::samples`), y
  `ColorAttachment::resolve` promedia el target multimuestreado en otra imagen al final del pase.
- `UploadRing`: memoria por frame para datos que cambian cada frame (huesos, vértices de UI) y para las subidas de
  texturas; solo se asigna entre `beginFrame` y `endFrame`.
- `CommandList`: grabación de un frame (pases, subidas a imágenes, pipelines, viewport, scissor recortado al target,
  push constants, buffers, draws).
- `Texture`: sube a la GPU una imagen con su cadena de mipmaps, en RGBA de 8 bits o en BC7 (hoy, el visor de assets
  del overlay); `rhi::supportsBc7(device)` dice si la GPU muestrea BC7.

**Ruta de Vulkan** (`vulkan_path.hpp`). `Device::create` elige una de tres rutas y la escribe en el log con las
versiones que vio, por ejemplo `vulkan: Vulkan 1.4 path (host image copy on; device 1.4.318, loader 1.4.341)`:

- **Vulkan 1.4**: el loader y la GPU elegida informan 1.4. La instancia pide 1.4 y el dispositivo activa las
  características de 1.4 que usa, después de consultar `VkPhysicalDeviceVulkan14Features` (no se da nada por hecho).
  Hoy es la **copia de imágenes desde el host**: `Image::createTexture` (sin mips) y `Texture::create` llenan una
  imagen nueva desde la CPU con `vkTransitionImageLayout` + `vkCopyMemoryToImage`, directo a
  `SHADER_READ_ONLY_OPTIMAL`, sin buffer de staging, sin command buffer y sin esperar a la cola. Solo se usa cuando la
  característica está activa, el controlador lista ese layout entre los destinos de la copia desde el host, el formato
  tiene `HOST_IMAGE_TRANSFER` y el controlador dice que la copia desde el host no hace más lento el muestreo
  (`VkHostImageCopyDevicePerformanceQuery::optimalDeviceAccess`) y el uso `HOST_TRANSFER` deja la imagen en todos los
  heaps locales del dispositivo que podría usar sin él (`vkGetDeviceImageMemoryRequirements` con y sin ese uso; los
  controladores sin `identicalMemoryTypeRequirements`, como el de NVIDIA, mandan esas imágenes a la RAM del sistema o
  a la ventana BAR pequeña, y entonces el formato sale en el log como `host image copy off`). Se decide una vez por
  formato y uso. Las funciones se cargan con `vkGetDeviceProcAddr`, así que un loader viejo no impide que el juego
  arranque. Si no, esa imagen va por la subida de 1.3, y también todas las siguientes de ese formato y uso cuando una
  no se pudo crear para la copia desde el host (lo avisa un warning). Las escrituras
  en imágenes que los frames aún pueden usar (`Image::write`, `CommandList::writeImage`) siguen en la GPU con sus
  barreras. No se usan push descriptors ni maintenance5/6: el renderer tiene un único set bindless y ningún
  descriptor por draw, y solo añadirían una segunda rama sin quitar código.
- **Vulkan 1.3**: el loader o la GPU se quedan en 1.3, o `--vulkan13` (`DeviceDesc::forceVulkan13`) la pide para
  depurar o comparar. La instancia pide entonces 1.3 y no se consulta nada de 1.4.
- **Vulkan 1.2 compatible**: `--compatible`, o el respaldo de abajo. La instancia pide 1.2, así que toda GPU, también
  una 1.4, corre como una 1.2: los drivers y la capa de validación ven exactamente lo que vería una tarjeta antigua.
  El renderizado dinámico y synchronization2 vienen de sus extensiones, y sus puntos de entrada
  (`vkCmdBeginRenderingKHR`, `vkCmdPipelineBarrier2KHR`, `vkQueueSubmit2KHR`...) se cargan con `vkGetDeviceProcAddr`
  (`Sync2Calls`, propiedad del dispositivo): un driver estricto no da puntos de entrada del núcleo 1.3 a un dispositivo 1.2. Las cadenas de
  mipmaps se copian con el `vkCmdBlitImage` de 1.0, que tienen todas las rutas.

**Respaldo.** Cuando una ruta no consigue crear el dispositivo (ninguna GPU pasa su selección, falla `vkCreateDevice` o
la swapchain), `Device::create` prueba la siguiente en la misma llamada y escribe en el log por qué: 1.4, luego 1.3,
luego 1.2 compatible (`nextVulkanAttempt`). Una GPU que funciona se queda en su primera ruta, así que para ella no
cambia nada. Si ninguna funciona, el juego sale con el código 114, que el lanzador lee como «este paso gráfico no
arranca aquí» ([lanzador](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/es/launcher.md#requisitos-del-equipo)). `--check-system` sigue la misma cadena e imprime
`floor=1.2` cuando solo pasó el mínimo compatible.

`chooseVulkanPath` y `nextVulkanAttempt` son funciones puras (versiones y bits de características de entrada, ruta de
salida) con sus tests en `tests/vulkan_path_test.cpp`. `Device::vulkanPath` dice cuál corre, y el informe gráfico la añade a la línea del
controlador. `NativeHandles::apiVersion` y VMA reciben la versión de la ruta.

`LinearAllocator` y `SlotAllocator` son la contabilidad de CPU del anillo y de la tabla; sus tests no necesitan GPU.

**Informe gráfico** (`gpu_report.hpp`). Un registro de todo el proceso con la GPU, su driver, la actividad en curso y
las últimas 12 llamadas a Vulkan (`gpuCheck`). Una llamada que falla lo escribe en el log, y los manejadores de cierre
del juego lo imprimen en stderr cuando el juego muere por una excepción no atrapada o una señal fatal. Dos rastros
opcionales se activan cuando la GPU los tiene, casi sin coste, y el log dice cuáles (`gpu report: device fault details
on, GPU markers off`):

- `VK_EXT_device_fault`: cuando se pierde el dispositivo, se añaden al informe la descripción del driver, los rangos de
  direcciones del fallo y sus registros del fabricante.
- `VK_AMD_buffer_marker`: la GPU escribe una marca tras cada pasada, escritura de imagen, subida y presentación, así que
  el informe nombra el último trabajo que terminó y el primero al que nunca llegó (`frame markers: last finished #… ;
  first unfinished #…`).

Tras un `VK_ERROR_DEVICE_LOST` ya nada espera a la GPU (`Device::lost`): `beginFrame` no da fotograma, y `waitIdle` y
las subidas vuelven al momento. El juego se cierra entonces sin guardar, con el código de salida 113.

## Swapchain

`Swapchain` (`src/swapchain/`) tiene la swapchain, sus vistas y un semáforo de render terminado por imagen. Cuando el
driver no puede hacer una nueva a partir de la vieja (`VK_ERROR_NATIVE_WINDOW_IN_USE_KHR` de Android, que se repetiría
en cada frame), suelta la vieja y hace una desde cero. Lo que un `VkResult` de acquire o present le pide al dispositivo
(saltar el frame, rehacer la swapchain, rehacer la superficie, informar del fallo) es una tabla en
`swapchain_results.cpp`, y en qué se diferencian los sistemas son datos en `swapchain_platform.hpp`:

- Android responde `SUBOPTIMAL` a cada frame de una swapchain cuya pre-transformación no es la de la superficie (un
  teléfono en horizontal), y rehacerla no cambia nada, así que solo el escritorio la rehace por eso.
- Android le quita la superficie a la ventana mientras la app está en segundo plano: una swapchain que no se puede
  hacer, o `VK_ERROR_SURFACE_LOST_KHR`, rehace la superficie en el frame siguiente; hasta entonces se saltan frames.
- El renderer dibuja derecho y el compositor de Android gira la imagen, así que la swapchain tiene la
  pre-transformación identidad (vk-bootstrap tomaría el giro de 90° de la superficie), y como la superficie da su
  tamaño en la orientación del panel, las imágenes se rehacen al tamaño de la ventana cuando cabe.
