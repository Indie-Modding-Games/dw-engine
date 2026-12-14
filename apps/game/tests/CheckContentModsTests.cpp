#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <vector>

#include "dev_views.hpp"

using dwe::test_support::TempFolder;

TEST_CASE("--check-content opens the assets of the --mods folders too") {
  const TempFolder folder;
  folder.write("content/base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  folder.write("content/base/data/note.yaml", "text: fine\n");
  folder.write("mods/my_mod/pack.yaml",
               "id: my_mod\nversion: 1.0.0\nlayer: mods\npriority: 0\napi: \"1.x\"\n");
  folder.write("mods/my_mod/images/broken.png", "not a png");
  const std::filesystem::path content = folder.path() / "content";

  CHECK(dwe::app::checkContentFolder(content) == EXIT_SUCCESS);
  const std::vector<std::filesystem::path> mods{folder.path() / "mods"};
  CHECK(dwe::app::checkContentFolder(content, mods) == EXIT_FAILURE);
  const std::vector<std::filesystem::path> missing{folder.path() / "nothing"};
  CHECK(dwe::app::checkContentFolder(content, missing) == EXIT_FAILURE);
}
