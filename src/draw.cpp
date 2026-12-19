#include "draw.h"
#include <map>

float boil = 0;
static std::vector<BoardVtx> batch;
static Color batchColor;
static Tex batchTex = TEX_NONE;

void flush()
{
	if (!batch.empty())
		gfx::quads(batch.data(), (int)batch.size(), batchColor, batchTex);
	batch.clear();
}

static void use(Color c, Tex t)
{
	if (t != batchTex || memcmp(&c, &batchColor, 4) || batch.size() > 8000)
		flush();
	batchColor = c;
	batchTex = t;
}

static void stamp(Vec p, float r, bool large)
{
	float g = r * (large ? LARGE_SIZE * 0.5f / LARGE_RADIUS : SMALL_SIZE * 0.5f / SMALL_RADIUS);
	batch.push_back({p.x - g, p.y - g, 0, 0});
	batch.push_back({p.x + g, p.y - g, 1, 0});
	batch.push_back({p.x + g, p.y + g, 1, 1});
	batch.push_back({p.x - g, p.y + g, 0, 1});
}

void disc(Vec p, float r, Color c)
{
	use(c, r > 4 ? TEX_LARGE : TEX_SMALL);
	stamp(p, r, r > 4);
}

// Sine from a table. Every point of every line needs several, the real one is too slow for that.
static float wave(float x)
{
	static float table[1025];
	if (table[256] == 0)
		for (int i = 0; i <= 1024; i++)
			table[i] = sinf(i * TAU / 1024);
	x *= 1024 / TAU;
	int i = (int)x;
	if (x < i) i--;
	float f = x - i;
	i &= 1023;
	return table[i] + (table[i + 1] - table[i]) * f;
}

static Vec wobble(Vec p, int seed, float amp)
{
	if (amp <= 0)
		return p;
	float k = seed * 2.399f, m = boil > 0 ? (seed + (int)(boil * 5.5f) % 3) * 4.1f : 0, x = p.x, y = p.y;
	Vec o(wave(.085f * x + .05f * y + k) + .6f * wave(.17f * y - .06f * x + k * 1.7f) + .35f * wave(.31f * x + k * 2.3f + m),
		  wave(.08f * y - .06f * x + k * 1.3f) + .6f * wave(.16f * x + .05f * y + k * 2.1f) + .35f * wave(.29f * y + k * .7f + m));
	return p + o * (amp * .8f);
}

void stroke(const Line &l, const Pen &pen, const Xf &xf, float part)
{
	if (l.empty() || part <= 0)
		return;
	bool large = pen.width > 8;
	use(pen.color, large ? TEX_LARGE : TEX_SMALL);
	const float tex = large ? LARGE_SIZE * 0.5f / LARGE_RADIUS : SMALL_SIZE * 0.5f / SMALL_RADIUS;
	float left = 1e9f;
	if (part < 1)
	{
		left = 0;
		for (size_t i = 1; i < l.size(); i++)
			left += (l[i] - l[i - 1]).len();
		left *= part;
	}
	Vec last;
	float run = 0;
	const float ca = cosf(xf.a) * xf.s, sa = sinf(xf.a) * xf.s;
	auto point = [&](Vec local, bool first) {
		Vec q = wobble(local, pen.seed, pen.amp), p(xf.p.x + q.x * ca - q.y * sa, xf.p.y + q.x * sa + q.y * ca);
		float r = pen.width * 0.5f * (1 + .1f * wave(run * .11f + pen.seed) + .05f * wave(run * .43f));
		if (!first)
		{
			Vec d = p - last;
			float n = d.len();
			if (n > 0.01f)
			{
				// body of the segment: the middle column of the brush, stretched
				Vec s = d.left() * (r * tex / n);
				batch.push_back({last.x + s.x, last.y + s.y, .5f, 0});
				batch.push_back({p.x + s.x, p.y + s.y, .5f, 0});
				batch.push_back({p.x - s.x, p.y - s.y, .5f, 1});
				batch.push_back({last.x - s.x, last.y - s.y, .5f, 1});
				run += n;
			}
		}
		stamp(p, r, large);
		last = p;
	};
	point(l[0], true);
	for (size_t i = 1; i < l.size() && left > 0; i++)
	{
		Vec a = l[i - 1], d = l[i] - a;
		float n = d.len(), m = n < left ? n : left;
		if (n < 1e-4f)
			continue;
		// long lines get extra points, otherwise they could not wobble
		float step = pen.amp > 0 ? 9 / (xf.s > 1 ? xf.s : 1) : n;
		int k = (int)(m / step) + 1;
		for (int j = 1; j <= k; j++)
			point(a + d * (m * j / k / n), false);
		left -= n;
	}
}

void strokes(const std::vector<Line> &ls, const Pen &pen, const Xf &xf)
{
	for (auto &l : ls)
		stroke(l, pen, xf);
}

void fillConvex(const Line &l, Color c, const Xf &xf)
{
	use(c, TEX_NONE);
	for (size_t i = 1; i + 1 < l.size(); i += 2)
	{
		Vec a = xf(l[0]), b = xf(l[i]), d = xf(l[i + 1]), e = xf(l[i + 2 < l.size() ? i + 2 : i + 1]);
		for (Vec v : {a, b, d, e})
			batch.push_back({v.x, v.y, 0, 0});
	}
}

void fillRect(float x, float y, float w, float h, Color c) { fillConvex({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, c); }

Line circle(Vec c, float r, float ry, float from, float to)
{
	if (ry <= 0) ry = r;
	int n = (int)(fabsf(to - from) / 360 * TAU * r / 4);
	n = n < 8 ? 8 : n;
	Line l;
	for (int i = 0; i <= n; i++)
	{
		float a = (from + (to - from) * i / n) * PI / 180;
		l.push_back({c.x + r * cosf(a), c.y + ry * sinf(a)});
	}
	return l;
}

Line box(float x, float y, float w, float h, float r)
{
	Line l;
	const Vec c[4] = {{x + w - r, y + r}, {x + w - r, y + h - r}, {x + r, y + h - r}, {x + r, y + r}};
	for (int k = 0; k < 4; k++)
		for (int i = 0; i <= 3; i++)
			l.push_back(c[k] + fromAngle((k - 1) * PI / 2 + i * PI / 6) * r);
	l.push_back(l[0]);
	return l;
}

std::vector<Line> path(const char *d)
{
	std::vector<Line> out;
	char cmd = 'M';
	auto num = [&]() { while (*d == ' ' || *d == ',') d++; return strtof(d, (char **)&d); };
	for (;;)
	{
		while (*d == ' ' || *d == ',') d++;
		if (!*d) break;
		if (*d >= 'A' && *d <= 'Z') cmd = *d++;
		if (cmd == 'Z') { out.back().push_back(out.back()[0]); continue; }
		const char *before = d;
		Vec a; a.x = num(); a.y = num();
		if (d == before) break; // not a number
		if (cmd == 'M') { out.push_back({a}); cmd = 'L'; }
		else if (cmd == 'L') out.back().push_back(a);
		else if (cmd == 'Q')
		{
			Vec b; b.x = num(); b.y = num();
			Vec s = out.back().back();
			for (int i = 1; i <= 6; i++)
			{
				float t = i / 6.0f;
				out.back().push_back(s * ((1 - t) * (1 - t)) + a * (2 * t * (1 - t)) + b * (t * t));
			}
		}
	}
	return out;
}

// Hand lettering, capitals only. Box of 10 units height, baseline at 10.
struct Glyph { const char *c; float w; const char *d; };
static const Glyph glyphs[] = {
	{"A", 6, "M0,10L3,0L6,10M1.2,6.6L4.8,6.4"}, {"B", 5.6, "M0,0L0,10M0,0Q5.5,0 5,2.6Q4.5,4.8 0,4.8M0,4.8Q6,4.8 5.7,7.5Q5.4,10 0,10"},
	{"C", 5.6, "M5.5,1.6Q4.5,0 3,0Q0,0 0,5Q0,10 3,10Q4.8,10 5.7,8.3"}, {"D", 5.8, "M0,0L0,10M0,0Q5.8,0 5.8,5Q5.8,10 0,10"},
	{"E", 4.8, "M4.8,0L0,0L0,10L5,10M0,4.8L4.2,4.8"}, {"F", 4.6, "M4.8,0L0,0L0,10M0,4.8L4,4.8"},
	{"G", 5.9, "M5.5,1.6Q4.5,0 3,0Q0,0 0,5Q0,10 3,10Q5.8,10 5.9,5.8L3.5,5.8"}, {"H", 5.4, "M0,0L0,10M5.4,0L5.4,10M0,5L5.4,4.8"},
	{"I", 0.4, "M0.2,0L0.2,10"}, {"J", 3.8, "M3.8,0L3.8,7.5Q3.8,10 2,10Q0.2,10 0,8"}, {"K", 5.4, "M0,0L0,10M5.2,0L0,5.8M1.8,4.2L5.6,10"},
	{"L", 4.6, "M0,0L0,10L4.8,10"}, {"M", 7, "M0,10L0.6,0L3.5,6L6.4,0L7,10"}, {"N", 5.6, "M0,10L0,0L5.6,10L5.6,0"},
	{"O", 6, "M3,0Q0,0 0,5Q0,10 3,10Q6,10 6,5Q6,0 3,0"}, {"P", 5.3, "M0,10L0,0Q5.6,0 5.3,3Q5,5.6 0,5.6"},
	{"Q", 6.2, "M3,0Q0,0 0,5Q0,10 3,10Q6,10 6,5Q6,0 3,0M3.8,7.2L6.3,10.7"}, {"R", 5.5, "M0,10L0,0Q5.6,0 5.3,2.8Q5,5.2 0,5.2M2.2,5.2L5.6,10"},
	{"S", 5.4, "M5.2,1.4Q4.2,0 2.7,0Q0.2,0 0.3,2.5Q0.4,4.4 2.8,4.9Q5.5,5.4 5.5,7.5Q5.4,10 2.8,10Q0.8,10 0,8.4"}, {"T", 5.6, "M0,0L5.6,0M2.8,0L2.8,10"},
	{"U", 5.6, "M0,0L0,6.5Q0,10 2.8,10Q5.6,10 5.6,6.5L5.6,0"}, {"V", 5.8, "M0,0L2.9,10L5.8,0"}, {"W", 8, "M0,0L1.8,10L4,3L6.2,10L8,0"},
	{"X", 5.4, "M0,0L5.4,10M5.4,0L0,10"}, {"Y", 5.6, "M0,0L2.8,5L5.6,0M2.8,5L2.8,10"}, {"Z", 5.2, "M0,0L5.2,0L0,10L5.4,10"},
	{"Ä", 6, "M0,10L3,1L6,10M1.2,6.6L4.8,6.4M1.4,-2L1.4,-1.8M4.6,-2L4.6,-1.8"}, {"Ö", 6, "M3,0.6Q0,0.6 0,5.3Q0,10 3,10Q6,10 6,5.3Q6,0.6 3,0.6M1.5,-2L1.5,-1.8M4.5,-2L4.5,-1.8"},
	{"Ü", 5.6, "M0,0.6L0,6.5Q0,10 2.8,10Q5.6,10 5.6,6.5L5.6,0.6M1.4,-2L1.4,-1.8M4.2,-2L4.2,-1.8"},
	{"0", 5.4, "M2.7,0Q0,0 0,5Q0,10 2.7,10Q5.4,10 5.4,5Q5.4,0 2.7,0"}, {"1", 2.6, "M0,2.2L2.6,0L2.6,10"}, {"2", 5.2, "M0.2,2Q0.8,0 2.7,0Q5.2,0 5,2.8Q4.7,5 0,10L5.4,10"},
	{"3", 5.2, "M0.2,0.4Q5.2,-0.8 5,2.4Q4.8,4.7 1.8,4.7Q5.5,4.7 5.4,7.4Q5.2,10 2.6,10Q0.8,10 0,8.6"}, {"4", 5.8, "M4.2,10L4.2,0L0,7L5.8,7"},
	{"5", 5.2, "M5,0L0.8,0L0.4,4.4Q5.4,3 5.3,6.8Q5.2,10 2.4,10Q0.8,10 0,8.8"}, {"6", 5.2, "M4.6,0.4Q0,1 0,6.4Q0,10 2.7,10Q5.3,10 5.3,7Q5.2,4.4 2.7,4.4Q0.6,4.4 0,6.4"},
	{"7", 5.2, "M0,0L5.3,0L1.8,10"}, {"8", 5.2, "M2.6,4.6Q0.2,4.2 0.3,2.3Q0.5,0 2.6,0Q4.8,0 4.9,2.3Q5,4.2 2.6,4.6Q0,5.2 0,7.5Q0.2,10 2.6,10Q5.2,10 5.3,7.5Q5.2,5.2 2.6,4.6"},
	{"9", 5.2, "M5.3,3.6Q4.8,5.6 2.6,5.6Q0,5.6 0,3Q0,0 2.6,0Q5.3,0 5.3,3.6Q5.3,9 1,10"},
	{".", 0.6, "M0.3,9.8L0.3,10"}, {",", 0.8, "M0.6,9.6L0,11.8"}, {":", 0.6, "M0.3,3.4L0.3,3.6M0.3,8.8L0.3,9"}, {"!", 0.6, "M0.3,0L0.3,6.8M0.3,9.8L0.3,10"},
	{"?", 4.6, "M0,2Q0.4,0 2.3,0Q4.8,0 4.6,2.6Q4.4,4.4 2.3,5.4L2.3,7M2.3,9.8L2.3,10"}, {"-", 3.6, "M0,5.2L3.6,5"}, {"+", 4.6, "M0,5.2L4.6,5.2M2.3,2.9L2.3,7.5"},
	{"/", 4, "M4,-0.4L0,10.4"}, {"(", 2, "M2,-0.6Q-1.2,5 2,10.6"}, {")", 2, "M0,-0.6Q3.2,5 0,10.6"}, {"'", 0.6, "M0.3,0L0.3,2.2"}, {"×", 4, "M0,3L4,7.4M4,3L0,7.4"},
	{">", 4, "M0,1.8L4,5.2L0,8.6"}, {"<", 4, "M4,1.8L0,5.2L4,8.6"},
};

struct Segment { Vec a, b, dir; };
struct Parsed { float w; std::vector<Line> lines; std::vector<Segment> thin; };

static std::vector<Segment> thinOut(const std::vector<Line> &lines)
{
	std::vector<Segment> out;
	for (auto &l : lines)
		for (size_t i = 0, j; i + 1 < l.size(); i = j)
		{
			j = i + 1;
			Vec first = l[j] - l[i];
			// curves get by with fewer points, corners stay
			for (Vec n; j + 1 < l.size() && (n = l[j + 1] - l[j], dot(first, n) > .85f * first.len() * n.len()); j++);
			Vec d = l[j] - l[i];
			float n = d.len();
			out.push_back({l[i], l[j], n > .01f ? d * (1 / n) : Vec(1, 0)});
		}
	return out;
}

static const Parsed *glyph(const char *&s)
{
	static std::map<std::string, Parsed> font;
	if (font.empty())
		for (auto &g : glyphs)
			{
			auto lines = path(g.d);
			font[g.c] = {g.w, lines, thinOut(lines)};
		}
	int n = (*s & 0x80) ? ((*s & 0xE0) == 0xC0 ? 2 : 3) : 1;
	std::string key;
	while (n-- && *s)
		key += *s++;
	auto it = font.find(key);
	return it == font.end() ? nullptr : &it->second;
}

constexpr float GAP = 2.3f, SPACE = 4;
float textWidth(const char *s, float size)
{
	float w = 0;
	while (*s)
	{
		const Parsed *g = glyph(s);
		w += g ? g->w + GAP : SPACE;
	}
	return (w > 0 ? w - GAP : 0) * size / 10;
}

void text(const char *s, float x, float y, float size, Color c, int align, float width)
{
	if (align)
		x -= textWidth(s, size) * align / 2;
	Pen pen(c, width > 0 ? width : clampf(size * .135f, 2.1f, 8), 1, 0);
	int i = 0;
	while (*s)
	{
		const Parsed *g = glyph(s);
		if (g)
		{
			// every letter sits a little different, as written by hand
			Xf xf;
			xf.p = {x, y + sinf(i * 2.1f + size) * size * .025f};
			xf.a = sinf(i * 3.7f) * .025f;
			xf.s = size / 10;
			strokes(g->lines, pen, xf);
		}
		x += (g ? g->w + GAP : SPACE) * size / 10;
		i++;
	}
}

void plainText(const char *s, float x, float y, float size, Color c)
{
	use(c, TEX_NONE);
	const float k = size / 10, r = 1.15f;
	while (*s)
	{
		const Parsed *g = glyph(s);
		if (g)
			for (auto &t : g->thin)
			{
				Vec d = t.dir * r, a = t.a * k + Vec(x, y) - d, b = t.b * k + Vec(x, y) + d, e = d.left();
				for (Vec v : {a + e, b + e, b - e, a - e})
					batch.push_back({v.x, v.y, 0, 0});
			}
		x += (g ? g->w + GAP : SPACE) * k;
	}
}
