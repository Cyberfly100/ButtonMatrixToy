// The toy's time in whole milliseconds. Everything that is passed to the Toy has
// to use this one clock, as its time must never go back.
export function now() {
  return Math.floor(performance.now());
}
