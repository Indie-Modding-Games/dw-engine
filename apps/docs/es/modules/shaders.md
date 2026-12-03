# shaders

Módulos de Slang que comparten todos los shaders del motor; cada módulo tiene sus propios shaders en
`<módulo>/shaders/` y los compila con `dwe_add_shaders` ([ADR 0018](../adr/0018-slang-shaders-with-vcpkg.md)).

- `dwe/bindless.slang` (`import dwe.bindless;`): la tabla de texturas y los samplers del set global
  ([ADR 0019](../adr/0019-bindless-descriptors.md)) y `sampleTexture`.

La memoria detrás de una dirección de dispositivo se lee plana: una matriz como sus cuatro columnas (como las escribe
glm, `matrixOf` en `skinned_model.slang`), structs sin arrays, y las direcciones como `uint64_t` sin tipo en los push
constants, convertidas donde se leen. El compilador de shaders del driver Mali de un teléfono se caía con el SPIR-V que
Slang escribe para un `float4x4` o un array detrás de un puntero con tipo. Los dispositivos deben ofrecer `shaderInt64`
(`system_check.cpp`).
