// Tests the compiled Simulator module, without the page. Build it first with
// `simulator/build.sh`, then run `node --test simulator/test/*.mjs`.

import assert from 'node:assert/strict';
import { test } from 'node:test';

import createSimulator from '../build/simulator.mjs';

const SEED = 1;
const NOTHING_SAVED = { mode: 0, brightness: 0 };

const simulator = await createSimulator();

// The numbers of the Keys that are lit.
function litKeys() {
  const frame = simulator.frame();
  return [...Array(16).keys()].filter((key) =>
    frame.subarray(3 * key, 3 * key + 3).some((channel) => channel > 0));
}

test('a press lights a Key in Fade', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  simulator.update(1010);
  assert.deepEqual(litKeys(), []);
  simulator.keyPressed(5, 1020);
  simulator.update(1030);
  assert.deepEqual(litKeys(), [5]);
});

const CORNERS = [0, 3, 12, 15];

// A Key's contact has to settle before its next change counts at once.
const SETTLING_MS = simulator.settlingMs();

// Returns when the Menu is open and ready for input.
function openMenu(now) {
  for (const key of CORNERS) simulator.keyPressed(key, now);
  for (const key of CORNERS) simulator.keyReleased(key, now + SETTLING_MS);
  const ready = now + 2 * SETTLING_MS;
  simulator.update(ready);
  return ready;
}

test('the four corners open the Menu, with a lit Key per Mode and per level', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  openMenu(1000);
  assert.ok(simulator.modeCount() >= 8);
  const modeKeys = [...Array(simulator.modeCount()).keys()];
  assert.deepEqual(litKeys(), [...modeKeys, 12, 13, 14, 15]);
});

test('choosing another Mode gives one save request', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  const now = openMenu(1000);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.keyPressed(1, now);
  assert.deepEqual(simulator.takeSaveRequest(), { mode: 2, brightness: 4 });
  simulator.update(now + 10);
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('choosing another Brightness applies at once, and is saved once the Menu has closed', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  const now = openMenu(1000);
  assert.equal(simulator.brightness(), 1);
  simulator.keyPressed(13, now);
  simulator.update(now + 9999);
  assert.equal(simulator.brightness(), 0.25);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.update(now + 10000);  // nothing was pressed for so long
  assert.deepEqual(litKeys(), []);
  assert.deepEqual(simulator.takeSaveRequest(), { mode: 1, brightness: 2 });
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('starts in the saved Mode and at the saved Brightness', () => {
  simulator.start(SEED, { mode: 5, brightness: 2 }, 1000);
  simulator.update(1000);
  assert.equal(litKeys().length, 16);  // the first Panel of Pairs
  assert.equal(simulator.brightness(), 0.25);
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('a Puzzle of Lights Out is solved by one press, and another follows', () => {
  simulator.start(SEED, { mode: 7, brightness: 4 }, 1000);
  simulator.update(1000);
  const puzzle = litKeys();
  // Only the middle of these Keys has all the others next to it.
  const isNextTo = (a, b) =>
    Math.abs(a % 4 - b % 4) + Math.abs((a >> 2) - (b >> 2)) <= 1;
  const solution = [...Array(16).keys()].find((key) =>
    puzzle.length === [...Array(16).keys()].filter((other) =>
      isNextTo(key, other)).length &&
    puzzle.every((other) => isNextTo(key, other)));
  simulator.keyPressed(solution, 1010);
  simulator.update(2010);  // after the ripple
  assert.deepEqual(litKeys(), []);
  simulator.update(2509);
  assert.deepEqual(litKeys(), []);
  simulator.update(2510);
  assert.notDeepEqual(litKeys(), []);
});

test('a press sends a Wave over the grid in Ripples, which then is dark again', () => {
  simulator.start(SEED, { mode: 8, brightness: 4 }, 1000);
  simulator.update(1000);
  assert.deepEqual(litKeys(), []);
  simulator.keyPressed(0, 1010);
  simulator.update(1010);
  assert.deepEqual(litKeys(), [0]);
  simulator.update(1010 + 990);
  assert.ok(!litKeys().includes(0));
  assert.ok(!litKeys().includes(15));
  simulator.update(1010 + 1010);  // one second from corner to corner
  assert.ok(litKeys().includes(15));
  simulator.update(1010 + 1400);
  assert.deepEqual(litKeys(), []);
});

test('every Mode has a name', () => {
  const names = [];
  for (let mode = 1; mode <= simulator.modeCount(); mode++) {
    names.push(simulator.modeName(mode));
  }
  assert.deepEqual(names.slice(0, 8),
    ['Fade', 'Snake', 'Simon', 'Spot', 'Pairs', 'Memory', 'Lights Out',
      'Ripples']);
  assert.ok(names.every((name) => name.length > 0));
});

test('the seed determines the randomness', () => {
  const panel = (seed) => {
    simulator.start(seed, { mode: 5, brightness: 4 }, 1000);
    simulator.update(1000);
    return [...simulator.frame()];
  };
  assert.deepEqual(panel(4294967295), panel(4294967295));
  assert.notDeepEqual(panel(4294967295), panel(0));
});
