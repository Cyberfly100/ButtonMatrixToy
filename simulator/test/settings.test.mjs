// Tests how the page keeps the Settings, with a stand-in for the browser's
// storage.

import assert from 'node:assert/strict';
import { beforeEach, test } from 'node:test';

import { loadSettings, saveSettings } from '../build/settings.js';

const STORAGE_KEY = 'ButtonMatrixToy.settings';

let stored;
beforeEach(() => {
  stored = new Map();
  globalThis.localStorage = {
    getItem: (key) => stored.get(key) ?? null,
    setItem: (key, value) => stored.set(key, value),
  };
});

test('saved Settings are loaded again', () => {
  const settings = {
    mode: 4, brightness: 2, bestScores: [0, 0, 7, 32], picture: [0, 8, 1],
  };
  saveSettings(settings);
  assert.deepEqual(loadSettings(), settings);
});

test('Settings saved by an earlier version stay, and the rest is empty', () => {
  stored.set(STORAGE_KEY, '{"mode":3,"brightness":2}');
  assert.deepEqual(loadSettings(),
    { mode: 3, brightness: 2, bestScores: [], picture: [] });
  stored.set(STORAGE_KEY,
    '{"mode":3,"brightness":2,"bestScores":[0,0,7,32]}');
  assert.deepEqual(loadSettings(),
    { mode: 3, brightness: 2, bestScores: [0, 0, 7, 32], picture: [] });
});

test('damaged Best Scores count as none, and the rest is kept', () => {
  const load = (bestScores) => {
    stored.set(STORAGE_KEY,
      JSON.stringify({ mode: 3, brightness: 2, bestScores }));
    return loadSettings();
  };
  assert.deepEqual(load([7, 256, -1, 1.5, '8', null, 9]),
    {
      mode: 3, brightness: 2, bestScores: [7, 0, 0, 0, 0, 0, 9], picture: [],
    });
  for (const damaged of [null, 5, 'x', { length: 3 }]) {
    assert.deepEqual(load(damaged),
      { mode: 3, brightness: 2, bestScores: [], picture: [] });
  }
});

test('damaged Keys of the Picture are dark, and the rest is kept', () => {
  const load = (picture) => {
    stored.set(STORAGE_KEY,
      JSON.stringify({ mode: 12, brightness: 2, bestScores: [5], picture }));
    return loadSettings();
  };
  assert.deepEqual(load([7, 256, -1, 1.5, '8', null, 257, 2]),
    {
      mode: 12, brightness: 2, bestScores: [5],
      picture: [7, 0, 0, 0, 0, 0, 0, 2],
    });
  for (const damaged of [null, 5, 'x', { length: 3 }]) {
    assert.deepEqual(load(damaged),
      { mode: 12, brightness: 2, bestScores: [5], picture: [] });
  }
});

test('without valid Settings there are none', () => {
  const none = { mode: 0, brightness: 0, bestScores: [], picture: [] };
  assert.deepEqual(loadSettings(), none);
  for (const damaged of ['', 'null', '{}', '{"mode":300,"brightness":1}']) {
    stored.set(STORAGE_KEY, damaged);
    assert.deepEqual(loadSettings(), none);
  }
});
