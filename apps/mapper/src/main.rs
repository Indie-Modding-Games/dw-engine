//! dwe-mapper: the map editor of dwe (apps/docs/modules/apps/mapper.md). It shows the field maps of a
//! content folder (background, collision, exits, characters, doors and toilet), edits their
//! collision, exits, NPCs, doors, toilet and story sections, and saves the changes as patches
//! into a mod pack.

mod app;
mod canvas;
mod dialogs;
mod events;
mod inspector;
mod keys;
mod live;
mod new_map;
mod options;
mod panels;
mod places;
mod probe;
mod section;
mod shot;
mod timeline;
mod toolbar;
mod world;

use eframe::egui;

fn main() -> std::process::ExitCode {
    let mut arguments = std::env::args().skip(1).peekable();
    if arguments.peek().is_some_and(|first| first == "mcp") {
        arguments.next();
        return mapper_mcp::run(arguments, options::find_team_packs);
    }
    let options = match options::Options::parse(arguments) {
        Ok(options) => options,
        Err(message) => {
            eprintln!("dwe-mapper: {message}\n\n{}", options::USAGE);
            return std::process::ExitCode::from(2);
        }
    };
    if options.help {
        println!("{}", options::USAGE);
        return std::process::ExitCode::SUCCESS;
    }
    mapper_core::text::set_language(
        options
            .lang
            .unwrap_or_else(mapper_core::text::Language::from_system),
    );
    let native = eframe::NativeOptions {
        renderer: eframe::Renderer::Wgpu,
        viewport: egui::ViewportBuilder::default()
            .with_title(mapper_core::text::app_title())
            .with_inner_size(options.size),
        ..Default::default()
    };
    let result = eframe::run_native(
        mapper_core::text::app_title(),
        native,
        Box::new(|creation| Ok(Box::new(app::MapperApp::new(creation, options)))),
    );
    match result {
        Ok(()) => std::process::ExitCode::SUCCESS,
        Err(error) => {
            eprintln!("dwe-mapper: {error}");
            std::process::ExitCode::FAILURE
        }
    }
}
