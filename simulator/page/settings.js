// Keeps the Settings in the browser, as the handheld toy does through power loss.

// Other pages at the same address share the storage, so the name says whose it is.
const STORAGE_KEY = 'ButtonMatrixToy.settings';

const NOTHING_SAVED = { mode: 0, brightness: 0, bestScores: [] };

// The Toy takes these as bytes. Others could wrap to one that exists.
function isByte(value) {
  return Number.isInteger(value) && value >= 0 && value <= 255;
}

// Whether the Mode and the level exist, and whether the Best Scores are
// possible, is left to the Toy. Earlier versions did not save any Best Scores.
export function loadSettings() {
  try {
    const { mode, brightness, bestScores } =
      JSON.parse(localStorage.getItem(STORAGE_KEY));
    if (isByte(mode) && isByte(brightness)) {
      const scores = Array.isArray(bestScores) ? bestScores : [];
      return {
        mode,
        brightness,
        bestScores: scores.map((score) => (isByte(score) ? score : 0)),
      };
    }
  } catch {
    // Nothing is saved, it is damaged, or the browser does not allow storage.
  }
  return NOTHING_SAVED;
}

export function saveSettings({ mode, brightness, bestScores }) {
  try {
    localStorage.setItem(
      STORAGE_KEY, JSON.stringify({ mode, brightness, bestScores }));
  } catch {
    // The storage is full or not allowed. The toy plays on without it.
  }
}
