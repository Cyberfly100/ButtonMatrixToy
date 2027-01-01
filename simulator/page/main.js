// The page of the Simulator: switches the Toy on, passes it Key events and the
// time, and shows its lights.

import { now } from './clock.js';
import { listenToMenuButton, listenToPointers } from './input.js';
import { showLights } from './lights.js';
import createSimulator from './simulator.mjs';

const NOTHING_SAVED = { mode: 0, brightness: 0 };
const SEED_LIMIT = 2 ** 32;

// A new one each time, unless the address has one, as in `?seed=123`.
function chooseSeed() {
  const wanted = new URLSearchParams(location.search).get('seed');
  if (/^[0-9]+$/.test(wanted) && Number(wanted) < SEED_LIMIT) {
    return Number(wanted);
  }
  return crypto.getRandomValues(new Uint32Array(1))[0];
}

const grid = document.getElementById('grid');
const keys = [...grid.children];
const simulator = await createSimulator();

simulator.start(chooseSeed(), NOTHING_SAVED, now());

const keyEvents = {
  press: (key) => simulator.keyPressed(key, now()),
  release: (key) => simulator.keyReleased(key, now()),
};
listenToPointers(grid, keys, keyEvents);
listenToMenuButton(document.getElementById('menu'), keyEvents);

function step() {
  simulator.update(now());
  showLights(keys, simulator.frame(), simulator.brightness());
  requestAnimationFrame(step);
}
step();
