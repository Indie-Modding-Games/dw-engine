//! Every text the editor shows, in English and Spanish. The language is chosen once at startup
//! (`--lang en|es`, else the system's language, else English) and `set_language` changes it; it
//! is shared with `dwe-story`, whose descriptions and labels the editor shows.
//!
//! A fixed text is a function named after it that returns the text in the current language; the
//! `texts!` blocks list it with both languages. A text with numbers or names in it is a function
//! that builds it in the current language.

// The language is the one of dwe-story, so that its descriptions and labels follow it too.
pub use dwe_story::language::{Language, language, set_language};

fn pick(english: &'static str, spanish: &'static str) -> &'static str {
    match language() {
        Language::English => english,
        Language::Spanish => spanish,
    }
}

/// One of two expressions, by language; only the chosen one runs.
macro_rules! say {
    ($english:expr, $spanish:expr) => {
        match language() {
            Language::English => $english,
            Language::Spanish => $spanish,
        }
    };
}

/// Fixed texts: `name: "English", "Spanish";`.
macro_rules! texts {
    ($($name:ident: $english:literal, $spanish:literal;)*) => {
        $(
            pub fn $name() -> &'static str {
                pick($english, $spanish)
            }
        )*
    };
}

mod editor;
mod live;
mod names;
mod section;
mod shortcuts;
mod story;
mod timeline;
mod world;

pub use editor::*;
pub use live::*;
pub use names::*;
pub use section::*;
pub use shortcuts::*;
pub use story::*;
pub use timeline::*;
pub use world::*;
