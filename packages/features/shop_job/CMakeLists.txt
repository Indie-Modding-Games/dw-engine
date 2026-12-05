# The shop job's screens beside the canyon shop's counter: the HUD's progress bar (ShopJobBar) and the rules
# panel that tells how the job pays (ShopJobRulesPanel).
dwe_add_module(shop_job_feature
    LAYER features
    SOURCES
        src/ShopJobBar.cpp
        src/ShopJobRulesPanel.cpp
    DEPS core assets ui routing ui_contract screens session shop_job story
    NESTED_TESTS)
