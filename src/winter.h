// Christmas look: from the 1st of December to the 6th of January the board gets snow, lights and hats.
#pragma once
#include "draw.h"

extern bool festive; // set once at the start, from the clock of the machine
bool isFestive(int year, int month, int day);

extern const char *const WINTER_DOODLES[];
extern const int WINTER_DOODLE_COUNT;

void drawFir(Vec foot, float scale);	   // a big tree with baubles
void drawGround();						   // a line of snow at the bottom
void drawLights(float time);			   // a string of coloured lights at the top
void drawSnow(float time, int count, float strength);
void drawHat(const Xf &car);			   // on the helmet, seen from above
