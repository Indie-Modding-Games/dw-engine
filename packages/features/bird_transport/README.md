# bird_transport_feature

The bird transport the story opens (call_routine 10): the carrier lists the places the story reached with their price,
the player picks one the money pays for and the story lock leaves open, says yes and is flown there. The first feature
built with `create(Deps)` on the composition (D1); the game reaches it through `BirdTransportPort`. Read
[the composition guide](https://docs.project-folder.com/architecture/composition#features).

## Public files

- `BirdTransportDeps.hpp`: what the feature needs; the sound, the story lock and the species are optional
- `BirdTransportFeature.hpp`: `create(BirdTransportDeps)`, the port and the document's routes
- `BirdTransportOpening.hpp`: what the story's screen opens the talk with
- `BirdTransportPort.hpp`: what the game asks of the transport, and its null object

## Diagram

```mermaid
graph LR
  StorySceneGlue -->|open, update| BirdTransportPort
  BirdTransportFeature -.implements.-> BirdTransportPort
  CommandRouter -->|bird_action, open_menu| BirdTransportController
  BirdTransportController --> BirdTransportService --> BirdTransport[session::BirdTransport]
  BirdTransportController --> BirdTransportPresenter -->|bird.* settings| Ui
```

Build and test only this package: `packages/tooling/dev.sh test --filter bird_transport_feature`.
