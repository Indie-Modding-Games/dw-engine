// Android: the automatic start's screen (docs/modules/apps/launcher.md, "Automatic start"; the rules are src-tauri/src/autostart.rs).
// It shows the three steps (search, download, enter the game), the download's progress, and a Cancel that is always on screen: the
// player is never stuck behind it. The backend runs the steps and emits "autostart" with the step it is on.
import { api } from "./api.js";
import { emblem } from "./art.js";
import { $, el } from "./dom.js";
import { formatBytes, t } from "./i18n.js";
import { AUTOSTART_STEP, TASK } from "./contract/events.js";

const STEPS = [AUTOSTART_STEP.SEARCH, AUTOSTART_STEP.DOWNLOAD, AUTOSTART_STEP.ENTER];
const STATUS = { [AUTOSTART_STEP.SEARCH]: "phone.autoSearch", [AUTOSTART_STEP.DOWNLOAD]: "phone.autoDownload", [AUTOSTART_STEP.ENTER]: "phone.autoEnter" };
const STEP_LABEL = { [AUTOSTART_STEP.SEARCH]: "phone.autoStepSearch", [AUTOSTART_STEP.DOWNLOAD]: "phone.autoStepDownload", [AUTOSTART_STEP.ENTER]: "phone.autoStepEnter" };

let step = null;
let cancelling = false;
let sawHidden = false;

function cancel() {
  if (!step) {
    // Still loading (the first paint showed this screen before the steps began): the same way out.
    api.autoStartCancel().catch(() => {});
    hideAutoStart();
    return;
  }
  if (cancelling) return;
  cancelling = true;
  $("autostartCancel").disabled = true;
  // The backend stops where it is (a look for packs, a download) and the page goes back to the launcher.
  api.autoStartCancel().catch(() => {});
}

// Whether the player pressed Cancel on this screen (the backend may already have asked for the game by then).
export const wasCancelled = () => cancelling;

export function initAutoStart() {
  $("autostartCancel").addEventListener("click", cancel);
  $("autostart").addEventListener("keydown", (e) => {
    if (e.key === "Escape") {
      e.preventDefault();
      cancel();
    }
  });
}

function drawSteps() {
  const at = STEPS.indexOf(step);
  $("autostartSteps").replaceChildren(
    ...STEPS.map((id, index) => el("li", { class: index < at ? "is-done" : index === at ? "is-now" : "", "aria-current": index === at ? "step" : null, text: t(STEP_LABEL[id]) })),
  );
}

// The overlay on one of the steps; shown the first time, so a skipped start never flashes it.
export function showAutoStep(next) {
  const first = step === null;
  step = next;
  const overlay = $("autostart");
  if (first) {
    cancelling = false;
    $("autostartArt").innerHTML = emblem("base", 84);
    $("autostartTitle").textContent = t("phone.autoTitle");
    $("autostartCancel").textContent = t("phone.autoCancel");
    $("autostartCancel").disabled = false;
    $("autostartFoot").textContent = t("phone.autoFooter");
    overlay.hidden = false;
    $("autostartCancel").focus();
  }
  const bar = $("autostartBar");
  bar.classList.add("is-indeterminate");
  bar.removeAttribute("aria-valuenow");
  $("autostartFill").style.removeProperty("width");
  $("autostartStatus").textContent = t(STATUS[next]);
  drawSteps();
}

// The download's progress (the "task" events of update_packs).
export function showAutoTask(task) {
  if (step !== AUTOSTART_STEP.DOWNLOAD || task?.task !== TASK.DOWNLOAD || !(task.total > 0)) return;
  const percent = Math.max(2, Math.min(100, (100 * (task.done ?? 0)) / task.total));
  const bar = $("autostartBar");
  bar.classList.remove("is-indeterminate");
  bar.setAttribute("aria-valuenow", String(Math.round(percent)));
  $("autostartFill").style.width = `${percent}%`;
  $("autostartStatus").textContent = `${t(STATUS[AUTOSTART_STEP.DOWNLOAD])} ${Math.round(percent)} % · ${formatBytes(task.done ?? 0)} / ${formatBytes(task.total)}`;
}

// The hint boot.js reads at the next first paint: whether the automatic start is on (and so may need its loading screen).
export function rememberAutoStart(on) {
  try {
    localStorage.setItem("dwe.autostart", on ? "1" : "0");
  } catch (_) {
    // No storage: the screen then appears when the steps start.
  }
}

export function hideAutoStart() {
  step = null;
  $("autostart").hidden = true;
}

// Back in view after the game covered the page: the loading page has done its job.
document.addEventListener("visibilitychange", () => {
  if (document.visibilityState === "hidden") sawHidden = true;
  else if (sawHidden) {
    sawHidden = false;
    if (step === AUTOSTART_STEP.ENTER) hideAutoStart();
  }
});
