// Where the launcher runs. The Android build is the same page in the system's WebView, so a few
// pieces differ (the game is another app, the content bridge is not complete yet): this is the one
// place that says which.
export const isAndroid = () => /Android/i.test(navigator.userAgent);
