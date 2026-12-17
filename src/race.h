#pragma once
#include "track.h"

enum Steering { STEER_PAD, STEER_TILT, STEER_EASY, STEER_MODES }; // easy: gas by itself and help with the steering
struct Control { float steer = 0; bool gas = false, brake = false; };

struct Car
{
	bool active = false, human = false;
	int pad = 0, color = 0;
	Steering mode = STEER_PAD;
	Vec p, v;
	float a = 0, steer = 0;
	int index = 0, total = 0, lap = 0; // nearest centre point, points driven, finished laps
	float lapTime = 0, bestLap = 0, finish = 0;
	bool done = false;
	int place = 0;
	float turbo = 0, slip = 0, lost = 0, blink = 0, spin = 0;
	float skill = 1, lane = 0, laneTarget = 0, laneTimer = 0; // computer only
	std::vector<Ghost> trace;
	float rumble = 0;
};
struct Skid { Vec a, b; float age; };
struct Puff { Vec p, v; float age; Color c; };

struct Race
{
	Track *track = nullptr;
	Car cars[4];
	int laps = 3;
	float countdown = 3.6f, time = 0, sinceFinish = 0;
	int finished = 0;
	bool newRecord = false, showGhost = false;
	std::vector<int> itemIndex; // nearest centre point of every item
	std::vector<Skid> skids;
	std::vector<Puff> puffs;
	Rng rng;

	void start(Track &t, int laps, uint32_t seed);
	void step(float dt, const Control *humans); // controls by car number
	bool over() const;
	int order(int *out) const; // cars from first to last
	void draw() const;

private:
	Control drive(Car &c, float dt);
	bool onRoad(const Car &c) const;
	void move(Car &c, const Control &in, float dt);
	void progress(Car &c, float dt);
	void respawn(Car &c);
};
void drawCar(Vec p, float a, int color, float steer, float scale, bool ghost = false);
