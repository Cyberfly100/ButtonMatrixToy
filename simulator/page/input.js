// Turns what the player does on the page into Key events.

const CORNERS = [0, 3, 12, 15];

// How long the "Menu" button still presses the corners once they have settled.
const MENU_PRESS_MARGIN_MS = 10;

// The Key of each keyboard key. These codes go by position and are named after
// the US layout, so `KeyZ` is the bottom left one on every keyboard.
const KEYBOARD = new Map([
  'Digit1', 'Digit2', 'Digit3', 'Digit4',
  'KeyQ', 'KeyW', 'KeyE', 'KeyR',
  'KeyA', 'KeyS', 'KeyD', 'KeyF',
  'KeyZ', 'KeyX', 'KeyC', 'KeyV',
].map((code, key) => [code, key]));

// Who holds which Key. A holder is anything that can hold one Key, such as a
// finger. A Key is pressed when its first holder takes it, and released when its
// last one lets go. `press` and `release` take the number of a Key.
export class Holds {
  #keyByHolder = new Map();
  #press;
  #release;

  constructor({ press, release }) {
    this.#press = press;
    this.#release = release;
  }

  // Does nothing if the holder already holds a Key.
  hold(holder, key) {
    if (this.#keyByHolder.has(holder)) return;
    const isFirst = !this.#isHeld(key);
    this.#keyByHolder.set(holder, key);
    if (isFirst) this.#press(key);
  }

  // Does nothing if the holder holds no Key, or no longer does.
  letGo(holder) {
    if (!this.#keyByHolder.has(holder)) return;
    const key = this.#keyByHolder.get(holder);
    this.#keyByHolder.delete(holder);
    if (!this.#isHeld(key)) this.#release(key);
  }

  letGoAll() {
    for (const holder of [...this.#keyByHolder.keys()]) this.letGo(holder);
  }

  #isHeld(key) {
    return [...this.#keyByHolder.values()].includes(key);
  }
}

// For mouse and touch. Each pointer holds the Key it went down on until it is
// lifted, wherever that happens.
export function listenToPointers(grid, keys, holds) {
  const holder = ({ pointerId }) => `pointer ${pointerId}`;
  const letGo = (event) => holds.letGo(holder(event));
  const press = (event) => {
    // While the grid has captured the pointer, it is the target everywhere.
    const key = keys.indexOf(
      document.elementFromPoint(event.clientX, event.clientY));
    if (key < 0) return;
    // Sends the later events here too, even from outside the page.
    grid.setPointerCapture(event.pointerId);
    holds.hold(holder(event), key);
  };

  grid.addEventListener('pointerdown', (event) => {
    if (event.button === 0) press(event);
  });
  grid.addEventListener('pointerup', letGo);
  grid.addEventListener('pointercancel', letGo);
  grid.addEventListener('lostpointercapture', (event) => {
    // A finger is first captured by the Key it touches, which then loses it to
    // the grid.
    if (event.target === grid) letGo(event);
  });
  // While another mouse button is down, the left one only causes a pointermove.
  // Its `button` is 0 then, but -1 if the pointer really just moved.
  grid.addEventListener('pointermove', (event) => {
    if (!(event.buttons & 1)) letGo(event);
    else if (event.button === 0) press(event);
  });
  // It would take the pointer away while it holds a Key.
  grid.addEventListener('contextmenu', (event) => event.preventDefault());
  // Style alone does not keep every phone from zooming or selecting text near
  // the grid.
  grid.addEventListener('touchstart', (event) => event.preventDefault(),
    { passive: false });
}

export function listenToKeyboard(holds) {
  addEventListener('keydown', (event) => {
    // macOS does not report keys that are lifted while Meta is down.
    if (event.metaKey) KEYBOARD.forEach((_, code) => holds.letGo(code));
    if (event.ctrlKey || event.altKey || event.metaKey) return;
    if (!KEYBOARD.has(event.code)) return;
    event.preventDefault();  // some browsers search the page for typed text
    if (!event.repeat) holds.hold(event.code, KEYBOARD.get(event.code));
  });
  addEventListener('keyup', (event) => holds.letGo(event.code));
}

// Opens the Menu, or cancels it if it is open, as the corners do on the toy.
// `settlingMs` is how long a Key of the Toy takes to settle.
export function listenToMenuButton(button, holds, settlingMs) {
  button.addEventListener('click', () => {
    // New holders for each click, so that it only ever lets go of its own.
    const holders = CORNERS.map((key) => ({ key }));
    holders.forEach((holder) => holds.hold(holder, holder.key));
    setTimeout(() => holders.forEach((holder) => holds.letGo(holder)),
      settlingMs + MENU_PRESS_MARGIN_MS);
  });
  // Holding Enter would click again and again.
  button.addEventListener('keydown', (event) => {
    if (event.repeat) event.preventDefault();
  });
}

// The page does not hear about anything lifted while the player is elsewhere.
export function letGoWhenAway(holds) {
  addEventListener('blur', () => holds.letGoAll());
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) holds.letGoAll();
  });
}
