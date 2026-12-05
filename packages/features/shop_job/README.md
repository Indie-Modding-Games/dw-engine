# shop_job_feature

The shop job's screens around the canyon shop's counter: the HUD's progress bar with the customer count and the tally
(`ShopJobBar`) and the panel that tells how the job pays and how the haggle works (`ShopJobRulesPanel`). The rules
come from `packages/game/shop_job` through the session's `ShopJobAdapter`; the counter itself is the shop's.

## Public files

- `ShopJobBar.hpp`: what the job's bar shows and when it changed
- `ShopJobRulesPanel.hpp`: the rules panel, its view and its commands

## Diagram

```mermaid
graph LR
  App[apps/game play session] --> ShopJobBar
  App --> ShopJobRulesPanel
  ShopJobRulesPanel -->|reads| Adapter[session ShopJobAdapter]
  Adapter --> Rules[packages/game/shop_job]
  ShopJobRulesPanel -->|shows| Ui[ui: shop_job_rules]
```

Build and test only this package: `packages/tooling/dev.sh test --filter shop_job_feature`.
