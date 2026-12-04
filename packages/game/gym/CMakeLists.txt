dwe_add_module(gym
    LAYER game
    SOURCES
        src/GymBrainLearning.cpp
        src/course_brain.cpp
        src/course_defense.cpp
        src/GymCourseFlow.cpp
        src/course_guard.cpp
        src/course_mp.cpp
        src/course_offense.cpp
        src/course_speed.cpp
        src/SlotMachine.cpp
        src/GrowingBox.cpp
        src/GymRules.cpp
        src/StatCountup.cpp
    DEPS core assets ruleset)
