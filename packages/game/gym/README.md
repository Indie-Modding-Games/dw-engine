# gym

The town gym: the choreography of each training course, the roulette that rates a session, the stats box that counts
its gains and what a session gives, stepped in whole frames of the original with no screen. The app plays it through
the course ports. Read [modules/game/gym](https://docs.project-folder.com/modules/game/gym).

## Public files

- `GrowingBox.hpp`: a box that opens and closes growing from its middle
- `GymBrainLearning.hpp`: what a brains session's gain crossed and the orders it teaches
- `GymCourseFlow.hpp`: `CourseRun`, one run of a course from the walk in to the walk out
- `GymCoursePorts.hpp`: what a course asks of the app (actors, partner, sound, boxes)
- `GymCourseTypes.hpp`: a session's award and who a course moves
- `GymRules.hpp`: the ruleset section with the gym's choreography
- `SessionRecorder.hpp`: the partner's position each frame of a session
- `SlotMachine.hpp`: the roulette over a course and its hidden assist
- `SlotReels.hpp`: the roulette's three reels
- `StatCountup.hpp`: the stats box that counts a session's gains
- `TrainingHud.hpp`: the boxes over a session

## Diagram

```mermaid
graph LR
  App -->|frame| CourseRun
  CourseRun -->|steps| CourseSteps[course/]
  CourseRun --> GymRules
  CourseRun --> TrainingHud --> SlotMachine --> SlotReels
  TrainingHud --> StatCountup --> GrowingBox
  CourseRun -->|ports| GymCoursePorts --> App
  CourseRun --> SessionRecorder
```

Build and test only this package: `packages/tooling/dev.sh test --filter gym`.
