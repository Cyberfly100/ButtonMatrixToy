// Keeps the Settings in the browser, as the handheld toy does through power loss.

// Other pages at the same address share the storage, so the name says whose it is.
const STORAGE_KEY = 'ButtonMatrixToy.settings';

const NOTHING_SAVED = { mode: 0, brightness: 0, bestScores: [], picture: [] };

// The Toy takes these as bytes. Others could wrap to one that exists.
function isByte(value) {
  return Number.isInteger(value) && value >= 0 && value <= 255;
}

// Damaged ones are 0, which stands for no Best Score, and for a dark Key of the
// Picture.
function bytesOf(values) {
  if (!Array.isArray(values)) return [];
  return values.map((value) => (isByte(value) ? value : 0));
}

// Whether the Mode, the level and the colors of the Picture exist, and whether
// the Best Scores are possible, is left to the Toy. Earlier versions did not
// save the Picture, and the first ones no Best Scores either.
export function loadSettings() {
  try {
    const { mode, brightness, bestScores, picture } =
      JSON.parse(localStorage.getItem(STORAGE_KEY));
    if (isByte(mode) && isByte(brightness)) {
      return {
        mode,
        brightness,
        bestScores: bytesOf(bestScores),
        picture: bytesOf(picture),
      };
    }
  } catch {
    // Nothing is saved, it is damaged, or the browser does not allow storage.
  }
  return NOTHING_SAVED;
}

export function saveSettings({ mode, brightness, bestScores, picture }) {
  try {
    localStorage.setItem(
      STORAGE_KEY, JSON.stringify({ mode, brightness, bestScores, picture }));
  } catch {
    // The storage is full or not allowed. The toy plays on without it.
  }
}
