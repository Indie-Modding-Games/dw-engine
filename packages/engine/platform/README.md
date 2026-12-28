# platform

The window, the events and the controllers: it turns the system's events into its own types, so the rest of the engine
does not see the platform library. Depends on `core` (`base` layer, target `dwe::platform`). Documentation:
[modules/engine/platform](https://docs.project-folder.com/modules/engine/platform).

## Public files

- `BackgroundWatch.hpp`: runs a handler when the system sends the app to the background or ends it
- `Platform.hpp`: `Platform`: events, gamepads, rumble, time and virtual gamepads
- `PlatformAppFolders.hpp`: the Android app's own folders
- `PlatformCursor.hpp`: `ColorCursor`, the skin's pointer instead of the system's arrow
- `PlatformEvents.hpp`: the engine's own event types
- `PlatformFileCopy.hpp`: `copyToFile`, also from an Android content address
- `PlatformLocale.hpp`: `systemLanguage`, the language of the system's locale
- `PlatformMemory.hpp`: how much memory the system has and the game holds, and freed blocks given back to it
- `PlatformProcess.hpp`: runs a program and captures its output
- `PlatformWindow.hpp`: `Window`, the window the renderer draws into

## Diagram

```mermaid
graph LR
  SDL --> Platform -->|Event| InputState
  Platform --> ColorCursor
  Window -->|surface| Renderer
```

## Build

```sh
packages/tooling/dev.sh build --filter platform
packages/tooling/dev.sh test --filter platform       # its tests (ctest label platform)
packages/tooling/dev.sh test --filter ...platform    # and those of everything that depends on it
```
