#pragma once

#include <dwe/localization/catalog.hpp>

namespace dwe::app {

// The game's texts, the catalog localization::tr reads while it lives; cleared before it goes.
class CatalogInUse {
public:
  explicit CatalogInUse(localization::Catalog texts) : texts_{std::move(texts)} {
    localization::useCatalog(&texts_);
  }
  CatalogInUse(const CatalogInUse&) = delete;
  CatalogInUse& operator=(const CatalogInUse&) = delete;
  CatalogInUse(CatalogInUse&&) = delete;
  CatalogInUse& operator=(CatalogInUse&&) = delete;
  ~CatalogInUse() { localization::useCatalog(nullptr); }

  [[nodiscard]] localization::Catalog& texts() { return texts_; }

private:
  localization::Catalog texts_;
};

} // namespace dwe::app
