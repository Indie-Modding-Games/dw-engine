# shaders

Slang modules shared by all the engine's shaders; each module has its own shaders in
`<module>/shaders/` and compiles them with `dwe_add_shaders` ([ADR 0018](../adr/0018-slang-shaders-with-vcpkg.md)).

- `dwe/bindless.slang` (`import dwe.bindless;`): the texture table and the samplers of the global set
  ([ADR 0019](../adr/0019-bindless-descriptors.md)) and `sampleTexture`.

Memory behind a device address is read flat: a matrix as its four columns (as glm writes them, `matrixOf` in
`skinned_model.slang`), structs without arrays, and the addresses as plain `uint64_t` in the push constants, cast where
they are read. The shader compiler of a Mali phone driver crashed on the SPIR-V that Slang writes for a `float4x4` or
an array behind a typed pointer. The devices must offer `shaderInt64` (`system_check.cpp`).
