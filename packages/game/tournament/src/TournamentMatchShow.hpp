#pragma once

// What a cup's match shows around the fight (std/std_main.c, std_effect.c, std_hud.c): the intro
// that runs each fighter in under a chasing camera with its stats (STD_runIntro), the arena's
// cameras while it fights (STD_tickVSPhase, STD_tickBattle), the camera that circles the partner as
// the match ends (STD_startCameraIntro), the time-up notice with the damage each side dealt
// (STD_tickBattleResultScreen, STD_addTimeoutWindow) and the 3D letters of a won, lost or drawn
// match (STD_addWinScene, STD_addLoseScene, STD_addVersusModelScene). Pure state, one tick per
// frame of the original (20 a second); the app draws it. Points are the original's axes and units
// (y down), angles 4096 a turn.

#include "show/EndCamera.hpp"
#include "show/LetterScene.hpp"
#include "show/MatchCamera.hpp"
#include "show/MatchIntro.hpp"
#include "show/MatchLetters.hpp"
#include "show/ShowTypes.hpp"
#include "show/TimeUpNotice.hpp"
#include "show/VersusScoreShow.hpp"
#include "show/VersusWinLetters.hpp"
