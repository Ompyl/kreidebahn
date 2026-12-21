#pragma once
#include "race.h"

struct MenuButton { float x, y, w, h; std::string label; int id; };

class Game
{
public:
	void init(uint32_t seed);
	void update(float dt, Pad *pads); // four pads
	void draw();
	bool quit = false;

	enum Screen { TITLE, HELP, SELECT, PAINT, DECORATE, JOIN, RACE, RESULT };
	Screen screen = TITLE;
	Race race;
	std::vector<Track> tracks;

private:
	void go(Screen s);
	void menuInput(Pad *pads);
	void activate(int id);
	void back();
	void layout();
	void drawStatic();
	void drawButtons();
	void drawTip();
	void drawInfo();
	void updateDebug(float dt);
	void drawDebug();
	void updatePaint(float dt);
	void updateDecorate();
	void updateJoin(Pad *pads);
	void updateRace(float dt, Pad *pads);
	void startRace();
	void saveRecord();
	void finishPainting();
	void say(const std::string &s, float seconds = 3);
	std::string randomName();
	Vec cursor() const;

	std::vector<MenuButton> buttons;
	int focus = -1;
	bool dirty = true, askQuit = false, paused = false, askDelete = false;
	bool info = false, needRelease = false; // the explanation while drawing a track
	float clock = 0, rest = 0, messageTime = 0, shown = 0;
	std::string message;
	Rng rng;
	Pad pad[4];
	int master = 0; // the pad that controls the menus
	bool usedPointer = true;
	Vec padCursor{W / 2, H / 2};

	int page = 0, current = 0;
	Line drawing;
	bool painting = false;
	float chalkVolume = 0;
	Track draft;
	ItemType tool = ITEM_TURBO;

	struct Seat { bool human = false; int pad = -1; Steering mode = STEER_PAD; } seats[4];
	int computers = 0, laps = 3;
	int humans() const;
	int maxComputers() const; // as many as there are cars left
	bool missing = false, updateShown = false;

	bool debug = false;
	float comboHeld = 0, debugAge = 0, slowest = 0;
	int debugFrames = 0;
	float musicSpeed = 1;
	std::vector<std::string> debugLines;
};
std::string timeText(float s);
