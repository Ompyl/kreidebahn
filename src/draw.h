// Chalk drawing: everything is made of wobbly round strokes.
#pragma once
#include "platform.h"
typedef std::vector<Vec> Line;

struct Xf // position, rotation, scale
{
	Vec p; float a = 0, s = 1;
	Vec operator()(Vec v) const { float c = cosf(a), n = sinf(a); return {p.x + (v.x * c - v.y * n) * s, p.y + (v.x * n + v.y * c) * s}; }
};

struct Pen
{
	Color color = CHALK;
	float width = 3.4f, amp = 0.8f; // amp: how shaky the hand is
	int seed = 1;
	Pen(Color c = CHALK, float w = 3.4f, int sd = 1, float am = 0.8f) : color(c), width(w), amp(am), seed(sd) {}
};

void stroke(const Line &l, const Pen &pen, const Xf &xf = Xf(), float part = 1);
void strokes(const std::vector<Line> &l, const Pen &pen, const Xf &xf = Xf());
void disc(Vec p, float r, Color c);
void fillConvex(const Line &l, Color c, const Xf &xf = Xf());
void fillRect(float x, float y, float w, float h, Color c);
void flush();

Line circle(Vec c, float r, float ry = 0, float from = 0, float to = 360);
Line box(float x, float y, float w, float h, float r = 8);
std::vector<Line> path(const char *d); // SVG subset: M L Q Z, absolute

float textWidth(const char *s, float size);
// align: 0 left, 1 centre, 2 right. y is the top of the capitals, size their height
void text(const char *s, float x, float y, float size, Color c = CHALK, int align = 0, float width = 0);
void plainText(const char *s, float x, float y, float size, Color c); // thin, without chalk: much faster
extern float boil; // time in seconds, makes moving things shiver; 0 for still pictures
