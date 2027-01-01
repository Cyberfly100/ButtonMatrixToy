// Turns what the player does on the page into Key events. `press` and `release`
// take the number of a Key. Releasing a Key that is not down does no harm.

const CORNERS = [0, 3, 12, 15];

// Slightly longer than a Key of the Toy takes to settle.
const MENU_PRESS_MS = 40;

// Each pointer holds the Key it went down on until it is lifted, wherever that
// happens.
export function listenToPointers(grid, keys, { press, release }) {
  const heldKeys = new Map();  // by pointer

  const letGo = ({ pointerId }) => {
    if (!heldKeys.has(pointerId)) return;
    release(heldKeys.get(pointerId));
    heldKeys.delete(pointerId);
  };

  grid.addEventListener('pointerdown', (event) => {
    const key = keys.indexOf(event.target);
    if (key < 0 || event.button !== 0) return;
    // Sends the later events here too, even from outside the page.
    grid.setPointerCapture(event.pointerId);
    heldKeys.set(event.pointerId, key);
    press(key);
  });
  grid.addEventListener('pointerup', letGo);
  grid.addEventListener('pointercancel', letGo);
  grid.addEventListener('lostpointercapture', letGo);
  // If another mouse button is still down, there is no pointerup.
  grid.addEventListener('pointermove', (event) => {
    if (!(event.buttons & 1)) letGo(event);
  });
  // It would take the pointer away while it holds a Key.
  grid.addEventListener('contextmenu', (event) => event.preventDefault());
}

// Opens the Menu, or cancels it if it is open, as the corners do on the toy.
export function listenToMenuButton(button, { press, release }) {
  button.addEventListener('click', () => {
    CORNERS.forEach(press);
    setTimeout(() => CORNERS.forEach(release), MENU_PRESS_MS);
  });
}
