// Small shared types. The game runs on a logical 854x480 board on every screen.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

constexpr float W = 854, H = 480, PI = 3.14159265f, TAU = 2 * PI;
constexpr float OVER_X = 45, OVER_Y = 115; // the empty board goes on around W x H, up to the edge of any TV

struct Vec
{
	float x = 0, y = 0;
	Vec() {}
	Vec(float a, float b) : x(a), y(b) {}
	Vec operator+(Vec o) const { return {x + o.x, y + o.y}; }
	Vec operator-(Vec o) const { return {x - o.x, y - o.y}; }
	Vec operator*(float k) const { return {x * k, y * k}; }
	void operator+=(Vec o) { x += o.x; y += o.y; }
	void operator-=(Vec o) { x -= o.x; y -= o.y; }
	float len() const { return sqrtf(x * x + y * y); }
	Vec unit() const { float l = len(); return l > 1e-6f ? Vec(x / l, y / l) : Vec(1, 0); }
	Vec left() const { return {y, -x}; } // left hand side when looking along the vector, y points down
};
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
inline float cross(Vec a, Vec b) { return a.x * b.y - a.y * b.x; }
inline Vec fromAngle(float a) { return {cosf(a), sinf(a)}; }
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float wrapAngle(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }

struct Rng // own generator, so that tests are repeatable
{
	uint32_t s;
	Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
	uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
	float f() { return (next() >> 8) / 16777216.0f; }
	float range(float a, float b) { return a + (b - a) * f(); }
	int below(int n) { return next() % n; }
};

struct Color { uint8_t r, g, b, a; };
constexpr Color CHALK = {0xF1, 0xED, 0xE2, 255}, BOARD = {0x10, 0x13, 0x15, 255}, ROAD = {0x22, 0x28, 0x2B, 255},
				DIM = {0x84, 0x86, 0x82, 255}, CAR_COLORS[4] = {{0x34, 0xBE, 0xED, 255}, {0xFF, 0xD2, 0x4A, 255}, {0xFF, 0x6B, 0x6B, 255}, {0x7E, 0xD9, 0x6B, 255}};
constexpr const char *CAR_NAMES[4] = {"BLAU", "GELB", "ROT", "GRÜN"};
inline Color fade(Color c, float a) { c.a = (uint8_t)(c.a * clampf(a, 0, 1)); return c; }
