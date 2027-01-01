// Shows a frame on the Keys of the page.

// What a dark Key reflects, as linear light. A Key's own light adds to it.
const SURFACE = 0.008;

// How much weaker the glow of a dim light is than that of a full one. The eye
// sees dim lights on the toy far better than the same light on a screen, so this
// is well below 1, which would be in proportion.
const GLOW_EXPONENT = 0.45;

// From linear light to what a screen takes, both from 0 to 1.
function toSrgb(linear) {
  return linear <= 0.0031308
    ? 12.92 * linear
    : 1.055 * linear ** (1 / 2.4) - 0.055;
}

function cssColor(linear, alpha = 1) {
  const channels = linear.map(
    (channel) => (255 * toSrgb(Math.min(channel, 1))).toFixed(1));
  return `rgb(${channels.join(' ')} / ${alpha.toFixed(3)})`;
}

// `frame` has red, green and blue of each Key in turn, from 0 to 255, and
// `brightness` is how much of them to show, up to 1. Both are linear light.
export function showLights(keys, frame, brightness) {
  keys.forEach((key, i) => {
    const light = [0, 1, 2].map(
      (channel) => frame[3 * i + channel] / 255 * brightness);
    const strongest = Math.max(...light);
    const hue = light.map((channel) => channel / (strongest || 1));
    setColor(key, '--surface', cssColor(light.map((c) => c + SURFACE)));
    setColor(key, '--glow', cssColor(hue, strongest ** GLOW_EXPONENT));
  });
}

// Leaves unchanged colors alone, so that the browser only redraws what changes.
function setColor(key, property, color) {
  if (key.style.getPropertyValue(property) !== color) {
    key.style.setProperty(property, color);
  }
}
