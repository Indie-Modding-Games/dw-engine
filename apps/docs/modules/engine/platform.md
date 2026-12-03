# platform

Window, events and gamepads on SDL3 ([ADR 0003](../../adr/0003-vulkan-and-sdl3.md)). It translates SDL events into its own types (`dwe::platform::Event`), so the rest of the engine does not see SDL.
`Window::setTextInput` turns on the window's text input; while it is on, what the
keyboard types arrives as `TextTyped` (UTF-8, according to the keyboard layout, not its keys). The game turns it on only
while a name box is open.

`process.hpp` runs other programs (`runProcess`: without a shell, with its standard output collected and its errors going to those
of the calling program) and says where the running executable is (`executableFolder`) and what a program is called
on the system (`executableFileName`). They do not need a `Platform`. The game uses it to ask `dwx` for the disc
image of the development assets.

`ChildProcess` reads a program's standard output and error together, a line at a time, without waiting, and ends
and waits for the program when it goes. The system part is a `ProcessBackend` (`src/process/`): SDL's processes on
the desktop systems (`process_sdl.cpp`) and `posix_spawn` with a pipe on Android (`posix/process_posix.cpp`), where SDL
has no process support; the module's CMake list builds one of them. A program ended by a signal leaves 128 plus the
signal's number, and one whose status cannot be read leaves -1, never a success.

Android has no executable of its own: `executableFolder` is the native library folder (found with `dladdr`), the only
place an app may run a program from, so the programs it ships are named as libraries (`packagedProgramFileName`:
`lib<name>.so`). `androidFilesFolder` (`app_folders.hpp`) is the app's internal storage, where the APK's activity
copies the team's packs. `copyToFile` (`file_copy.hpp`) copies a path, or on Android the `content://` address the
file picker gives, through SDL's streams. That glue lives in `src/android/`, and the desktop's in `src/desktop/`.

On Windows, each program of the project (and each test executable) has embedded the manifest
`packages/tooling/cmake/windows/utf8.manifest` (`dwe_use_utf8` in `packages/tooling/cmake/DweModule.cmake`), which asks for UTF-8 as the code page.
This way `argv`, paths made of `std::string` and the CRT's file functions work in UTF-8 as on Linux, and a
path under `%APPDATA%` with a user name outside the ANSI page works. **It needs Windows 10 1903 or
later**; on an earlier one the manifest is ignored. The test "on Windows a program's char strings are UTF-8" checks it
in the Windows CI.
