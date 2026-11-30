// How the player is steering: finger, mouse and keyboard, or a controller. The page follows the
// last one used (<html data-input="touch|pointer|pad">), so a phone can go from touch to a
// controller and back without a setting: the focus ring and the button hints show only for the
// controller or the keyboard. The controller's D-pad and stick move the focus to the nearest
// control in that direction (spatial navigation) inside the dialog or menu that is open; A presses,
// B goes back, LB and RB change section, Y opens Configurar and X the news.
import { $ } from "./dom.js";
import { t } from "./i18n.js";

const FOCUSABLE = [
  "button:not(:disabled)", "a[href]", "input:not(:disabled):not([type=hidden])", "select:not(:disabled)", "summary",
  '[tabindex]:not([tabindex="-1"]):not([role="tabpanel"])', '[role="tab"]', '[role="menuitem"]:not(:disabled)',
].join(",");
const DEAD_ZONE = 0.55;
const FIRST_REPEAT_MS = 380;
const REPEAT_MS = 130;
const BUTTON = { a: 0, b: 1, x: 2, y: 3, lb: 4, rb: 5, up: 12, down: 13, left: 14, right: 15 };
const DIRECTIONS = { ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right" };

let mode = "pointer";
let listener = null;
let padActive = false;
let frame = 0;
// Per button: whether it was down in the last frame, and when it may repeat.
const held = new Map();

export const inputMode = () => mode;
export const padConnected = () => padActive;

// onChange(): the pill «Controller connected» and the hints follow it.
export function initInput(onChange) {
  listener = onChange;
  document.documentElement.dataset.input = mode;
  document.addEventListener("pointerdown", (e) => setMode(e.pointerType === "touch" || e.pointerType === "pen" ? "touch" : "pointer"), true);
  document.addEventListener("keydown", onKey, true);
  window.addEventListener("gamepadconnected", () => { padActive = true; setMode("pad"); poll(); listener?.(); });
  window.addEventListener("gamepaddisconnected", () => { padActive = [...(navigator.getGamepads?.() ?? [])].some(Boolean); if (!padActive) setMode("pointer"); listener?.(); });
  renderHints();
  holdForLabel();
}

// Touch has no hover: holding an icon (the sidebar, the links) for half a second shows its label,
// the tooltip a mouse or the keyboard's focus shows by itself. The tap that ends a hold is ignored.
function holdForLabel() {
  let timer = 0;
  let shown = null;
  const hide = () => { clearTimeout(timer); shown?.classList.remove("tip-open"); shown = null; };
  document.addEventListener("pointerdown", (e) => {
    const target = e.pointerType === "touch" ? e.target.closest?.("[data-tip]") : null;
    hide();
    if (!target) return;
    timer = setTimeout(() => { shown = target; target.classList.add("tip-open"); setTimeout(hide, 2200); }, 500);
  });
  for (const type of ["pointerup", "pointercancel"]) document.addEventListener(type, () => clearTimeout(timer));
  document.addEventListener("click", (e) => {
    if (shown && shown.contains(e.target)) { e.preventDefault(); e.stopPropagation(); hide(); }
  }, true);
  document.addEventListener("contextmenu", (e) => { if (e.target.closest?.("[data-tip]")) e.preventDefault(); });
}

function setMode(next) {
  if (mode === next) return;
  mode = next;
  document.documentElement.dataset.input = next;
  renderHints();
  listener?.();
}

// ---- Keyboard ---------------------------------------------------------------------------------

function onKey(event) {
  if (event.isTrusted === false) return;
  const typing = event.target.matches?.("input:not([type=checkbox]):not([type=radio]), textarea, select");
  if (DIRECTIONS[event.key] && !typing) {
    setMode("pad");
    // The keyboard keeps its own habits inside menus, tab lists and the sidebar (the arrows walk
    // them, app.js and settings.js); everywhere else the arrows (a D-pad that reaches the page as
    // keys, too) move the focus the way the controller's do.
    if (!event.target.closest?.('[role="menu"], [role="tablist"], #rail')) {
      if (move(DIRECTIONS[event.key])) event.preventDefault();
    }
  } else if (event.key === "Tab") setMode("pad");
}

// ---- Spatial navigation -----------------------------------------------------------------------

function visible(node) {
  if (node.closest("[hidden], [aria-hidden='true'], .sr-only")) return false;
  const box = node.getBoundingClientRect();
  return box.width > 0 && box.height > 0;
}

// The part of the page the controller may roam: the top dialog, else the open menu or panel the
// focus is in, else the whole page.
function scope() {
  const dialogs = [...document.querySelectorAll("dialog[open]")];
  if (dialogs.length) return dialogs[dialogs.length - 1];
  const popup = document.activeElement?.closest?.(".menu, .popover");
  return popup && !popup.hidden ? popup : document.body;
}

function scrollParent(node) {
  for (let up = node?.parentElement; up; up = up.parentElement) {
    const style = getComputedStyle(up);
    if (/(auto|scroll)/.test(style.overflowY) && up.scrollHeight > up.clientHeight + 1) return up;
  }
  return null;
}

function move(direction) {
  const root = scope();
  const from = root.contains(document.activeElement) && document.activeElement !== document.body ? document.activeElement : null;
  const list = [...root.querySelectorAll(FOCUSABLE)].filter(visible);
  if (!list.length) return false;
  if (!from) {
    (list.find((n) => n.classList.contains("pill")) ?? list[0]).focus();
    return true;
  }
  const a = from.getBoundingClientRect();
  const ax = a.left + a.width / 2;
  const ay = a.top + a.height / 2;
  let best = null;
  let bestScore = Infinity;
  for (const node of list) {
    if (node === from) continue;
    const b = node.getBoundingClientRect();
    const dx = b.left + b.width / 2 - ax;
    const dy = b.top + b.height / 2 - ay;
    const forward = { right: dx, left: -dx, down: dy, up: -dy }[direction];
    if (forward <= 2) continue;
    const lateral = direction === "left" || direction === "right" ? Math.abs(dy) : Math.abs(dx);
    // A control that shares the row or column wins over a nearer one that does not.
    const score = forward + 3 * lateral;
    if (score < bestScore) { best = node; bestScore = score; }
  }
  if (best) {
    best.focus();
    best.scrollIntoView({ block: "nearest", inline: "nearest" });
    return true;
  }
  // Nothing further that way: a list or a long text scrolls instead.
  const scroller = scrollParent(from);
  if (scroller && (direction === "up" || direction === "down")) {
    scroller.scrollBy({ top: (direction === "down" ? 1 : -1) * 140, behavior: "smooth" });
    return true;
  }
  return false;
}

// ---- Controller buttons ------------------------------------------------------------------------

function back() {
  const dialogs = [...document.querySelectorAll("dialog[open]")];
  if (dialogs.length) {
    dialogs[dialogs.length - 1].close();
    return;
  }
  const open = document.querySelector('[aria-expanded="true"]');
  if (open) {
    document.activeElement?.dispatchEvent(new KeyboardEvent("keydown", { key: "Escape", bubbles: true }));
    return;
  }
  const home = document.querySelector('#sidebar .side-item[data-view="home"]');
  if (home && home.getAttribute("aria-current") !== "page") home.click();
}

// LB and RB: the next tab of Settings, else the next section of the sidebar (Home, Games, Images, ...).
function section(delta) {
  const dialog = document.querySelector("dialog.settings[open]");
  if (dialog) {
    dialog.dispatchEvent(new KeyboardEvent("keydown", { key: delta > 0 ? "PageDown" : "PageUp", ctrlKey: true, bubbles: true }));
    return;
  }
  if (document.querySelector("dialog[open]")) return;
  const items = [...document.querySelectorAll("#sidebar .side-item[data-view]")];
  const at = items.findIndex((n) => n.getAttribute("aria-current") === "page");
  items[(at + delta + items.length) % items.length]?.click();
}

function press(name) {
  switch (name) {
    case "a": {
      const node = document.activeElement;
      if (node && node !== document.body) node.click();
      else move("down");
      break;
    }
    case "b": back(); break;
    case "lb": section(-1); break;
    case "rb": section(1); break;
    case "y": if (!document.querySelector("dialog[open]")) $("configureButton")?.click(); break;
    case "x": if (!document.querySelector("dialog[open]")) $("newsPill")?.click(); break;
    default: if (["up", "down", "left", "right"].includes(name)) move(name);
  }
}

function pressed(pad) {
  const out = new Set();
  const on = (index) => Boolean(pad.buttons[index]?.pressed);
  for (const [name, index] of Object.entries(BUTTON)) if (on(index)) out.add(name);
  const [x = 0, y = 0] = pad.axes;
  if (x > DEAD_ZONE) out.add("right"); else if (x < -DEAD_ZONE) out.add("left");
  if (y > DEAD_ZONE) out.add("down"); else if (y < -DEAD_ZONE) out.add("up");
  return out;
}

function poll(now = performance.now()) {
  const pads = [...(navigator.getGamepads?.() ?? [])].filter(Boolean);
  padActive = pads.length > 0;
  const down = new Set();
  for (const pad of pads) for (const name of pressed(pad)) down.add(name);
  if (down.size && mode !== "pad") setMode("pad");
  for (const name of [...held.keys()]) if (!down.has(name)) held.delete(name);
  for (const name of down) {
    const next = held.get(name);
    if (next === undefined) {
      held.set(name, now + FIRST_REPEAT_MS);
      press(name);
    } else if (["up", "down", "left", "right"].includes(name) && now >= next) {
      held.set(name, now + REPEAT_MS);
      press(name);
    }
  }
  frame = padActive ? requestAnimationFrame(poll) : 0;
}

// ---- Hints --------------------------------------------------------------------------------------

export function renderHints() {
  const bar = $("padHints");
  if (!bar) return;
  const hints = [["A", "pad.select"], ["B", "pad.back"], ["LB RB", "pad.section"], ["Y", "pad.configure"], ["X", "pad.news"]];
  bar.replaceChildren(
    ...hints.map(([key, text]) => {
      const item = document.createElement("span");
      item.className = "pad-hint";
      const cap = document.createElement("kbd");
      cap.textContent = key;
      item.append(cap, document.createTextNode(` ${t(text)}`));
      return item;
    }),
  );
  bar.hidden = mode !== "pad";
}

export const stopInput = () => cancelAnimationFrame(frame);
