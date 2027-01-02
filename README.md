# Button Matrix Toy

Sixteen light-up buttons, twelve small games, and no screen. You hold it in your hands, press things, and it lights up.

**[Play it in your browser](https://cyberfly100.github.io/ButtonMatrixToy/)**. The page runs the same C++ code as the real toy, compiled to WebAssembly. It works with a mouse, a keyboard or your fingers.

| Menu | Brightness | Snake | Pairs | Memory |
|:---:|:---:|:---:|:---:|:---:|
| ![The Menu, with twelve colored keys for the games and a white one in the bottom right corner for the brightness](docs/images/menu.png) | ![The brightness screen, with four white keys for the levels at the top and a rainbow below them](docs/images/brightness.png) | ![Snake, with a red head and a green body](docs/images/snake.png) | ![Pairs, with three of the eight colors already cleared](docs/images/pairs.png) | ![Memory, with two different colors uncovered](docs/images/memory.png) |

## What you can play

1. **Fade**: Press a key and it lights up, then fades. There is nothing to win.
2. **Snake**: A snake wanders around by itself. Hit its red head. Every catch makes it faster, and three misses in a row slow it back down.
3. **Simon**: Watch the sequence, then repeat it. It gets one key longer each time, up to 32.
4. **Spot**: Remember the color you are shown, then find it among the others. They get harder to tell apart as you go.
5. **Pairs**: Find the two keys with the same color until the grid is empty. The next grid uses colors that are closer together.
6. **Memory**: The same idea, but the colors stay hidden until you press them. You start with 16 points and only lose one for a mismatch you could have avoided. Bad luck is free.
7. **Lights Out**: Turn all keys dark. Each press flips a key and the ones right next to it, between lit and dark. Use as few presses as possible and you get a rainbow. If you are stuck, wait 30 seconds for a hint.
8. **Ripples**: Every press sends a ring of color across the grid, and the colors mix where rings meet. There is nothing to win here either.
9. **Whack**: Press the green keys before they go dark, and leave the red ones alone. Two may slip away; the third ends the game, and so does a red one you press. Every fifth hit is a point, and it gets faster all the way to the last one, number 160.
10. **Duel**: For two players, one on the left half of the keys and one on the right. Press one of yours when you are ready. Then wait in the dark until all keys turn green: whoever presses first gets a point. Other colors are only there to fool you, and if you press too early, the point goes to the other player. Five points win. If you both press at practically the same time, nobody gets one. In the browser, you need a keyboard or a touch screen for this.
11. **Flood**: Turn the whole grid into one color. The keys that breathe are yours, starting from one corner. Press any key of a color next to them, and yours take on that color and swallow the keys of it that they touch. There is no way to lose, but use as few presses as possible and you get a rainbow. If you needed more, the same puzzle comes back once for a second try. It starts with three colors and goes up to six. If you are stuck, wait 30 seconds for a hint: a key of the best color to press next, which breathes white.
12. **Paint**: Color the keys as you like. Press a key to give it the color you used last, and press it again for the next one. There are eight: red, orange, yellow, green, turquoise, blue, violet and white. You start with red. Hold a key to make it dark again, or several at once; your color stays the same. Hold a single key for three seconds to clear the whole picture. It flickers during the last second, so that you can still let go. Your picture stays while you play something else, and also when you switch the toy off. For that, leave it alone for ten seconds or open the menu first, as this is when the toy saves it.

Simon, Spot, Memory and Whack show your score on the keys: one colored key per point. Above 16, all keys are lit, and the ones that keep changing color count the extra points.

The key that blinks there is your best score in that game: in its own color up to 16, in changing colors above. When you beat it, your score first counts up key by key and flashes.

## Switching games

Hold all four corners, then let go. The colored keys at the top are the games, in the order above. Press the corners again to go back without choosing, or wait ten seconds.

The white key in the bottom right corner is for the brightness. It leads to four white keys at the top, from dim on the left to bright on the right, and the one that breathes is the current level. Try as many as you like: each one applies at once. The rainbow below them shows how bright your games will be. Press any key of it to go back to the menu and choose a game. To go straight back to the one you were playing, press the corners or wait ten seconds. The level stays either way.

The toy remembers your game, the brightness, your best scores and your picture when you switch it off. The browser version keeps its own. In the browser there is also a Menu button, because a mouse can't hold four corners at once.

## When you put it down

After two minutes without a press, or ten in Paint, the real toy fades out and goes to sleep. Press any key to wake it up. That press does nothing else, and your game goes on exactly where it was. The browser version never goes dark.

On the battery or a plain charger, its processor stops as well, so that the battery lasts longer. The small lights under the keys still use some power even when they are dark, so for longer breaks, use the switch.

## Building a real one

The hardware is Adafruit's [4x4 NeoTrellis Feather M4 kit](https://www.adafruit.com/product/4352). With [PlatformIO](https://platformio.org/) installed, connect the board and run:

```sh
pio run -t upload
```

You can also upload while the toy is asleep, if it was connected when it went dark. If the computer does not find it, for example because you only plugged it in afterwards or the computer was asleep itself, press a key first. If that does not help either, press the reset button on the board twice, quickly, and upload again.

The firmware expects the button board's interrupt line on pin 10.

## Working on the code

| Command | What it does |
|---|---|
| `pio test -e native` | Runs the tests on your computer, no board needed |
| `pio run` | Compiles the firmware |
| `simulator/build.sh serve` | Builds the browser version and serves it at http://localhost:6931 |
| `node --test simulator/test/*.mjs` | Tests the browser version after it has been built |

The browser version needs [Emscripten](https://emscripten.org/) in the version given in `simulator/EMSCRIPTEN_VERSION`. Add `?seed=123` to its address to get the same random numbers every time, which helps when chasing a bug.

- `lib/Toy` holds the games and the menu. It knows nothing about the hardware: key presses and the time go in, colors come out.
- `lib/SettingsCopy` is the format in which the toy saves the game, the brightness, the best scores and the picture.
- `src` connects that to the board.
- `simulator` connects it to a web page.

To add a game, write a class that implements `Mode` and add it to `lib/Toy/src/ModeList.h`. It then shows up on the toy and in the browser. If it keeps a score, `Run.h` plays everything that follows the end of a run, up to the score screen, and the toy takes care of the best score. The menu has room for fifteen games. From the thirteenth on, `BEST_SCORES` in `lib/Toy/src/Settings.h` has to grow as well. The saved format has room for that, but `SettingsCopy.cpp` then has to read only the first twelve from copies that earlier firmware saved. The code calls games "Modes"; [GLOSSARY.md](GLOSSARY.md) explains this and the other terms.

Every push to `main` runs the tests and, if they pass, updates the public page.

## License

[MIT](LICENSE)
