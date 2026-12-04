//! The menus and the view, layer and time of day bar.

use super::*;

pub fn top_bar(app: &mut MapperApp, ui: &mut egui::Ui) {
    egui::Panel::top("top").show(ui, |ui| {
        ui.horizontal_wrapped(|ui| {
            ui.menu_button(text::menu_file(), |ui| file_menu(app, ui));
            ui.menu_button(text::menu_edit(), |ui| edit_menu(app, ui));
            crate::new_map::menu(app, ui);
            ui.separator();
            view_buttons(app, ui);
            ui.separator();
            layer_buttons(app, ui);
            ui.separator();
            variant_buttons(app, ui);
        });
    });
}

fn file_menu(app: &mut MapperApp, ui: &mut egui::Ui) {
    if ui.button(text::open_content()).clicked() {
        ui.close();
        if let Some(folder) = rfd::FileDialog::new().pick_folder() {
            open_content(app, folder);
        }
    }
    let has_content = app.mapper.content.is_some();
    if ui
        .add_enabled(has_content, egui::Button::new(text::reload_content()))
        .clicked()
    {
        ui.close();
        app.apply(Action::ReloadContent);
    }
    ui.separator();
    target_menu(app, ui);
    save_items(app, ui);
    ui.separator();
    if ui.button(text::settings()).clicked() {
        ui.close();
        app.open_settings();
    }
    ui.separator();
    let quit = egui::Button::new(text::quit()).shortcut_text("Ctrl+Q");
    if ui.add(quit).clicked() {
        ui.close();
        app.apply(Action::Quit);
    }
}

/// Opens a content folder with its team packs, keeping the mods already chosen.
fn open_content(app: &mut MapperApp, folder: std::path::PathBuf) {
    let team_packs = crate::options::find_team_packs(&folder);
    let mods = app
        .mapper
        .content
        .as_ref()
        .map(|content| content.folders.mods.clone())
        .unwrap_or_default();
    app.apply(Action::OpenContent(GameFolders {
        content: folder,
        team_packs,
        mods,
    }));
}

fn save_items(app: &mut MapperApp, ui: &mut egui::Ui) {
    let has_map = app.mapper.map.is_some();
    let save = egui::Button::new(text::save_patch()).shortcut_text("Ctrl+S");
    if ui.add_enabled(has_map, save).clicked() {
        ui.close();
        app.apply(Action::Save(SaveMode::Patch));
    }
    if ui
        .add_enabled(has_map, egui::Button::new(text::save_whole()))
        .clicked()
    {
        ui.close();
        app.apply(Action::Save(SaveMode::WholeData));
    }
    if ui
        .add_enabled(has_map, egui::Button::new(text::revert()))
        .clicked()
    {
        ui.close();
        if app.mapper.is_dirty() {
            app.confirm_revert = true;
        } else {
            app.apply(Action::Revert);
        }
    }
}

fn edit_menu(app: &mut MapperApp, ui: &mut egui::Ui) {
    let (undo, redo) = app.mapper.map.as_ref().map_or((false, false), |map| {
        (map.history.can_undo(), map.history.can_redo())
    });
    let button = egui::Button::new(text::undo()).shortcut_text("Ctrl+Z");
    if ui.add_enabled(undo, button).clicked() {
        app.apply(Action::Undo);
    }
    let button = egui::Button::new(text::redo()).shortcut_text("Ctrl+Y");
    if ui.add_enabled(redo, button).clicked() {
        app.apply(Action::Redo);
    }
    ui.separator();
    if ui.button(text::shortcuts()).clicked() {
        ui.close();
        app.show_shortcuts = true;
    }
}

/// Map or world, back and fit.
fn view_buttons(app: &mut MapperApp, ui: &mut egui::Ui) {
    let world = app.world_ui.shown;
    if ui
        .selectable_label(!world, text::view_map())
        .on_hover_text(text::view_hint())
        .clicked()
    {
        app.world_ui.shown = false;
    }
    if ui
        .selectable_label(world, text::view_world())
        .on_hover_text(text::view_hint())
        .clicked()
    {
        app.world_ui.shown = true;
    }
    ui.separator();
    let back = !app.mapper.history.is_empty();
    if ui
        .add_enabled(back, egui::Button::new(text::back()))
        .clicked()
    {
        app.apply(Action::Back);
    }
    if ui.button(text::fit_view()).clicked() {
        app.apply(Action::FitView);
    }
}

fn layer_buttons(app: &mut MapperApp, ui: &mut egui::Ui) {
    ui.label(text::layers())
        .on_hover_text(text::layer_keys_hint());
    for layer in Layer::ALL {
        let mut shown = app.mapper.layers.shows(layer);
        if ui.checkbox(&mut shown, layer.label()).changed() {
            app.apply(Action::SetLayer(layer, shown));
        }
    }
}

/// The map's backgrounds by time of day.
fn variant_buttons(app: &mut MapperApp, ui: &mut egui::Ui) {
    ui.label(text::time_of_day());
    let variants: Vec<String> = app
        .mapper
        .map
        .as_ref()
        .map(|map| map.backgrounds.iter().map(|b| b.variant.clone()).collect())
        .unwrap_or_default();
    for variant in variants {
        let chosen = app.mapper.variant == variant;
        if ui
            .selectable_label(chosen, text::variant_name(&variant))
            .clicked()
        {
            app.apply(Action::SetVariant(variant));
        }
    }
}

/// The pack saves go to: the writable packs of the stack, and a new mod pack.
fn target_menu(app: &mut MapperApp, ui: &mut egui::Ui) {
    ui.menu_button(text::target(), |ui| {
        let current = app.mapper.current_target().map(|target| target.root);
        let targets = app.mapper.targets();
        if targets.is_empty() {
            ui.weak(text::no_targets());
        }
        for target in targets {
            let chosen = current.as_ref() == Some(&target.root);
            let label = format!("{} ({})", target.id, target_kind(target.kind));
            if ui
                .selectable_label(chosen, label)
                .on_hover_text(target.root.display().to_string())
                .clicked()
            {
                ui.close();
                app.apply(Action::SetTarget(Some(target.root)));
            }
        }
        ui.separator();
        if ui
            .add_enabled(
                app.mapper.content.is_some(),
                egui::Button::new(text::new_pack()),
            )
            .clicked()
        {
            ui.close();
            app.new_pack = Some(NewPack::for_app(app));
        }
    });
}

pub(super) fn target_kind(kind: TargetKind) -> &'static str {
    match kind {
        TargetKind::Mod => text::target_mod(),
        TargetKind::Team => text::target_team(),
    }
}
