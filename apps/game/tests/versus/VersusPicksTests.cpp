// The versus picks and battles on both machines: partners, entrances, arena, score and the command
// ring.

#include <doctest/doctest.h>

#include "VersusFlowSupport.hpp"

using namespace dwe::app::test::versus_flow;

TEST_CASE("vs_select.c: a partner is picked once and a save needs one per battle") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{20}}, 7};
  Player host{packs, network, 0, hostPartners()};
  // The guest's save has two registered partners: too few for a series of three.
  Player guest{packs,
               network,
               1,
               {registered("x", "second_kind", 500, 60), registered("y", "first_kind", 250, 100)}};
  connect(network, host, guest);

  guest.flow->act("pick:1");
  CHECK(guest.flow->view() == View::SavePick);
  CHECK(text(*guest.flow, "versus.save.1.player") == "player");

  host.flow->act("pick:1");
  REQUIRE(host.flow->view() == View::Lineup);
  host.flow->act("pick:2");
  host.flow->act("pick:2");
  CHECK(number(*host.flow, "versus.picks") == 1);
  const dwe::screens::ScreenSettings settings = host.flow->settings();
  const dwe::ui::UiValue* picked = valueOf(settings, "versus.partner.2.picked");
  REQUIRE(picked != nullptr);
  CHECK(std::get<bool>(*picked));
  // Back takes the last pick off.
  host.flow->act("cancel");
  CHECK(number(*host.flow, "versus.picks") == 0);
  CHECK(host.flow->view() == View::Lineup);
}

TEST_CASE("vs_scene.c: VS_initializeVS: both machines show and ready each battle alike") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{40}, .jitter = Millis{30}, .lossPercent = 5}, 3};
  RecordingView hostView;
  RecordingView guestView;
  Player host{packs, network, 0, hostPartners(), &hostView};
  Player guest{packs, network, 1, guestPartners(), &guestView};
  connect(network, host, guest);
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});

  play(network, host, guest, 60 * 60 * 20,
       [&] { return host.flow->view() == View::Result && guest.flow->view() == View::Result; });
  INFO("host error: " << text(*host.flow, "versus.error_key"));
  INFO("guest error: " << text(*guest.flow, "versus.error_key"));
  // The readied battles stay in step: no checksum tells them apart.
  REQUIRE(host.flow->view() == View::Result);
  REQUIRE(guest.flow->view() == View::Result);
  CHECK(number(*host.flow, "versus.wins.0") == number(*guest.flow, "versus.wins.0"));
  CHECK(number(*host.flow, "versus.wins.1") == number(*guest.flow, "versus.wins.1"));
  // Each battle is readied before its first frame (BATTLE_FRAME_COUNT starts at 1), once on each
  // machine.
  CHECK(hostView.startFrames == std::vector<std::int64_t>{1, 1, 1});
  CHECK(guestView.startFrames == std::vector<std::int64_t>{1, 1, 1});
  CHECK(hostView.frames > 0);
  CHECK(hostView.framesOfOthers == 0);
  // The last score screen ends what the view shows, once.
  CHECK(hostView.overs == 1);
  host.flow->act("confirm");
  CHECK(host.flow->view() == View::Menu);
  CHECK(hostView.overs == 1);
  CHECK(hostView.shown == nullptr);
}

TEST_CASE("vs_select.c: the host's arena and each battle's entrance and score, on both machines") {
  const TestPacks packs;
  LoopbackNetwork network{{.latency = Millis{40}, .jitter = Millis{30}, .lossPercent = 5}, 3};
  RecordingView hostView;
  RecordingView guestView;
  hostView.presentFor = 90;
  guestView.presentFor = 20;
  Player host{packs, network, 0, hostPartners(), &hostView};
  Player guest{packs, network, 1, guestPartners(), &guestView};
  // VS__tickSelectMap: left from the first arena goes round to the last.
  connect(network, host, guest, 1);
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});

  play(network, host, guest, 60 * 60 * 30,
       [&] { return host.flow->view() == View::Result && guest.flow->view() == View::Result; });
  INFO("host error: " << text(*host.flow, "versus.error_key"));
  INFO("guest error: " << text(*guest.flow, "versus.error_key"));
  REQUIRE(host.flow->view() == View::Result);
  REQUIRE(guest.flow->view() == View::Result);
  // Both fight on the host's pick, the third arena, for the whole series.
  CHECK(hostView.arenas == std::vector<std::int32_t>{2, 2, 2, 2});
  CHECK(guestView.arenas == hostView.arenas);
  // The score before the first battle, after each and after the last
  // (vs_scene.c: VS_playVersusIntroSequence).
  CHECK(hostView.scores == 4);
  CHECK(guestView.scores == 4);
  // Each machine holds its battles while it presents, however long, and they stay in step.
  CHECK(hostView.framesWhilePresenting == 0);
  CHECK(guestView.framesWhilePresenting == 0);
  CHECK(number(*host.flow, "versus.wins.0") == number(*guest.flow, "versus.wins.0"));
  CHECK(number(*host.flow, "versus.wins.1") == number(*guest.flow, "versus.wins.1"));
}

TEST_CASE("vs_combat.c: VS__tickInput: left and right go round the commands past the finisher") {
  const TestPacks packs;
  LoopbackNetwork network{{}, 3};
  Player host{packs, network, 0, hostPartners()};
  Player guest{packs, network, 1, guestPartners()};
  connect(network, host, guest);
  pickLineup(host, {0, 1, 2});
  pickLineup(guest, {1, 0, 2});
  play(network, host, guest, 600,
       [&] { return host.flow->view() == View::Match && guest.flow->view() == View::Match; });
  REQUIRE(host.flow->view() == View::Match);
  const double count = number(*host.flow, "versus.f.0.menu");
  REQUIRE(count > 2);
  // Right lowers the hovered index, down to 1 and round to the last; the finisher (0) is never
  // hovered.
  host.flow->act("right");
  CHECK(number(*host.flow, "versus.f.0.hover") == count - 2);
  for (int step = 0; step < static_cast<int>(count) - 2; ++step) {
    host.flow->act("right");
  }
  CHECK(number(*host.flow, "versus.f.0.hover") == count - 1);
  host.flow->act("left");
  CHECK(number(*host.flow, "versus.f.0.hover") == 1);
}
