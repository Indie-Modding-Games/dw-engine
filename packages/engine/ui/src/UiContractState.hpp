#pragma once

#include <UiAnswerDesk.hpp>
#include <UiContractCrossing.hpp>
#include <UiContractScreens.hpp>
#include <UiContractStore.hpp>

namespace dwe::ui {

// The contract's side of the host.
struct ContractState {
  // The settings the game published and what the backend sent back, by the contract's keys.
  ContractStore store;
  ContractScreens screens{};
  ContractCrossing crossing{};
  AnswerDesk answers{};

  // The answers first: they read the store and the screens the backend is about to end.
  void close() {
    answers.close();
    store.outbox().close();
  }
};

} // namespace dwe::ui
