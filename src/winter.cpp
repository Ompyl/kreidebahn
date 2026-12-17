#include "winter.h"

bool festive = false;

// A clock that was never set starts in the year 2000, on a day that would count as Christmas
bool isFestive(int year, int month, int day) { return year >= 2026 && (month == 12 || (month == 1 && day <= 6)); }

const char *const WINTER_DOODLES[] = {
	"M0,-22L-9,-9L-5,-9L-13,2L-7,2L-16,14L16,14L7,2L13,2L5,-9L9,-9ZM-3,14L-3,21L3,21L3,14", // fir
	"M-9,5Q-13,21 0,21Q13,21 9,5Q6,1 0,1Q-6,1 -9,5M-5,1Q-9,-11 0,-11Q9,-11 5,1M-10,-11L10,-11M-6,-11L-6,-21L6,-21L6,-11M-10,8L-20,0M10,8L20,0", // snowman
	"M-15,-5L15,-5L15,16L-15,16ZM0,-5L0,16M0,-5Q-14,-8 -10,-15Q-4,-18 0,-5Q4,-18 10,-15Q14,-8 0,-5",	// present
	"M-5,-6L-5,16L5,16L5,-6ZM0,-6L0,-9M0,-9Q-6,-14 0,-21Q6,-14 0,-9M-13,16L13,16",						// candle
	"M-13,10Q-8,6 -8,-4Q-8,-15 0,-15Q8,-15 8,-4Q8,6 13,10ZM-3,14Q0,18 3,14M0,-15L0,-19",				// bell
	"M0,-18L0,18M-15.6,-9L15.6,9M-15.6,9L15.6,-9M-5,-16L0,-11L5,-16M-5,16L0,11L5,16M-16,-3L-9.5,-5.5L-11,-12M16,3L9.5,5.5L11,12M-16,3L-9.5,5.5L-11,12M16,-3L9.5,-5.5L11,-12", // snowflake
	"M-20,14L12,14Q20,14 19,6M-14,14L-14,7M8,14L8,7M-18,7L14,7M14,7L20,-4",								// sledge
};
const int WINTER_DOODLE_COUNT = sizeof(WINTER_DOODLES) / sizeof(*WINTER_DOODLES);

void drawFir(Vec foot, float scale)
{
	Xf x;
	x.p = foot;
	x.s = scale;
	strokes(path("M0,-62L-13,-42L-7,-43L-21,-24L-13,-25L-28,-6Q0,0 28,-6L13,-25L21,-24L7,-43L13,-42ZM-5,-3L-5,6L5,6L5,-3"), Pen(DIM, 3, 8, .5f), x);
	const Vec baubles[] = {{-3, -44}, {5, -31}, {-9, -27}, {-15, -11}, {1, -15}, {15, -11}};
	for (int i = 0; i < 6; i++)
		disc(x(baubles[i]), 2.1f * scale, CAR_COLORS[i % 4]);
	const Vec top = x(Vec(0, -62));
	for (int i = 0; i < 4; i++)
	{
		Vec d = fromAngle(i * PI / 4) * (5 * scale);
		stroke({top - d, top + d}, Pen(CAR_COLORS[1], 2.4f, i, .2f));
	}
}

void drawGround()
{
	Line l;
	for (float x = -OVER_X; x <= W + OVER_X; x += 12)
		l.push_back({x, 463 + 4 * sinf(x * .013f) + 2.5f * sinf(x * .031f + 1)});
	stroke(l, Pen(fade(CHALK, .75f), 5, 3, 1));
	Rng r(11);
	for (int i = 0; i < 46; i++)
	{
		float x = r.range(-OVER_X, W + OVER_X);
		disc({x, r.range(472, 492)}, r.range(1.2f, 2.4f), fade(CHALK, .4f));
	}
}

void drawLights(float time)
{
	constexpr int SWAGS = 4, BULBS = 5;
	const float width = (W + 2 * OVER_X) / SWAGS;
	auto at = [&](float u) { float f = u - floorf(u); return Vec(-OVER_X + u * width, 14 + 100 * f * (1 - f)); };
	Line wire;
	for (int i = 0; i <= SWAGS * 12; i++)
		wire.push_back(at(i / 12.f));
	stroke(wire, Pen(DIM, 2.4f, 5, .6f));
	for (int i = 0; i < SWAGS * BULBS; i++)
	{
		Vec p = at((i + .5f) / BULBS);
		float glow = .5f + .5f * sinf(time * 1.6f + i * 2.1f); // slow, never flashing
		Color c = CAR_COLORS[i % 4];
		disc(p + Vec(0, 9), 11, fade(c, .06f + .16f * glow));
		stroke({p + Vec(0, 5), p + Vec(0, 11)}, Pen(fade(c, .45f + .55f * glow), 6.5f, i, 0));
	}
}

void drawSnow(float time, int count, float strength)
{
	const float height = H + 2 * OVER_Y, width = W + 2 * OVER_X;
	Rng r(77);
	for (int i = 0; i < count; i++)
	{
		float size = i % 3 ? 1.7f : 2.4f, x = r.range(0, width), y = r.range(0, height), speed = r.range(18, 30) * size * .6f, phase = r.range(0, TAU);
		x += 14 * sinf(time * .5f + phase);
		disc({x - OVER_X, fmodf(y + time * speed, height) - OVER_Y}, size, fade(CHALK, strength * (i % 3 ? .6f : .85f)));
	}
}

void drawHat(const Xf &car)
{
	const Color red = {0xE0, 0x3A, 0x3A, 255};
	// the cap lies to the back and covers all but a rim of fur at the front
	fillConvex({{-.5f, -3.4f}, {.9f, -2}, {1.2f, 0}, {.9f, 2}, {-.5f, 3.4f}, {-4, 4}, {-8.6f, 3.4f}, {-8.6f, 2}, {-5, -2}}, red, car);
	disc(car(Vec(-8.8f, 2.8f)), 2.1f * car.s, CHALK);
}
