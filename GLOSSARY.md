# Button Matrix Toy

A handheld toy made of a 4x4 grid of light-up buttons that runs one of several small interactive programs at a time.

## Language

**Mode**:
One of the self-contained programs the toy can run. Exactly one is chosen at a time, and each has a fixed number starting at 1.
_Avoid_: Function, program, app, game

**Menu**:
The state in which the toy shows one lit Key per available Mode and waits for the player to choose one, or to change the Brightness. It is not itself a Mode.
_Avoid_: Selection mode, mode switch

**Brightness**:
How strongly all lights shine, in any Mode and in the Menu. The player picks one of four levels in the Menu.

**Key**:
One of the 16 positions on the grid, consisting of a button and the light beneath it.
_Avoid_: Pixel, LED, cell, pad

**Run**:
One attempt at a Mode that keeps a score, from its start until the score is shown.
_Avoid_: Game, round, try

**Mistake**:
A wrong press that ends a Run.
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
