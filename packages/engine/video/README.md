# video

The game's movies: it reads frame by frame the video that `dwx extract` leaves and gives the image that is due.
Depends on `assets`, `core` (`systems` layer, target `dwe::video`). Documentation:
[modules/engine/video](https://indie-modding-games.github.io/dw-engine/modules/engine/video).

## Public files

- `Av1Reader.hpp`: `Av1Reader`, a cooked movie's AV1 video frame by frame
- `MoviePlayer.hpp`: `MoviePlayer`, the image of a movie that is due
- `VideoPicture.hpp`: a decoded 4:2:0 picture
- `Y4mReader.hpp`: a YUV4MPEG2 stream frame by frame, and its size and frame-rate parameters

## Diagram

```mermaid
graph LR
  MoviePlayer --> Av1Reader
  MoviePlayer --> Y4mReader
  Av1Reader --> VideoPicture
  Game -->|due image| MoviePlayer
```

## Build

```sh
packages/tooling/dev.sh build --filter video
packages/tooling/dev.sh test --filter video       # its tests (ctest label video)
packages/tooling/dev.sh test --filter ...video    # and those of everything that depends on it
```
