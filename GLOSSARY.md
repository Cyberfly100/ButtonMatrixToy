# Button Matrix Toy

A handheld toy made of a 4x4 grid of light-up buttons that runs one of several small interactive programs at a time.

## Language

**Mode**:
One of the self-contained programs the toy can run. Exactly one is chosen at a time, and each has a fixed number starting at 1.
_Avoid_: Function, program, app, game

**Menu**:
The state in which the toy shows one lit Key per available Mode and waits for the player to choose one, or to open the Brightness screen with one more Key. It is not itself a Mode.
_Avoid_: Selection mode, mode switch

**Brightness**:
How strongly all lights shine, in any Mode and in the Menu. There are four levels.

**Brightness screen**:
The part of the Menu in which the player tries and picks a level of Brightness, with one lit Key for each and a rainbow below them that shows how bright it is. It leads back to the Menu or straight to the Mode.
_Avoid_: Brightness menu, Brightness mode

**Settings**:
Everything the toy remembers without power: the chosen Mode, the Brightness, the Best Scores and the Picture.
_Avoid_: Configuration, options, save data

**Key**:
One of the 16 positions on the grid, consisting of a button and the light beneath it.
_Avoid_: Pixel, LED, cell, pad

**Run**:
One attempt at a Mode that keeps a score, from its start until the score can no longer change.
_Avoid_: Game, round, try

**Best Score**:
The highest score of any finished Run in a Mode. Each Mode that keeps a score has its own.
_Avoid_: High score, record

**Mistake**:
What ends a Run before it is completed, usually a wrong press.
_Avoid_: Miss, Mismatch, fail, error

**Panel**:
A full grid of eight colors, each on two Keys, that the player empties by matching them.
_Avoid_: Board, level

**Partner**:
The other Key of a Panel with the same color.
_Avoid_: Twin, match

**Mismatch**:
Picking two Keys of different colors, one after the other. It does not end anything.
_Avoid_: Mistake, Miss, error

**Puzzle**:
A starting grid that the player has to bring to a goal, in as few presses as possible. Lights Out and Flood each have their own kind.
_Avoid_: Panel, level, board

**Shortest Solution**:
The fewest presses that solve a Puzzle from how it was first shown. It determines how hard the Puzzle is.
_Avoid_: Optimal solution, par

**Hint**:
A Key the toy points out to a player who has stopped pressing, because pressing it leads to the goal of the Puzzle in the fewest presses.
_Avoid_: Help, tip

**Sleep**:
The state in which the handheld toy is dark and saves power, because no Key was pressed for a while. The Mode stands still meanwhile. The press that ends it does nothing else.
_Avoid_: Standby, off, pause

**Simulator**:
The toy on a web page, playing the same Modes as the handheld one.
_Avoid_: Emulator, web version, demo

## Snake

**Snake**:
The fixed-length creature that wanders the grid by itself, made of one Head and a Body.

**Head**:
The red leading Key of the Snake, and the target the player tries to press.

**Body**:
The green Keys that trail behind the Head.
_Avoid_: Tail

**Catch**:
A press of the Key the Head currently occupies.
_Avoid_: Hit, win, success

**Miss**:
A press of any Key the Head does not currently occupy.
_Avoid_: Fail, error

## Simon

**Simon**:
The Mode in which the player repeats an ever-longer Sequence.
_Avoid_: Memory, which is a different Mode

**Sequence**:
The ordered list of Keys the player must repeat. It grows by one Key at its end each time it is repeated correctly, and the same Key may occur more than once.
_Avoid_: Pattern, order

**Playback**:
The toy showing the whole Sequence, one Key at a time.
_Avoid_: Demo, preview

**Recall**:
The player's turn to press the Keys of the Sequence in order.
_Avoid_: Input phase, answer

## Spot

**Spot**:
The Mode in which the player is shown the Target and then has to find it among other colors.

**Target**:
The color the player has to find. Exactly one Key shows it.

## Pairs

**Pairs**:
The Mode in which the player empties one Panel after another, with all colors visible.

## Memory

**Memory**:
The Mode in which the player empties a Panel whose colors are hidden until pressed.
_Avoid_: Simon, which is a different Mode

**Avoidable Mismatch**:
A Mismatch the player could have prevented by remembering: the Partner of the first Key, or the second Key itself, had been seen before. Only these lower the score.

## Lights Out

**Lights Out**:
The Mode in which the player turns one Puzzle of lit and dark Keys after another completely dark. Each press flips a Key and its direct neighbors.

## Ripples

**Ripples**:
The Mode in which every press sends out a Wave, and Waves mix where they meet. There is nothing to win.

**Wave**:
A ring of one color that spreads over the grid from a pressed Key.
_Avoid_: Ripple, which is the effect other Modes play when the player got something right

## Whack

**Whack**:
The Mode in which the player presses Moles before they go dark, and avoids Traps.

**Mole**:
A green Key the player has to press before it goes dark. Each one pressed in time counts towards the score.
_Avoid_: Target, which belongs to Spot

**Trap**:
A red Key the player must not press. Left alone, it goes dark without consequences.
_Avoid_: Bomb, decoy

**Escape**:
A Mole going dark before it was pressed.
_Avoid_: Miss, which belongs to Snake

## Duel

**Duel**:
The Mode in which two players, each with one half of the grid, compete to react first.

**Contest**:
A whole game of Duel, from both players being ready until one of them has enough points.
_Avoid_: Run, which is a single player's attempt; match, round

**Bout**:
One race within a Contest to press first after the Signal. It brings one player a point, or ends in a tie.
_Avoid_: Round, turn, match

**Signal**:
The whole grid turning green, which tells both players to press.
_Avoid_: Target, which belongs to Spot

**Fake**:
The whole grid briefly showing another color before the Signal, to provoke a False Start.
_Avoid_: Trap, which belongs to Whack

**False Start**:
A press before the Signal. It gives the point to the other player.
_Avoid_: Mistake, which ends a Run

## Flood

**Flood**:
The Mode in which the player brings the whole grid of a Puzzle to a single color, by growing the Area.

**Area**:
The connected Keys of one color that belong to the player. It starts in a corner, changes color with each counted press, and takes in every Key of that color it touches.
_Avoid_: Zone, territory, blob

**Second Try**:
The same Puzzle again, offered once after it was solved in more presses than its Shortest Solution.
_Avoid_: Retry, restart

## Paint

**Paint**:
The Mode in which the player colors the Keys as they like. There is nothing to win.

**Picture**:
What the player has painted: for each of the 16 Keys its color, or dark. The toy keeps it, even without power.
_Avoid_: Drawing, image, canvas

**Brush**:
The color the next painted Key gets. It is the one painted last, and red at first.
_Avoid_: Selected color, pen
