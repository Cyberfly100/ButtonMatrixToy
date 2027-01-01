// The page of the Simulator: switches the Toy on, passes it Key events and the
// time, shows its lights and the name of its Mode, and keeps its Settings.

import { now } from './clock.js';
import {
  Holds, letGoWhenAway, listenToKeyboard, listenToMenuButton, listenToPointers,
} from './input.js';
import { showLights } from './lights.js';
import { loadSettings, saveSettings } from './settings.js';
import createSimulator from './simulator.mjs';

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
const modeName = document.getElementById('mode');
const simulator = await createSimulator();

// Like the Toy, takes a Mode that does not exist as Mode 1.
function showModeName(number) {
  const exists = number >= 1 && number <= simulator.modeCount();
  modeName.textContent = simulator.modeName(exists ? number : 1);
}

const saved = loadSettings();
simulator.start(chooseSeed(), saved, now());
showModeName(saved.mode);

const holds = new Holds({
  press: (key) => simulator.keyPressed(key, now()),
  release: (key) => simulator.keyReleased(key, now()),
});
listenToPointers(grid, keys, holds);
listenToKeyboard(holds);
listenToMenuButton(
  document.getElementById('menu'), holds, simulator.settlingMs());
letGoWhenAway(holds);

function step() {
  simulator.update(now());
  showLights(keys, simulator.frame(), simulator.brightness());
  // There is one whenever another Mode was chosen, among other reasons.
  const toSave = simulator.takeSaveRequest();
  if (toSave) {
    saveSettings(toSave);
    showModeName(toSave.mode);
  }
  requestAnimationFrame(step);
}
step();
