dwe_add_module(gym
    LAYER game
    SOURCES
        src/GrowingBox.cpp
        src/GymBrainLearning.cpp
        src/GymCourseFlow.cpp
        src/GymRules.cpp
        src/rules/CourseDetailReaders.cpp
        src/rules/GymYamlReaders.cpp
        src/SessionRecorder.cpp
        src/SlotMachine.cpp
        src/SlotReels.cpp
        src/StatCountup.cpp
        src/TrainingHud.cpp
        src/course/BrainFrame.cpp
        src/course/CourseSteps.cpp
        src/course/DefenseFrame.cpp
        src/course/GuardFrames.cpp
        src/course/HpFrame.cpp
        src/course/MpFrame.cpp
        src/course/OffenseFrame.cpp
        src/course/SpeedFrame.cpp
    DEPS core assets ruleset)
