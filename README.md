# Kreidebahn

A Wii homebrew game for children: draw a loop on the blackboard with the Wii Remote, put turbos, ink
and sponges on it and race there. One to four players, the computer can drive the free cars.
Everything is drawn and all sounds are calculated by the program; there are no image or audio files.

## Controls

| | |
|---|---|
| Menus, drawing | point and press A (hold A to draw), or use the D-pad. B goes back, HOME leaves to the Wii Menu |
| Join a race | 2 takes a car and then the next free one, 1 changes the steering, - leaves, + starts. Only the remote that came here controls the menu |
| Driving (remote sideways) | 2 gas, 1 brake, D-pad or tilting steers, HOME or + pauses |
| Driving (Nunchuk) | A gas, B or Z brake, stick steers |

Steering modes: `STEUERKREUZ` (D-pad), `KIPPEN` (tilt), `LEICHT` (automatic gas and steering help, for
small children). `COMPUTER` adds computer cars as long as there are free cars, none by default. One player
alone races against the ghost of the best lap.

From the 1st of December to the 6th of January the board turns wintry by itself (`src/winter.cpp`): snow, a
string of lights, a fir, hats for the drivers. It depends on the date set on the Wii.

## Install

Copy `dist/apps/kreidebahn` to `apps/` on the SD card and start it from the Homebrew Channel. Tracks and
best times are text files in `apps/kreidebahn/tracks`. Without an SD card the game runs, but forgets them.

## Build

- `bash build.sh` (devkitPPC and libogc on Windows) creates `build/boot.dol`
- `bash dist.sh` also puts together `dist/`
- `bash test/run.sh` (Linux or WSL) plays the game on the PC with sanitizers on: all tracks with computer
  cars, random scribbles, every menu, saving and loading, random button mashing. Pictures go to `test/out`
- `python test/dolphin/run.py <empty folder>` plays the Wii build in Dolphin with a user folder of its own.
  It needs a build made with `bash build.sh TIMING=1`

## Code

`src/` is the game and knows nothing about the Wii, `src/platform.h` lists what it needs, `wii/main.cpp`
provides that with GX, WPAD, ASND and libfat, `test/pc.cpp` provides it for the PC test.
The board is always 854x480, drawn once per screen and kept as a texture.
