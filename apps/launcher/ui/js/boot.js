// Android: the automatic start's loading screen, shown from the first paint (before the page's modules load) when the last
// run had the switch on (autostart.js writes the hint), so the launcher's home never shows while the game is being entered.
// The page corrects it as soon as it knows: app.js hides it when the switch is off or the start is skipped.
try {
  if (localStorage.getItem("dwe.autostart") === "1") {
    document.getElementById("autostart").hidden = false;
    document.getElementById("autostartBar").classList.add("is-indeterminate");
  }
} catch (_) {
  // No storage (a private window): the page shows the screen when the backend starts the steps.
}
