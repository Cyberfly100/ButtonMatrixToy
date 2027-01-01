// The toy's time in whole milliseconds. Everything that is passed to the Toy has
// to use this one clock, as its time must never go back. It stands still while
// the page's tab is hidden.
export function now() {
  return (hiddenSince ?? pageTime()) - hiddenFor;
}

// Whole from the start, as rounding a difference could make the time go back.
function pageTime() {
  return Math.floor(performance.now());
}

let hiddenSince = document.hidden ? pageTime() : null;
let hiddenFor = 0;  // in total, until the tab was last shown

document.addEventListener('visibilitychange', () => {
  if (document.hidden) {
    hiddenSince ??= pageTime();
  } else if (hiddenSince !== null) {
    hiddenFor += pageTime() - hiddenSince;
    hiddenSince = null;
  }
});
