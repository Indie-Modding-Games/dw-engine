#include "fonts/FallbackChains.hpp"

#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

namespace dwe::ui {
namespace {

// A stretch of text one face of the chain draws: 0 is the family's own, i the chain's i-th.
struct ChainRun {
  std::size_t face = 0;
  Rml::StringView text;
};

// The face that draws `character`, with `current` the face of the run it follows.
std::size_t runFace(const ChainFace& face, char32_t character, std::size_t current) {
  if (staysInRun(character)) {
    return current != 0 && !hasCharacter(face.coverages[current - 1], character) ? 0 : current;
  }
  if (face.primaryCoverage == nullptr || hasCharacter(face.primaryCoverage, character)) {
    return 0;
  }
  for (std::size_t i = 0; i < face.fallbacks.size(); ++i) {
    if (hasCharacter(face.coverages[i], character)) {
      return i + 1;
    }
  }
  return 0;
}

std::vector<ChainRun> chainRuns(const ChainFace& face, Rml::StringView string) {
  std::vector<ChainRun> runs;
  const char* runStart = string.begin();
  std::size_t current = 0;
  for (Rml::StringIteratorU8 it{string}; it; ++it) {
    const std::size_t wanted = runFace(face, static_cast<char32_t>(*it), current);
    if (wanted == current) {
      continue;
    }
    if (it.get() != runStart) {
      runs.push_back({.face = current, .text = Rml::StringView{runStart, it.get()}});
    }
    runStart = it.get();
    current = wanted;
  }
  if (runStart != string.end()) {
    runs.push_back({.face = current, .text = Rml::StringView{runStart, string.end()}});
  }
  return runs;
}

Rml::FontFaceHandle runHandle(const ChainFace& face, std::size_t run) {
  return run == 0 ? face.primary : face.fallbacks[run - 1];
}

Rml::FontFaceHandle handleOf(const ChainFace& face) {
  return std::bit_cast<Rml::FontFaceHandle>(&face);
}

} // namespace

FallbackChains::FallbackChains(Rml::FontEngineInterface& freeType, const FaceCoverages& coverages)
    : freeType_{&freeType}, coverages_{&coverages} {}

void FallbackChains::set(std::vector<FallbackChain> chains) {
  for (FallbackChain& chain : chains) {
    for (std::string& family : chain.families) {
      family = Rml::StringUtilities::ToLower(family);
    }
    for (FallbackFace& face : chain.faces) {
      face.family = Rml::StringUtilities::ToLower(face.family);
    }
  }
  chains_ = std::move(chains);
  faces_.clear();
}

bool FallbackChains::setLanguage(std::string_view language) {
  if (language == language_) {
    return false;
  }
  language_ = language;
  return !chains_.empty();
}

const FallbackChain* FallbackChains::chainOf(const Rml::String& family) const {
  const auto found = std::ranges::find_if(chains_, [&family](const FallbackChain& chain) {
    return std::ranges::contains(chain.families, family);
  });
  return found != chains_.end() ? &*found : nullptr;
}

std::optional<Rml::FontFaceHandle> FallbackChains::faceHandle(const Rml::String& family,
                                                              Rml::Style::FontStyle style,
                                                              Rml::Style::FontWeight weight,
                                                              int size) {
  const FallbackChain* chain = chainOf(family);
  if (chain == nullptr) {
    return std::nullopt;
  }
  const auto same = [&](const std::unique_ptr<ChainFace>& face) {
    return face->family == family && face->style == style && face->weight == weight &&
           face->size == size;
  };
  if (auto found = std::ranges::find_if(faces_, same); found != faces_.end()) {
    return handleOf(**found);
  }
  const Rml::FontFaceHandle primary = freeType_->GetFontFaceHandle(family, style, weight, size);
  if (primary == 0) {
    return 0;
  }
  faces_.push_back(makeFace(*chain, primary, family, style, weight, size));
  return handleOf(*faces_.back());
}

std::unique_ptr<ChainFace> FallbackChains::makeFace(const FallbackChain& chain,
                                                    Rml::FontFaceHandle primary,
                                                    const Rml::String& family,
                                                    Rml::Style::FontStyle style,
                                                    Rml::Style::FontWeight weight, int size) {
  auto face = std::make_unique<ChainFace>(ChainFace{
      .family = family,
      .style = style,
      .weight = weight,
      .size = size,
      .primary = primary,
      .primaryCoverage = coverages_->of(family),
      .fallbacks = {},
      .coverages = {},
      .effects = {},
  });
  for (const FallbackFace& fallback : fallbackOrder(chain.faces, language_)) {
    if (fallback.family == family) {
      continue;
    }
    const int fallbackSize =
        std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * fallback.scale)));
    const Rml::FontFaceHandle handle =
        freeType_->GetFontFaceHandle(fallback.family, style, weight, fallbackSize);
    if (handle != 0) {
      face->fallbacks.push_back(handle);
      face->coverages.push_back(coverages_->of(fallback.family));
    }
  }
  return face;
}

ChainFace* FallbackChains::face(Rml::FontFaceHandle handle) const {
  auto found = std::ranges::find_if(
      faces_, [handle](const auto& face) { return handleOf(*face) == handle; });
  return found == faces_.end() ? nullptr : found->get();
}

Rml::FontEffectsHandle FallbackChains::prepareEffects(ChainFace& face,
                                                      const Rml::FontEffectList& fontEffects) {
  const Rml::FontEffectsHandle own = freeType_->PrepareFontEffects(face.primary, fontEffects);
  std::vector<Rml::FontEffectsHandle> fallbacks;
  fallbacks.reserve(face.fallbacks.size());
  for (const Rml::FontFaceHandle fallback : face.fallbacks) {
    fallbacks.push_back(freeType_->PrepareFontEffects(fallback, fontEffects));
  }
  face.effects[own] = std::move(fallbacks);
  return own;
}

int FallbackChains::stringWidth(const ChainFace& face, Rml::StringView string,
                                const Rml::TextShapingContext& shaping,
                                Rml::Character priorCharacter) {
  int width = 0;
  bool first = true;
  for (const ChainRun& run : chainRuns(face, string)) {
    width += freeType_->GetStringWidth(runHandle(face, run.face), run.text, shaping,
                                       first ? priorCharacter : Rml::Character::Null);
    first = false;
  }
  return width;
}

int FallbackChains::generateString(Rml::RenderManager& renderManager, const ChainFace& face,
                                   Rml::FontEffectsHandle effectsHandle, Rml::StringView string,
                                   Rml::Vector2f position, Rml::ColourbPremultiplied colour,
                                   float opacity, const Rml::TextShapingContext& shaping,
                                   Rml::TexturedMeshList& meshList) {
  const auto effects = face.effects.find(effectsHandle);
  float penX = position.x;
  std::vector<ChainRun> runs = chainRuns(face, string);
  // A right-to-left run's faces follow each other from the right.
  if (shaping.text_direction == Rml::Style::Direction::Rtl) {
    std::ranges::reverse(runs);
  }
  for (const ChainRun& run : runs) {
    Rml::FontEffectsHandle runEffects = effectsHandle;
    if (run.face != 0) {
      runEffects = effects != face.effects.end() ? effects->second[run.face - 1] : 0;
    }
    // RmlUi's GenerateString resizes the list it is given, so each run gets its own.
    Rml::TexturedMeshList runMeshes;
    penX += static_cast<float>(freeType_->GenerateString(renderManager, runHandle(face, run.face),
                                                         runEffects, run.text, {penX, position.y},
                                                         colour, opacity, shaping, runMeshes));
    std::ranges::move(runMeshes, std::back_inserter(meshList));
  }
  return static_cast<int>(std::lround(penX - position.x));
}

int FallbackChains::version(const ChainFace& face) {
  int version = freeType_->GetVersion(face.primary);
  for (const Rml::FontFaceHandle fallback : face.fallbacks) {
    version += freeType_->GetVersion(fallback);
  }
  return version;
}

} // namespace dwe::ui
