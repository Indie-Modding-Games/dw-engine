#include <ActionMap.hpp>
#include <AssetsImage.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <InputKeys.hpp>
#include <InputState.hpp>
#include <LocalizationCatalog.hpp>
#include <Ui.hpp>
#include <UiAddon.hpp>
#include <UiContractEntry.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "UiTestFixture.hpp"
#include "bitmap_font_fixture.hpp"

namespace dwe::ui::uitest {

TEST_CASE("documents show the texts of the player's language and follow a change at run time") {
  Content content;
  content.add("text/en/main.yaml", "map_names.0001: \"File City <A>\"\n");
  content.add("text/es/main.yaml", "map_names.0001: Ciudad Archivo\n");
  content.add("ui/said/document.rml", R"rml(<rml><head><script>
function on_show(document) document:get("said"):set_text(t("pause_menu.ui_scale.value", {percent = 150})) end
function on_language(document)
	on_show(document)
	ui.send("languages", table.concat(ui.languages(), ","))
end
function unknown() ui.send(t("nobody.has.this")) end
</script></head><body><p id="label" text-key="common.yes"></p><p id="said"></p></body></rml>)rml");
  VirtualFileSystem& files = content.mount();
  localization::Catalog texts = catalogIn(files, "es");
  auto ui = createUi(files, texts);
  loadDocuments(*ui, {"said", "hud", "pause_menu", "main_menu"});
  ui->setSetting("ui_scale", 1.0);
  ui->show("main_menu");
  ui->show("said");
  ui->show("hud");
  ui->show("pause_menu", true);
  MinimapGrid grid{
      .columns = 2, .rows = 2, .cells = {}, .cellSize = 100.0F, .originX = 0.0F, .originZ = 0.0F};
  grid.cells.assign(4, MinimapCell::Walkable);
  ui->setMinimap(grid, "main.map_names.0001");
  ui->update();
  CHECK(ui->elementText("said", "label") == "Sí");
  CHECK(ui->elementText("said", "said") == "150 %");
  CHECK(ui->elementText("hud", "minimap-name") == "Ciudad Archivo");
  CHECK(ui->elementText("pause_menu", "title") == "Pausa");
  CHECK(ui->elementText("pause_menu", "prompt-confirm").contains(">Espacio<"));

  REQUIRE(texts.setLanguage("en"));
  ui->refreshTexts();
  ui->update();
  CHECK(ui->elementText("said", "label") == "Yes");
  CHECK(ui->elementText("said", "said") == "150%");
  CHECK(ui->elementText("hud", "minimap-name") == "File City &lt;A&gt;");
  CHECK(ui->elementText("pause_menu", "title") == "Pause");
  CHECK(ui->elementText("pause_menu", "prompt-confirm").contains(">Space<"));
  CHECK(ui->elementText("main_menu", "prompt-confirm").contains(">Space<"));
  CHECK(ui->elementText("main_menu", "options") == "Options");
  const auto commands = ui->takeCommands();
  REQUIRE(commands.size() == 1);
  CHECK(commands[0].name == "languages");
  CHECK(
      commands[0].value ==
      UiValue{std::string{
          "ca,da,de,el,en,es,fi,fil,fr,id,it,ja,ko,ms,nb,nl,pl,pt,pt_pt,ru,sr,sv,tr,uk,vi,zh,zh_hant"}});

  // A key no table has shows as itself, so the missing text is easy to spot.
  REQUIRE(ui->callScript("said", "unknown"));
  CHECK(commandNames(*ui) == std::vector<std::string>{"nobody.has.this"});
  // A map without a name shows none.
  ui->setMinimap(grid, "");
  ui->update();
  CHECK(ui->elementText("hud", "minimap-name").empty());
}

TEST_CASE("the field status writes its labels, time and date again in the new language") {
  Content content;
  VirtualFileSystem& files = content.mount();
  localization::Catalog texts = catalogIn(files, "es");
  auto ui = createUi(files, texts);
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->show("hud");
  ui->setSetting("hud.meter.0.label", std::string{"partner_menu.happiness"});
  ui->setSetting("hud.need.0.label", std::string{"hud.need.hunger"});
  ui->setSetting("hud.clock.day", 3.0);
  ui->setSetting("hud.clock.year", 1.0);
  bumpFieldRevision(*ui);
  CHECK(ui->elementText("hud", "field-meter-0-label") == "Felicidad");
  CHECK(ui->elementText("hud", "field-need-0") == "Hambre");
  CHECK(ui->elementText("hud", "field-date") == "Día 3, año 1");

  // No new revision: the language change alone writes them again.
  REQUIRE(texts.setLanguage("en"));
  ui->refreshTexts();
  ui->update();
  CHECK(ui->elementText("hud", "field-meter-0-label") == "Happiness");
  CHECK(ui->elementText("hud", "field-need-0") == "Hunger");
  CHECK(ui->elementText("hud", "field-date") == "Day 3, Year 1");
}

TEST_CASE(
    "the HUD shows the map change's map name in the middle of the screen, in the player's language") {
  Content content;
  content.add("text/en/main.yaml", "map_names.0002: Native Forest\n");
  content.add("text/es/main.yaml", "map_names.0002: Bosque Nativo\n");
  VirtualFileSystem& files = content.mount();
  localization::Catalog texts = catalogIn(files, "en");
  auto ui = createUi(files, texts);
  REQUIRE(ui->loadDocument("hud", idOf("ui/hud/document")));
  ui->setSetting("map_title_key", std::string{});
  ui->show("hud");
  ui->update();
  CHECK(ui->elementText("hud", "map-title").empty());

  ui->setSetting("map_title_key", std::string{"main.map_names.0002"});
  ui->setSetting("screen_fade", 0.75);
  ui->update();
  CHECK(ui->elementText("hud", "map-title") == "Native Forest");
  const auto title = ui->elementCenter("hud", "map-title");
  REQUIRE(title.has_value());
  const Ui::Point titleAt = title.value_or(Ui::Point{});
  CHECK(titleAt.x == doctest::Approx(640.0).epsilon(0.01));
  CHECK(titleAt.y == doctest::Approx(360.0).epsilon(0.01));

  REQUIRE(texts.setLanguage("es"));
  ui->refreshTexts();
  ui->update();
  CHECK(ui->elementText("hud", "map-title") == "Bosque Nativo");

  ui->setSetting("map_title_key", std::string{});
  ui->update();
  CHECK(ui->elementText("hud", "map-title").empty());
}

namespace {

// Samples at the left edge, at a size the fixture font draws three times larger (33 px over
// 11-pixel cells). They name the original-look families as the original look's sheets do: without
// the disc the game starts in the modern look, which writes the class in its own font.
std::string lookDocument(std::string_view samples) {
  return std::format(R"rml(<rml>
<head>
	<link type="text/rcss" href="/ui/common/base.rcss"/>
	<style>
		div {{ position: absolute; left: 0; font-size: 33px; }}
		body .original-look {{ font-family: original-look; }}
		body .original-look.original-dialogue {{ font-family: original-look-dialogue; }}
	</style>
</head>
<body>
{}</body>
</rml>)rml",
                     samples);
}

// Three samples with the original look: all in the bitmap font, with a character it lacks, and with
// its glyph that has no ASCII equivalent.
constexpr std::string_view OriginalLookSamples =
    R"rml(	<div id="bitmap" class="original-look" style="top: 0;">AB</div>
	<div id="missing" class="original-look" style="top: 50px;">AñB</div>
	<div id="symbol" class="original-look" style="top: 100px;">A○B</div>
)rml";

// The width of a sample: it sits at the left edge, so its centre is half of it.
float widthOf(const Ui& ui, std::string_view sample) {
  const auto center = ui.elementCenter("look", sample);
  REQUIRE(center.has_value());
  return 2.0F * center.value_or(Ui::Point{}).x;
}

// The fixture's bitmap font as the original font, and a document of samples named look.
void addFixtureFont(Content& content, std::string_view meta = fixture::Meta,
                    std::string_view samples = OriginalLookSamples) {
  auto png = assets::encodePng(fixture::atlas());
  REQUIRE(png.has_value());
  content.add("font/main.png",
              std::string_view{reinterpret_cast<const char*>(png->data()), png->size()});
  content.add("font/main_meta.yaml", meta);
  content.add("ui/look/document.rml", lookDocument(samples));
}

} // namespace

TEST_CASE("original look text draws with the font the player picks, at once") {
  Content content;
  addFixtureFont(content);
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("look", idOf("ui/look/document")));
  ui->show("look");
  ui->update();
  // The game pack's default is the original's bitmap font.
  CHECK(ui->textFont() == TextFont::Original);
  ui->setTextFont(TextFont::Modern);
  ui->update();
  const float modern = widthOf(*ui, "bitmap");
  CHECK(modern > 0.0F);

  ui->setTextFont(TextFont::Original);
  ui->update();
  CHECK(ui->textFont() == TextFont::Original);
  // Original draws the game pack's proportional font: its A and B advance 7 pixels each.
  CHECK(widthOf(*ui, "bitmap") == doctest::Approx(42.0F));

  ui->setTextFont(TextFont::Classic);
  ui->update();
  CHECK(ui->textFont() == TextFont::Classic);
  // The fixture's A and B advance 3 and 4 pixels, three times larger; ○'s 6 are trimmed to 4, as
  // its ink is one column wide (MaxBlankAfterInk).
  CHECK(widthOf(*ui, "bitmap") == doctest::Approx(21.0F));
  CHECK(widthOf(*ui, "symbol") == doctest::Approx(33.0F));
  // ñ is not in the bitmap font: the modern font draws it between the bitmap's A and B.
  CHECK(widthOf(*ui, "missing") > 21.0F);

  ui->setTextFont(TextFont::Modern);
  ui->update();
  CHECK(widthOf(*ui, "bitmap") == doctest::Approx(modern));
}

TEST_CASE("in the script's textboxes a space advances as far as the glyph before it") {
  // The fixture font with a space 2 pixels wide.
  const std::string meta = std::string{fixture::Meta} + R"yaml(- index: 3
  sjis: "8140"
  character: "　"
  ascii: " "
  x: 12
  y: 0
  width: 2
)yaml";
  Content content;
  addFixtureFont(content, meta,
                 R"rml(	<div id="menu-b" class="original-look" style="top: 0;">B A</div>
	<div id="dialogue-b" class="original-look original-dialogue" style="top: 50px;">B A</div>
	<div id="dialogue-a" class="original-look original-dialogue" style="top: 100px;">A B</div>
)rml");
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("look", idOf("ui/look/document")));
  ui->show("look");
  ui->update();
  REQUIRE(ui->textFont() == TextFont::Original);
  // The proportional font's space keeps its 4 pixels in a textbox too (B and A advance 7).
  CHECK(widthOf(*ui, "menu-b") == doctest::Approx(54.0F));
  CHECK(widthOf(*ui, "dialogue-b") == doctest::Approx(54.0F));
  ui->setTextFont(TextFont::Classic);
  ui->update();
  // Elsewhere a space takes its own 2 pixels; in a textbox, the 4 of the B or the 3 of the A
  // before it (three times larger).
  CHECK(widthOf(*ui, "menu-b") == doctest::Approx(27.0F));
  CHECK(widthOf(*ui, "dialogue-b") == doctest::Approx(33.0F));
  CHECK(widthOf(*ui, "dialogue-a") == doctest::Approx(30.0F));
}

TEST_CASE("without the extracted bitmap font, original look text keeps the modern font") {
  Content content;
  content.add("ui/look/document.rml", lookDocument(OriginalLookSamples));
  auto ui = createUi(content.mount());
  REQUIRE(ui->loadDocument("look", idOf("ui/look/document")));
  ui->show("look");
  ui->update();
  const float modern = widthOf(*ui, "bitmap");
  ui->setTextFont(TextFont::Original);
  ui->update();
  CHECK(widthOf(*ui, "bitmap") == doctest::Approx(modern));
}

} // namespace dwe::ui::uitest
