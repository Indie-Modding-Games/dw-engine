// What this platform's launcher can do. The launcher is one program for every platform; the backend
// (src-tauri/src/capabilities.rs, the single table) sends the flags in `status.capabilities` and the page asks
// `can(name)` instead of asking which platform it runs on. Until the first status arrives nothing is offered.
let source = () => undefined;

// app.js hands over where the current status lives, so every status the page receives is read as it is.
export function bindCapabilities(read) {
  source = read;
}

export const can = (name) => source()?.[name] === true;
