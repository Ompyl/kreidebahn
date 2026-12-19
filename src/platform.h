// Everything the game needs from the machine. Implemented by wii/ and test/.
#pragma once
#include "base.h"

struct BoardVtx { float x, y, u, v; };
enum Tex { TEX_NONE, TEX_SMALL, TEX_LARGE }; // round brushes, see draw.cpp
constexpr int SMALL_SIZE = 8, LARGE_SIZE = 32;
constexpr float SMALL_RADIUS = 2.5f, LARGE_RADIUS = 12.0f;

namespace gfx
{
	void quads(const BoardVtx *v, int count, Color c, Tex tex); // count is a multiple of 4
	void saveCanvas(); // keep what is drawn so far in this frame
	void drawCanvas(); // and put it back as the first thing in a later frame
}

enum Button
{
	BTN_A = 1, BTN_B = 2, BTN_1 = 4, BTN_2 = 8, BTN_PLUS = 16, BTN_MINUS = 32, BTN_HOME = 64,
	BTN_UP = 128, BTN_DOWN = 256, BTN_LEFT = 512, BTN_RIGHT = 1024 // as seen when pointing at the TV
};

struct Pad
{
	bool connected = false, pointing = false, nunchuk = false;
	Vec pointer;
	int held = 0, pressed = 0;
	float tilt = 0;	 // steering with the remote held sideways, -1 left to 1 right
	float stick = 0; // nunchuk
	float rumble = 0; // seconds, set by the game
};

enum Sound { SND_CLICK, SND_BACK, SND_BEEP, SND_GO, SND_LAP, SND_BUMP, SND_TURBO, SND_SLIP, SND_WIN, SND_PLACE, SND_COUNT };
enum Loop { LOOP_MUSIC, LOOP_CHALK, LOOP_RACE, LOOP_ENGINE0, LOOP_COUNT = LOOP_ENGINE0 + 4 };
constexpr int RATE = 24000;

// For the debug display, in capital letters. Asked a few times per second while it is shown.
namespace machine
{
	std::string info();
	std::string pad(int k); // more about a connected remote
}

namespace audio
{
	void play(Sound s, float volume = 1, float pitch = 1);
	void loop(Loop l, float volume, float pitch = 1); // volume 0 stops it
}
