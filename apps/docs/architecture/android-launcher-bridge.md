# Android: one app, the launcher and the engine

This page described the one-app Android build: the launcher and the engine in one APK, where the data lives, how the
launcher writes the content and runs `dwx`, and how it hands off to the game.

The launcher's side moved to [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher): see [docs/android-bridge.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/android-bridge.md). The
game's Android build and the game bundle the APK carries moved to [dw-android](https://github.com/Indie-Modding-Games/dw-android); the engine's
Android code stays here: [Android](android.md).
