// Tests the compiled Simulator module, without the page. Build it first with
// `simulator/build.sh`, then run `node --test simulator/test/*.mjs`.

import assert from 'node:assert/strict';
import { test } from 'node:test';

import createSimulator from '../build/simulator.mjs';

const SEED = 1;
const NO_BEST_SCORES = Array(12).fill(0);
const EMPTY_PICTURE = Array(16).fill(0);
const NOTHING_SAVED = { mode: 0, brightness: 0, bestScores: [], picture: [] };

function savedMode(mode, brightness = 4) {
  return { ...NOTHING_SAVED, mode, brightness };
}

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

test('the four corners open the Menu, with a lit Key per Mode and one for the Brightness', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  openMenu(1000);
  assert.ok(simulator.modeCount() >= 12);
  const modeKeys = [...Array(simulator.modeCount()).keys()];
  assert.deepEqual(litKeys(), [...modeKeys, 15]);
});

test('choosing another Mode gives one save request', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  const now = openMenu(1000);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.keyPressed(1, now);
  assert.deepEqual(simulator.takeSaveRequest(),
    {
      mode: 2, brightness: 4, bestScores: NO_BEST_SCORES,
      picture: EMPTY_PICTURE,
    });
  simulator.update(now + 10);
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('the last Key of the Menu leads to the Brightness, which applies at once and is saved once the Menu has closed', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  let now = openMenu(1000);
  simulator.keyPressed(15, now);
  now += SETTLING_MS;
  simulator.keyReleased(15, now);
  assert.equal(litKeys().length, 16);  // the levels below a rainbow
  assert.equal(simulator.brightness(), 1);
  now += 5000;
  simulator.keyPressed(13, now);
  simulator.update(now + 9999);
  assert.equal(litKeys().length, 16);
  assert.equal(simulator.brightness(), 0.25);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.update(now + 10000);  // nothing was pressed for so long
  assert.deepEqual(litKeys(), []);
  assert.deepEqual(simulator.takeSaveRequest(),
    {
      mode: 1, brightness: 2, bestScores: NO_BEST_SCORES,
      picture: EMPTY_PICTURE,
    });
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('the rainbow above the levels stands still and leads back to the Menu', () => {
  simulator.start(SEED, NOTHING_SAVED, 1000);
  let now = openMenu(1000);
  const menu = [...simulator.frame()];
  simulator.keyPressed(15, now);
  now += SETTLING_MS;
  simulator.keyReleased(15, now);
  const rainbow = () => [...simulator.frame().subarray(0, 3 * 12)];
  const shown = rainbow();
  simulator.keyPressed(13, now + 100);
  simulator.keyReleased(13, now + 200);
  simulator.update(now + 900);
  assert.deepEqual(rainbow(), shown);
  simulator.keyPressed(6, now + 1000);
  assert.deepEqual([...simulator.frame()], menu);
  simulator.keyReleased(6, now + 1100);
  assert.deepEqual([...simulator.frame()], menu);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.keyPressed(1, now + 1200);  // Snake
  assert.deepEqual(simulator.takeSaveRequest(),
    {
      mode: 2, brightness: 2, bestScores: NO_BEST_SCORES,
      picture: EMPTY_PICTURE,
    });
});

test('starts in the saved Mode and at the saved Brightness', () => {
  simulator.start(SEED, savedMode(5, 2), 1000);
  simulator.update(1000);
  assert.equal(litKeys().length, 16);  // the first Panel of Pairs
  assert.equal(simulator.brightness(), 0.25);
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('a Puzzle of Lights Out is solved by one press, and another follows', () => {
  simulator.start(SEED, savedMode(7), 1000);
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
  simulator.start(SEED, savedMode(8), 1000);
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

test('a Mole lights up in Whack, and a hit makes it flash and go dark', () => {
  simulator.start(SEED, savedMode(9), 1000);
  simulator.update(1999);
  assert.deepEqual(litKeys(), []);
  simulator.update(2000);
  const [mole, ...others] = litKeys();
  assert.deepEqual(others, []);
  const colorOfMole = () =>
    [...simulator.frame().subarray(3 * mole, 3 * mole + 3)];
  assert.deepEqual(colorOfMole(), [0, 255, 0]);
  simulator.keyPressed(mole, 2300);
  simulator.update(2301);
  assert.deepEqual(litKeys(), [mole]);
  assert.ok(colorOfMole().every((channel) => channel > 100));
  simulator.update(2300 + 150);
  assert.deepEqual(litKeys(), []);
});

test('the first press after the Signal gets the point in Duel', () => {
  simulator.start(SEED, savedMode(10), 1000);
  simulator.update(1000);
  const colorOf = (key) =>
    [...simulator.frame().subarray(3 * key, 3 * key + 3)].join();
  const isSignal = () =>
    [...Array(16).keys()].every((key) => colorOf(key) === '0,255,0');
  assert.equal(litKeys().length, 16);  // both halves glow
  simulator.keyPressed(5, 1100);
  simulator.keyPressed(6, 1200);
  let now = 2200;
  simulator.update(now);
  assert.deepEqual(litKeys(), []);
  while (!isSignal() && now < 10000) simulator.update(++now);
  assert.ok(isSignal());
  simulator.keyPressed(7, now);
  simulator.update(now + 5);  // it could have been a tie until then
  assert.deepEqual(litKeys(), [2, 3, 6, 7, 10, 11, 14, 15]);
  simulator.update(now + 505);
  assert.deepEqual(litKeys(), [3]);  // the first point
});

test('the Area takes in the Keys of a touching color in Flood', () => {
  simulator.start(SEED, savedMode(11), 1000);
  simulator.update(1000);
  const colorOf = (key) =>
    [...simulator.frame().subarray(3 * key, 3 * key + 3)].join();
  const colors = () => [...Array(16).keys()].map(colorOf);
  const puzzle = colors();
  assert.equal(new Set(puzzle).size, 3);
  simulator.update(1750);  // the Area is at its darkest
  const area = [...Array(16).keys()].filter((key) =>
    colorOf(key) !== puzzle[key]);
  assert.ok(area.length > 0);
  const isNextTo = (a, b) =>
    Math.abs(a % 4 - b % 4) + Math.abs((a >> 2) - (b >> 2)) === 1;
  const touching = [...Array(16).keys()].find((key) =>
    !area.includes(key) && area.some((other) => isNextTo(key, other)));
  simulator.keyPressed(touching, 1800);
  simulator.update(1800 + 250);  // the new color has spread
  const expected = puzzle.map((color, key) =>
    area.includes(key) ? puzzle[touching] : color);
  assert.deepEqual(colors(), expected);
  simulator.update(1800 + 250 + 750);
  for (const key of [...area, touching]) {
    assert.notEqual(colorOf(key), expected[key]);
  }
});

test('Paint shows its colors, paints, and keeps the Picture meanwhile', () => {
  simulator.start(SEED, savedMode(12), 1000);
  const colorOf = (key) =>
    [...simulator.frame().subarray(3 * key, 3 * key + 3)].join();
  simulator.update(1999);
  assert.deepEqual(litKeys(), [0, 1, 2, 3, 4, 5, 6, 7]);
  assert.equal(new Set(litKeys().map(colorOf)).size, 8);
  const [red, orange] = [colorOf(0), colorOf(1)];
  simulator.update(2000);
  assert.deepEqual(litKeys(), []);

  simulator.keyPressed(5, 3000);
  simulator.keyReleased(5, 3100);
  simulator.keyPressed(6, 3200);
  simulator.keyReleased(6, 3300);
  simulator.keyPressed(6, 3400);
  simulator.keyReleased(6, 3500);
  simulator.keyPressed(1, openMenu(4000));  // Snake
  simulator.keyReleased(1, 4500);
  simulator.update(4600);
  assert.equal(litKeys().length, 3);
  simulator.keyPressed(11, openMenu(5000));
  simulator.update(5500);
  assert.deepEqual(litKeys(), [5, 6]);
  assert.deepEqual([colorOf(5), colorOf(6)], [red, orange]);
});

test('the Picture is saved after ten seconds, and shown after a restart', () => {
  simulator.start(SEED, savedMode(12), 1000);
  simulator.keyPressed(5, 2000);
  simulator.keyReleased(5, 2100);
  simulator.keyPressed(15, 3000);
  simulator.keyReleased(15, 3100);
  simulator.keyPressed(15, 4000);
  simulator.keyReleased(15, 4100);
  simulator.update(4000 + 9999);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.update(4000 + 10000);
  const shown = [...simulator.frame()];
  const saved = simulator.takeSaveRequest();
  const picture = Array(16).fill(0);
  picture[5] = 1;
  picture[15] = 2;
  assert.deepEqual(saved,
    { mode: 12, brightness: 4, bestScores: NO_BEST_SCORES, picture });
  assert.equal(simulator.takeSaveRequest(), undefined);

  simulator.start(SEED, saved, 1000);
  simulator.update(1000);
  assert.deepEqual([...simulator.frame()], shown);
});

test('missing Keys of the Picture and colors that do not exist are dark', () => {
  simulator.start(SEED,
    { ...savedMode(12), picture: [0, 9, 255, 8, 1] }, 1000);
  simulator.update(1000);
  assert.deepEqual(litKeys(), [3, 4]);
});

test('a new Best Score is saved with the others, and then blinks', () => {
  simulator.start(
    SEED,
    {
      mode: 4, brightness: 4, bestScores: [0, 0, 7, 0, 0, 16], picture: [3],
    },
    1000);
  const colorOf = (key) =>
    [...simulator.frame().subarray(3 * key, 3 * key + 3)].join();
  // Presses a Key of Spot that shows the Target, or one that does not. Starts
  // when the Target appears.
  const choose = (now, right) => {
    simulator.update(now);
    const target = colorOf(0);
    simulator.update(now + 1500);
    simulator.keyPressed([...Array(16).keys()].find((key) =>
      (colorOf(key) === target) === right), now + 1500);
  };
  choose(2000, true);
  choose(4500, false);
  simulator.update(6000 + 1999);
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.update(6000 + 2000);  // after the Mistake
  const saved = simulator.takeSaveRequest();
  assert.deepEqual(saved,
    {
      mode: 4,
      brightness: 4,
      bestScores: [0, 0, 7, 1, 0, 16, 0, 0, 0, 0, 0, 0],
      picture: [3, ...Array(15).fill(0)],
    });
  assert.equal(simulator.takeSaveRequest(), undefined);
  simulator.update(8000 + 2000);  // after the count-up
  assert.ok(!litKeys().includes(0));
  simulator.update(8000 + 2500);
  assert.ok(litKeys().includes(0));

  simulator.start(SEED, saved, 1000);
  choose(2000, false);
  simulator.update(3500 + 2000);
  assert.ok(litKeys().includes(0));
  simulator.update(3500 + 2500);
  assert.notEqual(colorOf(0), '0,255,0');
  assert.equal(simulator.takeSaveRequest(), undefined);
});

test('the lights stay on however long nothing is pressed', () => {
  simulator.start(SEED, savedMode(5), 0);  // Pairs, which is never dark
  const MINUTE_MS = 60 * 1000;
  for (let now = 0; now <= 10 * MINUTE_MS; now += 1000) {
    simulator.update(now);
    assert.equal(simulator.brightness(), 1);
    assert.equal(litKeys().length, 16);
  }
});

test('every Mode has a name', () => {
  const names = [];
  for (let mode = 1; mode <= simulator.modeCount(); mode++) {
    names.push(simulator.modeName(mode));
  }
  assert.deepEqual(names.slice(0, 12),
    ['Fade', 'Snake', 'Simon', 'Spot', 'Pairs', 'Memory', 'Lights Out',
      'Ripples', 'Whack', 'Duel', 'Flood', 'Paint']);
  assert.ok(names.every((name) => name.length > 0));
});

test('the current Mode is the saved one, or Mode 1 if that does not exist', () => {
  for (const [saved, current] of [[0, 1], [1, 1], [5, 5], [12, 12],
    [simulator.modeCount() + 1, 1], [255, 1]]) {
    simulator.start(SEED, savedMode(saved), 1000);
    assert.equal(simulator.currentMode(), current);
  }
});

test('the current Mode only changes when another is chosen in the Menu', () => {
  simulator.start(SEED, savedMode(5), 1000);
  let now = openMenu(1000);
  assert.equal(simulator.currentMode(), 5);
  simulator.keyPressed(1, now);
  assert.equal(simulator.currentMode(), 2);
  simulator.keyReleased(1, now + 100);

  now = openMenu(now + 200);
  assert.equal(simulator.currentMode(), 2);
  for (const key of CORNERS) simulator.keyPressed(key, now);  // cancels
  assert.equal(simulator.currentMode(), 2);
  for (const key of CORNERS) simulator.keyReleased(key, now + 100);

  now = openMenu(now + 200);
  simulator.update(now + 9999);
  assert.equal(simulator.currentMode(), 2);
  simulator.update(now + 10000);  // the timeout
  assert.equal(simulator.currentMode(), 2);
});

test('the seed determines the randomness', () => {
  const panel = (seed) => {
    simulator.start(seed, savedMode(5), 1000);
    simulator.update(1000);
    return [...simulator.frame()];
  };
  assert.deepEqual(panel(4294967295), panel(4294967295));
  assert.notDeepEqual(panel(4294967295), panel(0));
});
