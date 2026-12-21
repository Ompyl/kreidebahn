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

In the pause menu the D-pad works both ways, with the remote upright and sideways. Remotes with Motion Plus, plugged on or
built in, work like all others; the gyroscope is not used.

Steering modes: `STEUERKREUZ` (D-pad), `KIPPEN` (tilt), `LEICHT` (automatic gas and steering help, for
small children). `COMPUTER` adds computer cars as long as there are free cars, none by default. One player
alone races against the ghost of the best lap.

From the 1st of December to the 6th of January the board turns wintry by itself (`src/winter.cpp`): snow, a
string of lights, a fir, hats for the drivers. It depends on the date set on the Wii.

Holding B, 1, - and down on the D-pad for a second shows or hides a debug display: frame rate, memory, update, and for
each remote its buttons, tilt, pointer, Motion Plus, battery, packets per second and refused commands.

## Install

Copy `dist/apps/kreidebahn` to `apps/` on the SD card and start it from the Homebrew Channel. Tracks and
best times are text files in `apps/kreidebahn/tracks`. Without an SD card the game runs, but forgets them.

## Build

- `bash build.sh` (devkitPPC and libogc on Windows) creates `build/boot.dol`
- `bash dist.sh` also puts together `dist/`
- `bash test/run.sh` (Linux or WSL) plays the game on the PC with sanitizers on: all tracks with computer
  cars, random scribbles, every menu, saving and loading, random button mashing. Pictures go to `test/out`
- `python test/dolphin/run.py <empty folder>` plays the Wii build in Dolphin with a user folder of its own.
  It needs a build made with `bash build.sh TIMING=1`. `test/dolphin/power.py` presses the power button,
  `test/dolphin/editor.py` draws and
  decorates a track, `test/dolphin/remotes.py` tries remotes with Motion Plus and Nunchuk, the pause menu and the debug display

## Code

`src/` is the game and knows nothing about the Wii, `src/platform.h` lists what it needs, `wii/main.cpp`
provides that with GX, WPAD, ASND and libfat, `test/pc.cpp` provides it for the PC test.
The board is always 854x480, drawn once per screen and kept as a texture.

## Updates over the internet

While the game runs it looks for updates in the background (`src/update.cpp`, `wii/net.cpp`), using the
connection set up in the Wii settings. New files take effect at the next start. `SO GEHT'S` shows the version
and the state of the connection. Nothing is sent except the request for the files.

- The updates are the latest release of this repository: `list.txt` (signed) and the files, named after their
  SHA-256. The address is `UPDATE_URL` in the `Makefile`. GitHub counts the downloads of each file.
- The Wii accepts only lists signed with the private key `~/.kreidebahn/update-key.pem`, never an older list, and
  only files below `apps/`. The key is not in this repository. **Without a backup of it there are no more updates.**
- Everything is downloaded and checked first and then exchanged. The version before stays as `*.old`. After a
  lost connection the next start goes on with the missing files.
- `python tools/publish.py <folder> <output> "<text>"` signs a folder that looks like the SD card and publishes it
  as the latest release (without the text it only signs). The folder always has to hold everything the Wii
  should have, as each list replaces the one before. Files are never deleted on the Wii.
- Try every version on a Wii before publishing it: a game that crashes at the start cannot fetch its own repair.

`lib/wolfssl` is wolfSSL 5.8.0 (GPL) as it comes with USB Loader GX.
To test in Dolphin: build with `UPDATE_URL=http://127.0.0.1:8099/` and serve the output folder, for example with
`test/dolphin/slow_server.py`.
