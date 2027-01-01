# Button Matrix Toy

A handheld toy made of a 4x4 grid of light-up buttons that runs one of several small interactive programs at a time.

## Language

**Mode**:
One of the self-contained programs the toy can run. Exactly one is chosen at a time, and each has a fixed number starting at 1.
_Avoid_: Function, program, app, game

**Menu**:
The state in which the toy shows one lit Key per available Mode and waits for the player to choose one. It is not itself a Mode.
_Avoid_: Selection mode, mode switch

**Key**:
One of the 16 positions on the grid, consisting of a button and the light beneath it.
_Avoid_: Pixel, LED, cell, pad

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
