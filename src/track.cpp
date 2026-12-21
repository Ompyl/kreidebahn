#include "track.h"
#include "winter.h"
#include <algorithm>

static Line resampleClosed(const Line &in, float spacing)
{
	float total = 0;
	size_t n = in.size();
	for (size_t i = 0; i < n; i++)
		total += (in[(i + 1) % n] - in[i]).len();
	int count = std::max(3, (int)(total / spacing + .5f));
	float step = total / count, pos = 0;
	Line out;
	for (size_t i = 0; i < n && (int)out.size() < count; i++)
	{
		Vec a = in[i], d = in[(i + 1) % n] - a;
		float l = d.len();
		while (l > 0 && pos <= l && (int)out.size() < count)
		{
			out.push_back(a + d * (pos / l));
			pos += step;
		}
		pos -= l;
	}
	return out;
}

float Track::distance(Vec p, int *index) const
{
	float best = 1e9f;
	for (int i = 0; i < size(); i++)
	{
		Vec d = pts[i] - p;
		float q = d.x * d.x + d.y * d.y;
		if (q < best)
		{
			best = q;
			if (index) *index = i;
		}
	}
	return sqrtf(best);
}

static float curve(const Line &p, int i, int k)
{
	int n = (int)p.size();
	Vec a = p[(i - k + n) % n], b = p[i], c = p[(i + k) % n];
	if (dot(b - a, c - b) <= 0) // folds back
		return cross(b - a, c - b) < 0 ? -1 : 1;
	float la = (b - a).len(), lb = (c - b).len(), lc = (c - a).len();
	float m = la * lb * lc;
	return m > 1e-3f ? 2 * cross(b - a, c - b) / m : 1;
}
float Track::curvature(int i) const { int n = size(); return curve(pts, ((i % n) + n) % n, 4); }

StrokeResult Track::fromStroke(const Line &raw)
{
	Line in;
	for (Vec p : raw)
		if (in.empty() || (p - in.back()).len() > 2)
			in.push_back(p);
	float total = 0;
	for (size_t i = 1; i < in.size(); i++)
		total += (in[i] - in[i - 1]).len();
	if (in.size() < 8 || total < 480)
		return STROKE_SHORT;
	if ((in.front() - in.back()).len() > 110)
		return STROKE_OPEN;

	Line p = resampleClosed(in, SPACING);
	auto clampAll = [&]() {
		for (Vec &v : p)
		{
			v.x = clampf(v.x, EDGE_X + HALF, W - EDGE_X - HALF);
			v.y = clampf(v.y, EDGE_TOP + HALF, H - EDGE_BOTTOM - HALF);
		}
	};
	auto smooth = [&](bool onlyTight, float limit) {
		Line q = p;
		int n = (int)p.size(), tight = 0;
		for (int i = 0; i < n; i++)
		{
			float k = fabsf(curve(p, i, 4));
			if (onlyTight && k < limit)
				continue;
			tight++;
			// smooth around the spot as well, or it would stay a corner
			for (int j = -4; j <= 4; j++)
			{
				int m = (i + j + n) % n;
				q[m] = p[m] * .5f + (p[(m + 1) % n] + p[(m + n - 1) % n]) * .25f;
			}
		}
		p = q;
		return tight;
	};
	clampAll();
	for (int i = 0; i < 8; i++) // takes out the shaking of the hand
		smooth(false, 0);
	p = resampleClosed(p, SPACING);
	int tight = 1;
	for (int i = 0; i < 400 && tight; i++)
	{
		tight = smooth(true, 1 / 42.0f);
		if (i % 10 == 9)
		{
			clampAll();
			p = resampleClosed(p, SPACING);
			if (p.size() < 55)
				return STROKE_TIGHT;
		}
	}
	p = resampleClosed(p, SPACING);
	int n = (int)p.size();
	if (n < 55)
		return STROKE_TIGHT;
	for (int i = 0; i < n; i++) // a knot that smoothing did not open
		if (fabsf(curve(p, i, 4)) > 1 / 25.0f)
			return STROKE_TIGHT;

	// Start on the straightest part that has no other road close by
	float bestCost = 1e9f;
	int start = 0;
	for (int i = 0; i < n; i++)
	{
		float cost = 0;
		for (int j = -14; j <= 4; j++)
			cost += fabsf(curve(p, (i + j + n) % n, 4)) * 100;
		for (int k = 0; k < n; k += 2)
		{
			int d = abs(k - i);
			if (std::min(d, n - d) > 16 && (p[k] - p[i]).len() < HALF * 2.4f)
				cost += 6;
		}
		if (cost < bestCost) { bestCost = cost; start = i; }
	}
	std::rotate(p.begin(), p.begin() + start, p.end());
	pts = p;
	items.clear();
	ghost.clear();
	best = 0;
	return STROKE_OK;
}

bool Track::itemFits(ItemType t, Vec p) const
{
	int i = 0;
	if ((int)items.size() >= MAX_ITEMS || distance(p, &i) > HALF - (t == ITEM_SPONGE ? 4 : 2))
		return false;
	int n = size(), d = std::min(i, n - i);
	if (d < 10) // keep the start free
		return false;
	for (auto &o : items)
		if ((o.p - p).len() < 44)
			return false;
	return true;
}

void Track::addItem(ItemType t, Vec p)
{
	int i = 0;
	distance(p, &i);
	Vec d = dir(i);
	items.push_back({t, p, atan2f(d.y, d.x)});
}

void drawItem(const Item &it, float size)
{
	Xf xf;
	xf.s = size;
	xf.p = it.p;
	xf.a = it.a;
	if (it.type == ITEM_TURBO)
		for (int k = -1; k <= 1; k++)
			stroke({{k * 9.f - 5, -11}, {k * 9.f + 4, 0}, {k * 9.f - 5, 11}}, Pen(CAR_COLORS[0], 3.6f, 3 + k, .4f), xf);
	else if (it.type == ITEM_INK)
	{
		const Color ink = {0x6E, 0x5A, 0xC8, 255};
		disc(it.p, 13 * size, ink);
		for (int k = 0; k < 6; k++)
			disc(it.p + fromAngle(k * 1.05f + .3f) * ((12 + (k % 3) * 2.5f) * size), (4.2f + k % 3) * size, ink);
		disc(it.p + Vec(21, -9) * size, 2.4f * size, ink);
		disc(it.p + Vec(-19, 12) * size, 2 * size, ink);
	}
	else
	{
		const Color body = {0xE8, 0xA8, 0x4C, 255};
		Line b = box(-13, -9, 26, 18, 4);
		fillConvex(b, {0x5A, 0x40, 0x1C, 255}, xf);
		stroke(b, Pen(body, 3, 5, .4f), xf);
		for (Vec h : {Vec(-6, -2), Vec(1, 3), Vec(6, -3)})
			disc(xf(h), 1.7f * size, body);
	}
}

static const char *doodles[] = {
	"M-14,16L-14,-4L0,-18L14,-4L14,16ZM-4,16L-4,4L4,4L4,16M6,-12L6,-18L10,-18L10,-8",	 // house
	"M-3,18L-3,4M3,18L3,4M0,4Q-16,6 -13,-4Q-16,-16 -3,-15Q4,-22 10,-13Q18,-6 12,0Q8,6 0,4", // tree
	"M-16,8Q-24,6 -20,-2Q-16,-8 -10,-5Q-6,-16 4,-11Q10,-14 14,-6Q24,-4 18,8Z",			 // cloud
	"M0,18L0,0M0,0Q-12,-2 -7,-9Q-8,-20 0,-13Q8,-20 7,-9Q12,-2 0,0M0,12Q8,10 10,4",		 // flower
	"M-18,6Q0,16 18,6L12,14L-12,14ZM0,6L0,-18L12,0L0,0",								 // boat
	"M-18,-4L18,-14L2,14L-2,2ZM-2,2L18,-14",											 // paper plane
	"M-12,0Q-12,-16 0,-16Q12,-16 12,0Q10,8 0,12Q-10,8 -12,0M0,12L-2,16L2,16ZM0,16Q6,22 0,28", // balloon
	"M-18,4Q-4,-12 10,0L18,-7L18,9L10,2Q-4,14 -18,4M-10,1L-10,1.4",						 // fish
};

void Track::draw(uint32_t doodleSeed) const
{
	int n = size();
	// road surface
	for (Vec p : pts)
		disc(p, HALF, ROAD);
	// edges, left open where the road crosses itself
	for (int side = -1; side <= 1; side += 2)
	{
		Line l;
		auto finish = [&]() {
			if (l.size() > 1)
				stroke(l, Pen(CHALK, 3.6f, 5 + side, .7f));
			l.clear();
		};
		for (int i = 0; i <= n; i++)
		{
			Vec p = at(i) + dir(i).left() * (HALF * side);
			if (distance(p) < HALF - 1.6f)
				finish();
			else
			{
				if (!l.empty() && (l.back() - p).len() > 30)
					finish();
				l.push_back(p);
			}
		}
		finish();
	}
	for (int i = 12; i < n - 8; i += 7)
		stroke({at(i), at(i + 2)}, Pen(fade(DIM, .55f), 2.4f, i, .3f));
	// start line and arrow
	Vec d = dir(0), s = d.left();
	for (int r = 0; r < 2; r++)
		for (int k = 0; k < 6; k++)
			if ((k + r) % 2 == 0)
			{
				Vec c = at(0) + s * ((k - 2.5f) * HALF / 3.1f) + d * (r * 7.f - 3.5f);
				Vec a = s * (HALF / 6.4f), b = d * 3.4f;
				fillConvex({c - a - b, c + a - b, c + a + b, c - a + b}, CHALK);
			}
	Xf xf;
	xf.p = at(7);
	xf.a = atan2f(dir(7).y, dir(7).x);
	strokes(path("M-12,0L12,0M4,-7L12,0L4,7"), Pen(fade(CHALK, .75f), 3, 8, .4f), xf);
	for (auto &it : items)
		drawItem(it);
	// small drawings on the free parts of the board
	Rng r(doodleSeed * 7919 + 13);
	Line used;
	for (int tries = 0; tries < 160 && used.size() < 9; tries++)
	{
		Vec p(r.range(EDGE_X + 22, W - EDGE_X - 22), r.range(EDGE_TOP + 26, H - EDGE_BOTTOM - 30));
		bool ok = distance(p) > HALF + 34;
		for (Vec u : used)
			ok = ok && (u - p).len() > 120;
		if (!ok)
			continue;
		Xf x;
		x.p = p;
		x.a = r.range(-.12f, .12f);
		x.s = r.range(.95f, 1.2f);
		const char *d = festive ? WINTER_DOODLES[(doodleSeed + used.size() * 3) % WINTER_DOODLE_COUNT] : doodles[r.below(sizeof(doodles) / sizeof(*doodles))];
		strokes(path(d), Pen(fade(DIM, .8f), 2.4f, r.below(50), .6f), x);
		used.push_back(p);
	}
}

void Track::drawSmall(float x, float y, float w, float h, Color c) const
{
	float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
	for (Vec p : pts)
	{
		x0 = std::min(x0, p.x); x1 = std::max(x1, p.x);
		y0 = std::min(y0, p.y); y1 = std::max(y1, p.y);
	}
	float s = std::min(w / std::max(x1 - x0, 1.f), h / std::max(y1 - y0, 1.f));
	Vec o(x + w / 2 - (x0 + x1) / 2 * s, y + h / 2 - (y0 + y1) / 2 * s);
	Line l;
	for (int i = 0; i < size(); i += 3)
		l.push_back(o + pts[i] * s);
	l.push_back(l[0]);
	stroke(l, Pen(c, 4.2f, 2, .25f));
	Vec d = dir(0).left() * 7;
	stroke({l[0] - d, l[0] + d}, Pen(CAR_COLORS[0], 3, 1, 0));
}

// Control points, rounded by the same code that cleans up a drawing
static Track make(const char *name, const Line &corners, std::vector<std::pair<ItemType, float>> items)
{
	Track t;
	Line l;
	int n = (int)corners.size();
	for (int i = 0; i < n; i++) // Catmull-Rom
	{
		Vec a = corners[(i + n - 1) % n], b = corners[i], c = corners[(i + 1) % n], d = corners[(i + 2) % n];
		for (int k = 0; k < 16; k++)
		{
			float u = k / 16.f, u2 = u * u, u3 = u2 * u;
			l.push_back((b * 2 + (c - a) * u + (a * 2 - b * 5 + c * 4 - d) * u2 + (b * 3 - a - c * 3 + d) * u3) * .5f);
		}
	}
	t.fromStroke(l);
	t.name = name;
	for (auto &i : items)
	{
		int k = (int)(i.second * t.size());
		float side = i.first == ITEM_TURBO ? 0 : (k % 2 ? 9.f : -9.f);
		Vec p = t.at(k) + t.dir(k).left() * side;
		if (t.itemFits(i.first, p))
			t.addItem(i.first, p);
	}
	return t;
}

std::vector<Track> builtinTracks()
{
	std::vector<Track> v;
	v.push_back(make("OVAL", {{220, 110}, {430, 100}, {640, 110}, {760, 240}, {640, 385}, {430, 395}, {220, 385}, {95, 240}}, {{ITEM_TURBO, .5f}}));
	v.push_back(make("BOHNE", {{170, 110}, {330, 130}, {440, 200}, {560, 130}, {700, 115}, {760, 230}, {690, 370}, {430, 400}, {170, 370}, {90, 230}}, {{ITEM_TURBO, .3f}, {ITEM_INK, .7f}}));
	v.push_back(make("ACHTER", {{200, 105}, {330, 160}, {520, 330}, {660, 395}, {765, 250}, {660, 105}, {520, 160}, {330, 330}, {200, 395}, {92, 250}}, {{ITEM_TURBO, .25f}, {ITEM_TURBO, .75f}}));
	v.push_back(make("SCHLANGE", {{110, 120}, {220, 105}, {270, 220}, {350, 270}, {420, 190}, {470, 110}, {570, 120}, {610, 230}, {690, 180}, {765, 250}, {730, 385}, {430, 395}, {140, 390}, {90, 260}}, {{ITEM_INK, .2f}, {ITEM_TURBO, .62f}, {ITEM_SPONGE, .8f}}));
	v.push_back(make("KLEEBLATT", {{427, 190}, {330, 95}, {190, 110}, {120, 200}, {220, 260}, {120, 330}, {210, 400}, {360, 370}, {427, 300}, {500, 370}, {650, 400}, {740, 320}, {640, 250}, {740, 170}, {650, 100}, {520, 100}}, {{ITEM_SPONGE, .35f}, {ITEM_TURBO, .55f}, {ITEM_INK, .8f}}));
	v.push_back(make("BREZEL", {{427, 395}, {220, 385}, {90, 260}, {190, 105}, {350, 130}, {480, 300}, {640, 330}, {765, 230}, {660, 100}, {500, 130}, {370, 300}, {230, 290}, {270, 200}, {420, 235}, {600, 235}, {770, 340}, {640, 395}}, {{ITEM_TURBO, .12f}, {ITEM_TURBO, .7f}, {ITEM_INK, .45f}}));
	return v;
}
