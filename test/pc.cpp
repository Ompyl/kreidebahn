// The whole game on the PC: draws into memory, is played by scripts and checks itself.
#include <assert.h>
#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#define private public
#include "../src/game.h"
#undef private
#include "../src/sound.h"
#include "../src/winter.h"
#include "../src/update.h"
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include "../wii/update_key.h"

constexpr int PW = 854, PH = 480;
static float fb[PH][PW][3], canvas[PH][PW][3];
static int vertices, maxVertices, maxAnimated;
static bool paint = true, saved;

namespace gfx
{
void quads(const BoardVtx *v, int count, Color c, Tex tex)
{
	assert(count % 4 == 0 && count <= 65000);
	vertices += count;
	for (int i = 0; i < count; i++)
		assert(std::isfinite(v[i].x) && std::isfinite(v[i].y) && fabsf(v[i].x) < 5000 && fabsf(v[i].y) < 5000);
	if (!paint)
		return;
	const float col[3] = {(float)c.r, (float)c.g, (float)c.b};
	for (int i = 0; i < count; i += 4)
		for (int h = 0; h < 2; h++)
		{
			const BoardVtx &a = v[i], &b = v[i + 1 + h], &d = v[i + 2 + h];
			float area = (b.x - a.x) * (d.y - a.y) - (b.y - a.y) * (d.x - a.x);
			if (fabsf(area) < 1e-6f)
				continue;
			int x0 = std::max(0.f, std::min({a.x, b.x, d.x})), x1 = std::min(PW - 1.f, std::max({a.x, b.x, d.x}));
			int y0 = std::max(0.f, std::min({a.y, b.y, d.y})), y1 = std::min(PH - 1.f, std::max({a.y, b.y, d.y}));
			for (int y = y0; y <= y1; y++)
				for (int x = x0; x <= x1; x++)
				{
					float px = x + .5f, py = y + .5f;
					float w1 = ((px - a.x) * (d.y - a.y) - (py - a.y) * (d.x - a.x)) / area;
					float w2 = ((b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x)) / area, w0 = 1 - w1 - w2;
					if (w0 < 0 || w1 < 0 || w2 < 0 || (h && w2 == 0))
						continue;
					float alpha = c.a / 255.f;
					if (tex != TEX_NONE)
					{
						float n = tex == TEX_SMALL ? SMALL_SIZE : LARGE_SIZE, r = tex == TEX_SMALL ? SMALL_RADIUS : LARGE_RADIUS;
						float s = (w0 * a.u + w1 * b.u + w2 * d.u - .5f) * n, t = (w0 * a.v + w1 * b.v + w2 * d.v - .5f) * n;
						alpha *= clampf(r + .5f - sqrtf(s * s + t * t), 0, 1);
					}
					for (int k = 0; k < 3; k++)
						fb[y][x][k] += (col[k] - fb[y][x][k]) * alpha;
				}
		}
}
void saveCanvas() { memcpy(canvas, fb, sizeof fb); saved = true; }
void drawCanvas() { assert(saved); memcpy(fb, canvas, sizeof fb); }
}
namespace machine
{
std::string info() { return "TEST"; }
std::string pad(int k) { return k ? "MOTION PLUS: NEIN" : "MOTION PLUS: EINGEBAUT"; }
}
namespace audio
{
void play(Sound s, float v, float p) { assert(s < SND_COUNT && v >= 0 && v <= 1 && p > .2f && p < 3); }
float volume[LOOP_COUNT], speed[LOOP_COUNT];
void loop(Loop l, float v, float p) { assert(l < LOOP_COUNT && v >= 0 && v <= 1 && p > .2f && p < 5); volume[l] = v; speed[l] = p; }
}

static void shot(const char *name)
{
	FILE *o = fopen((std::string("out/") + name + ".ppm").c_str(), "wb");
	fprintf(o, "P6 %d %d 255\n", PW, PH);
	for (auto &r : fb)
		for (auto &p : r)
			for (float v : p)
				fputc((int)clampf(v, 0, 255), o);
	fclose(o);
}

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed++; } } while (0)

struct Player
{
	Game g;
	Pad pads[4];
	int old[4] = {};
	Player(uint32_t seed = 5) { g.init(seed); pads[0].connected = true; }
	void frame(float dt = .02f, bool draw = false)
	{
		for (int k = 0; k < 4; k++)
		{
			pads[k].pressed = pads[k].held & ~old[k];
			old[k] = pads[k].held;
			pads[k].rumble = 0;
		}
		g.update(dt, pads);
		if (draw)
		{
			bool still = g.dirty;
			vertices = 0;
			g.draw();
			maxVertices = std::max(maxVertices, vertices);
			if (!still) maxAnimated = std::max(maxAnimated, vertices);
		}
	}
	void wait(float s) { for (int i = 0; i < s * 50; i++) frame(); }
	void press(int b, int k = 0) { pads[k].held |= b; frame(); pads[k].held &= ~b; frame(); }
	void point(Vec p) { pads[0].pointing = true; pads[0].pointer = p; frame(); }
	void click(const char *label)
	{
		for (auto b : g.buttons)
			if (b.label == label)
			{
				point({b.x + b.w / 2, b.y + b.h / 2});
				press(BTN_A);
				return;
			}
		printf("no button %s on screen %d\n", label, g.screen);
		failed++;
	}
	void see(const char *name) { frame(.02f, true); shot(name); }
	// hold A and follow a line with the pointer
	void paintLine(const Line &l, float speed = 420)
	{
		wait(.5f);
		point(l[0]);
		pads[0].held = BTN_A;
		frame();
		for (size_t i = 1; i < l.size() && g.painting; i++)
		{
			Vec a = l[i - 1], d = l[i] - a;
			int n = std::max(1, (int)(d.len() / (speed / 50)));
			for (int k = 1; k <= n && g.painting; k++)
			{
				pads[0].pointer = a + d * (k / (float)n);
				frame();
			}
		}
		for (int i = 0; i < 25 && g.painting; i++) frame();
		pads[0].held = 0;
		frame();
	}
};

static void checkTrack(const Track &t, const char *what)
{
	float tight = 0;
	for (int i = 0; i < t.size(); i++)
	{
		Vec p = t.at(i);
		float step = (t.at(i + 1) - p).len();
		if (p.x < EDGE_X || p.x > W - EDGE_X || p.y < EDGE_TOP || p.y > H - EDGE_BOTTOM || step < 3 || step > 13)
		{
			printf("%s: bad point %d (%.0f %.0f) step %.1f\n", what, i, p.x, p.y, step);
			failed++;
			return;
		}
		tight = std::max(tight, fabsf(t.curvature(i)));
	}
	if (tight > 1 / 24.f)
	{
		printf("%s: radius only %.0f\n", what, 1 / tight);
		failed++;
	}
}

// four computer cars have to finish without getting lost
static float computerRace(Track t, uint32_t seed, int &respawns)
{
	Race r;
	for (int k = 0; k < 4; k++)
		r.cars[k].active = true, r.cars[k].color = k;
	r.start(t, 3, seed);
	Control none[4];
	bool blink[4] = {};
	for (int i = 0; i < 120 * 240; i++)
	{
		r.step(1 / 120.f, none);
		int done = 0;
		for (int k = 0; k < 4; k++)
		{
			bool b = r.cars[k].blink > 0;
			respawns += b && !blink[k];
			blink[k] = b;
			done += r.cars[k].done;
		}
		if (done == 4)
			return r.time;
	}
	return -1;
}

// "LEICHT" has to work for a child that does nothing at all, or steers at random
static void testEasy()
{
	for (auto &t : builtinTracks())
		for (int childish = 0; childish < 2; childish++)
		{
			Race r;
			r.cars[0].active = r.cars[0].human = true;
			r.cars[0].mode = STEER_EASY;
			r.start(t, 3, 4);
			Rng m(5);
			Control c[4];
			int i = 0;
			for (; i < 120 * 200 && !r.cars[0].done; i++)
			{
				if (childish && i % 40 == 0) c[0].steer = m.below(3) - 1;
				r.step(1 / 120.f, c);
			}
			printf("%-12s easy%s %.1f s\n", t.name.c_str(), childish ? ", random steering" : "", r.time);
			CHECK(r.cars[0].done);
		}
}

static void testTracks()
{
	for (auto &t : builtinTracks())
	{
		checkTrack(t, t.name.c_str());
		int respawns = 0;
		float a = computerRace(t, 3, respawns), b = computerRace(t, 99, respawns);
		printf("%-12s %4.0f px, %zu items, computer %.1f s / %.1f s, %d respawns\n", t.name.c_str(), t.length(), t.items.size(), a, b, respawns);
		CHECK(a > 0 && b > 0);
		CHECK(respawns <= 1);
	}
}

// all kinds of scribbles, the accepted ones must be drivable
static void testScribbles(int rounds)
{
	Rng r(42);
	int results[4] = {}, lost = 0;
	for (int i = 0; i < rounds; i++)
	{
		Line l;
		int kind = i % 4, n = 5 + r.below(9);
		if (kind < 2)
			for (int k = 0; k <= n * 12; k++)
			{
				float a = k * TAU / (n * 12);
				l.push_back(Vec(427 + cosf(a) * (330 + 60 * sinf(a * (n % 5 + 1) + i)), 250 + sinf(a) * (165 + 50 * cosf(a * (n % 4 + 2) + i))) + Vec(r.range(-3, 3), r.range(-3, 3)));
			}
		else
		{
			auto line = [&](Vec q) { Vec a = l.back(); for (int j = 1; j <= 20; j++) l.push_back(a + (q - a) * (j / 20.f)); };
			l.push_back({r.range(60, 790), r.range(80, 430)});
			for (int k = 0; k < n; k++) line({r.range(0, 854), r.range(0, 480)});
			if (kind == 2) line(l[0]);
		}
		Track t;
		StrokeResult q = t.fromStroke(l);
		results[q]++;
		if (q != STROKE_OK)
			continue;
		char name[32];
		snprintf(name, sizeof name, "scribble %d", i);
		checkTrack(t, name);
		for (int k = 0; k < 12; k++)
		{
			Vec p = t.at(r.below(t.size())) + Vec(r.range(-20, 20), r.range(-20, 20));
			ItemType y = (ItemType)r.below(3);
			if (t.itemFits(y, p)) t.addItem(y, p);
		}
		float time = computerRace(t, i + 1, lost);
		if (time < 0)
		{
			printf("%s not finished, length %.0f\n", name, t.length());
			failed++;
		}
		if (i == 2 || i == 6)
		{
			fillRect(0, 0, W, H, BOARD);
			t.draw(i);
			flush();
			shot(i == 2 ? "20_scribble" : "21_scribble");
		}
	}
	printf("scribbles: %d ok, %d short, %d open, %d tight; %d respawns\n", results[0], results[1], results[2], results[3], lost);
	CHECK(results[0] > rounds / 3);
}

// a whole evening, played through the real menus
static void testPlay()
{
	Line l;
	for (int k = 0; k <= 80; k++)
	{
		float a = k * TAU / 80 - 2;
		l.push_back({427 + cosf(a) * (300 + 60 * sinf(3 * a)), 255 + sinf(a) * (140 + 40 * cosf(2 * a))});
	}
	Player p;
	CHECK(p.g.tracks.size() == 6);
	p.wait(3);
	p.see("01_title");
	p.click("SO GEHT'S");
	p.see("02_help");
	p.click("ALLES KLAR");
	p.click("STRECKE MALEN");
	CHECK(p.g.screen == Game::PAINT);
	p.wait(2);
	p.see("03_paint_hint");
	// the explanation, and closing it must not start a line
	p.click("i");
	CHECK(p.g.info && !p.g.painting);
	p.see("03_info");
	for (auto b : p.g.buttons) p.point({b.x + 20, b.y + 20});
	p.pads[0].held = BTN_A;
	p.wait(1);
	CHECK(!p.g.info && !p.g.painting && p.g.screen == Game::PAINT);
	p.pads[0].held = 0;
	p.frame();
	p.click("i");
	p.press(BTN_B);
	CHECK(!p.g.info && !p.g.painting);
	p.paintLine({{300, 200}, {340, 200}, {330, 230}});
	CHECK(p.g.screen == Game::PAINT);
	p.see("04_too_short");
	p.wait(5);
	{
		Player q(9);
		q.click("STRECKE MALEN");
		q.wait(.5f);
		q.point(l[0]);
		q.pads[0].held = BTN_A;
		for (int i = 0; i < 50; i++)
			for (int k = 0; k < 3; k++)
				q.pads[0].pointer = l[i], q.frame();
		q.see("05_painting");
	}
	p.paintLine(l);
	CHECK(p.g.screen == Game::DECORATE);
	if (p.g.screen != Game::DECORATE)
		return;
	p.point(p.g.draft.at(40));
	p.press(BTN_A);
	p.click("TINTE");
	p.point(p.g.draft.at(90));
	p.press(BTN_A);
	CHECK(p.g.draft.items.size() == 2);
	p.click("ANDERER NAME");
	p.click("SCHWAMM");
	p.point(p.g.draft.at(130));
	p.see("06_decorate");
	p.press(BTN_A);
	CHECK(p.g.draft.items.size() == 3);
	p.press(BTN_B);
	CHECK(p.g.draft.items.size() == 2);
	p.click("ZURÜCK");
	CHECK(p.g.draft.items.size() == 1);
	p.see("06_tip_undo");
	for (auto b : std::vector<MenuButton>(p.g.buttons))
	{
		p.point({b.x + b.w / 2, b.y + b.h / 2});
		p.see(("06_tip_" + b.label).c_str());
	}
	p.click("ZURÜCK");
	p.click("ZURÜCK"); // nothing left
	CHECK(p.g.draft.items.empty());
	p.click("TURBO");
	p.point(p.g.draft.at(40));
	p.press(BTN_A);
	p.click("TINTE");
	p.point(p.g.draft.at(90));
	p.press(BTN_A);
	CHECK(p.g.draft.items.size() == 2);
	p.click("FERTIG!");
	CHECK(p.g.screen == Game::JOIN && p.g.tracks.size() == 7 && !p.g.tracks.back().file.empty());
	p.pads[1].connected = p.pads[2].connected = true;
	p.press(BTN_2, 0);
	p.press(BTN_2, 2);
	p.press(BTN_1, 2);
	CHECK(p.g.computers == 0);
	p.see("07_join");
	// only the first remote controls this screen, the others choose their cars
	p.press(BTN_B, 2);
	p.press(BTN_HOME, 1);
	p.press(BTN_A, 2);
	CHECK(p.g.screen == Game::JOIN && p.g.master == 0 && !p.g.askQuit);
	p.press(BTN_2, 2);
	CHECK(!p.g.seats[1].human && p.g.seats[2].human && p.g.seats[2].pad == 2 && p.g.seats[2].mode == STEER_TILT);
	p.press(BTN_2, 2);
	CHECK(p.g.seats[3].pad == 2);
	p.press(BTN_2, 2);
	CHECK(p.g.humans() == 2 && p.g.seats[0].pad == 0 && p.g.seats[1].pad == 2 && p.g.seats[1].mode == STEER_TILT);
	// only as many computers as there are cars left
	p.click("COMPUTER: 0");
	p.click("COMPUTER: 1");
	CHECK(p.g.computers == 2);
	p.see("07_join_computers");
	p.click("COMPUTER: 2");
	CHECK(p.g.computers == 0);
	p.click("COMPUTER: 0");
	p.click("COMPUTER: 1");
	p.press(BTN_2, 1);
	CHECK(p.g.humans() == 3 && p.g.computers == 1);
	p.pads[3].connected = true;
	p.press(BTN_2, 3);
	CHECK(p.g.humans() == 4 && p.g.computers == 0);
	p.press(BTN_2, 3); // no other car is free
	CHECK(p.g.humans() == 4 && p.g.seats[3].pad == 3);
	p.click("COMPUTER: 0");
	CHECK(p.g.computers == 0);
	p.see("07_join_full");
	p.press(BTN_MINUS, 1);
	p.press(BTN_MINUS, 3);
	p.click("COMPUTER: 0");
	p.click("COMPUTER: 1");
	CHECK(p.g.humans() == 2 && p.g.computers == 2);
	CHECK(p.g.seats[1].human && p.g.seats[1].pad == 2 && p.g.seats[1].mode == STEER_TILT);
	p.press(BTN_PLUS, 0);
	CHECK(p.g.screen == Game::RACE);
	// the humans steer with the real buttons
	int frames = 0;
	bool seen[3] = {};
	int before = 0, fastLaps = 0;
	while (p.g.screen == Game::RACE && frames++ < 50 * 200)
	{
		for (int k = 0; k < 2; k++)
		{
			Car &c = p.g.race.cars[k];
			Pad &q = p.pads[c.pad];
			Vec d = p.g.race.track->at(c.index + 6) - c.p;
			float e = wrapAngle(atan2f(d.y, d.x) - c.a);
			q.held = c.v.len() < 150 - 300 * fabsf(e) ? BTN_2 : 0;
			if (c.mode == STEER_PAD) q.held |= e > .08f ? BTN_DOWN : e < -.08f ? BTN_UP : 0;
			else q.tilt = clampf(e * 2, -1, 1);
		}
		p.frame(.02f, frames % 25 == 0);
		int lead = 0;
		for (auto &c : p.g.race.cars) lead = std::max(lead, c.lap);
		if (p.g.screen == Game::RACE && lead != before)
		{
			before = lead;
			p.wait(2); // it takes a moment
			bool fast = audio::speed[LOOP_RACE] > 1.09f;
			CHECK(fast == (lead >= p.g.race.laps - 1));
			fastLaps += fast && lead < p.g.race.laps;
		}
		if (!seen[0] && p.g.race.countdown < 1.9f)
		{
			seen[0] = true;
			p.see("08_countdown");
			CHECK(!audio::volume[LOOP_RACE] && !audio::volume[LOOP_MUSIC]);
		}
		if (!seen[1] && p.g.race.time > 5)
		{
			seen[1] = true;
			p.see("09_race");
			CHECK(audio::volume[LOOP_RACE] > 0 && !audio::volume[LOOP_MUSIC]);
			p.pads[0].held = 0;
			p.press(BTN_HOME);
			CHECK(p.g.paused);
			float t = p.g.race.time;
			p.wait(1);
			CHECK(p.g.race.time == t);
			p.see("10_pause");
			// held upright or sideways, the pad works both ways and ends at both ends
			auto focused = [&]() { return p.g.focus < 0 ? std::string() : p.g.buttons[p.g.focus].label; };
			p.pads[0].pointing = false;
			p.press(BTN_DOWN);
			CHECK(focused() == "WEITER");
			for (auto way : {std::pair<int, int>{BTN_DOWN, BTN_UP}, {BTN_LEFT, BTN_RIGHT}})
			{
				p.press(way.first);
				CHECK(focused() == "NEU STARTEN");
				p.press(way.first);
				p.press(way.first);
				CHECK(focused() == "AUFHÖREN");
				p.press(way.second);
				p.press(way.second);
				p.press(way.second);
				CHECK(focused() == "WEITER");
			}
			// the hidden debug display: not too early, once per hold
			const int combo = BTN_B | BTN_1 | BTN_MINUS | BTN_DOWN;
			p.pads[0].held = combo & ~BTN_MINUS;
			p.wait(2);
			CHECK(!p.g.debug);
			p.pads[0].held = combo;
			p.wait(.9f);
			CHECK(!p.g.debug);
			p.wait(2);
			CHECK(p.g.debug && p.g.debugLines.size() == 7);
			p.see("10_debug");
			p.pads[0].held = 0;
			p.frame();
			p.pads[0].held = combo;
			p.wait(1.2f);
			CHECK(!p.g.debug);
			p.pads[0].held = 0;
			p.frame();
			CHECK(p.g.paused);
			p.click("WEITER");
			CHECK(!p.g.paused);
		}
		if (!seen[2] && p.g.race.time > 9)
		{
			seen[2] = true;
			p.pads[2].connected = false;
			p.frame();
			CHECK(p.g.paused && p.g.missing);
			p.pads[2].connected = true;
			p.click("WEITER");
			CHECK(!p.g.paused);
		}
	}
	CHECK(p.g.screen == Game::RESULT);
	CHECK(fastLaps == 1);
	for (auto &q : p.pads) q.held = 0;
	p.wait(1.6f);
	p.see("11_result");
	CHECK(!audio::volume[LOOP_RACE] && audio::volume[LOOP_MUSIC] > 0);
	printf("race: %.1f s, best lap %.2f, ghost %zu\n", p.g.race.time, p.g.tracks[6].best, p.g.tracks[6].ghost.size());
	CHECK(p.g.tracks[6].best > 0);
	p.click("ANDERE");
	p.see("12_select");

	// everything must still be there after switching off
	Player q(8);
	CHECK(q.g.tracks.size() == 7);
	if (q.g.tracks.size() != 7)
		return;
	auto &a = p.g.tracks[6], &b = q.g.tracks[6];
	CHECK(a.name == b.name && a.size() == b.size() && a.items.size() == b.items.size() && fabsf(a.best - b.best) < .01f && a.ghost.size() == b.ghost.size());
	// time trial with the ghost
	q.click("RENNEN FAHREN");
	q.click(">");
	CHECK(q.g.page == 1);
	q.point({180, 150});
	q.press(BTN_A);
	CHECK(q.g.screen == Game::JOIN);
	q.press(BTN_PLUS);
	CHECK(q.g.screen == Game::JOIN); // nobody has joined yet
	q.press(BTN_2);
	CHECK(q.g.computers == 0);
	q.press(BTN_PLUS);
	CHECK(q.g.screen == Game::RACE && q.g.race.showGhost);
	for (int i = 0; i < 50 * 8; i++)
	{
		q.pads[0].held = i > 230 ? BTN_2 : 0;
		q.frame();
	}
	q.see("13_time_trial");
	q.pads[0].held = 0;
	q.press(BTN_HOME);
	q.click("AUFHÖREN");
	CHECK(q.g.screen == Game::SELECT);
	q.point({180, 150});
	q.press(BTN_A);
	q.click("WEG");
	CHECK(q.g.askDelete);
	q.see("14_delete");
	q.click("NEIN");
	CHECK(q.g.tracks.size() == 7);
	q.click("WEG");
	q.click("JA");
	CHECK(q.g.tracks.size() == 6);
	Player z;
	CHECK(z.g.tracks.size() == 6);

	// only with the D-pad, without a sensor bar
	Player d(4);
	d.press(BTN_DOWN);
	d.press(BTN_DOWN);
	d.press(BTN_A);
	CHECK(d.g.screen == Game::PAINT);
	d.wait(.5f);
	const int way[] = {BTN_UP, BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP}, steps[] = {35, 60, 70, 60, 60};
	for (int k = 0; k < 5; k++)
		for (int i = 0; i < steps[k] && d.g.screen == Game::PAINT; i++)
		{
			d.pads[0].held = BTN_A | way[k];
			d.frame();
		}
	CHECK(d.g.screen == Game::DECORATE);
	d.pads[0].held = 0;
	d.frame();
	d.press(BTN_DOWN);
	for (int i = 0; i < 6; i++) d.press(BTN_RIGHT);
	d.press(BTN_DOWN);
	CHECK(d.g.buttons[d.g.focus].label == "ZURÜCK");
	d.press(BTN_UP);
	d.press(BTN_A);
	CHECK(d.g.screen == Game::JOIN);
	storage::remove(d.g.tracks.back());

	Player h;
	h.press(BTN_HOME);
	CHECK(h.g.askQuit);
	h.click("JA");
	CHECK(h.g.quit);
}

// small children: random buttons and pointing at everything
static void testMonkeys(int count)
{
	paint = false;
	for (int s = 1; s <= count; s++)
	{
		Player p(s);
		Rng m(s * 77);
		for (auto &q : p.pads) q.connected = true;
		int visited = 0;
		if (s % 2 == 0) // half of them start in the middle of a race
		{
			p.click("RENNEN FAHREN");
			p.point({180, 150});
			p.press(BTN_A);
			for (int k = 0; k < 4; k++) p.press(BTN_2, k);
			p.press(BTN_PLUS);
			CHECK(p.g.screen == Game::RACE);
		}
		p.g.debug = s % 3 == 0;
		for (int i = 0; i < 50 * 120; i++)
		{
			for (auto &q : p.pads)
			{
				if (m.f() < .05f) q.held ^= 1 << m.below(11);
				if (m.f() < .3f) q.held &= ~BTN_HOME;
				if (m.f() < .001f) q.connected = !q.connected;
				q.pointing = m.f() < .95f;
				if (m.f() < .1f) q.pointer = {m.range(-50, 900), m.range(-50, 530)};
				else q.pointer += Vec(m.range(-20, 20), m.range(-20, 20));
				q.tilt = m.range(-1, 1);
			}
			p.frame(m.f() < .01f ? .3f : .02f, i % 5 == 0);
			visited |= 1 << p.g.screen;
			p.g.quit = false;
		}
		printf("monkey %d: screens %02x, %zu tracks\n", s, visited, p.g.tracks.size());
	}
	paint = true;
}

static void testFiles()
{
	Rng r(6);
	FILE *f = fopen("out/sd/tracks/track900.txt", "wb");
	for (int i = 0; i < 5000; i++) fputc(r.below(256), f);
	fclose(f);
	f = fopen("out/sd/tracks/track901.txt", "w");
	fputs("KREIDEBAHN1\nn X\np 10 10\np nan nan\n", f);
	fclose(f);
	f = fopen("out/sd/tracks/track902.txt", "w");
	fputs("KREIDEBAHN1\nn X\n", f);
	for (int i = 0; i < 90; i++) fputs(i % 2 ? "p nan 5\n" : "p 1e30 -4\n", f);
	fputs("end\n", f);
	fclose(f);
	for (auto &t : storage::load()) CHECK(t.file < "track900.txt");
}

// The server is the folder out/server, made by tools/publish.py with a key of its own
struct TestHost : update::Host
{
	std::vector<uint8_t> key;
	int loaded = 0, breakAfter = -1;
	bool flip = false;
	int locks = 0;
	bool get(const std::string &name, uint32_t maxSize, const Sink &sink) override
	{
		CHECK(locks == 0);
		std::ifstream f("out/server/" + name, std::ios::binary);
		std::stringstream s;
		s << f.rdbuf();
		std::string d = s.str();
		if (!f || d.size() > maxSize) return false;
		const bool file = name != "list.txt";
		if (file && breakAfter >= 0 && loaded >= breakAfter)
		{
			sink((const uint8_t *)d.data(), d.size() / 2); // connection lost
			return false;
		}
		if (file) loaded++;
		if (file && flip) d[d.size() / 2] ^= 1;
		for (size_t i = 0; i < d.size(); i += 1000)
			if (!sink((const uint8_t *)d.data() + i, std::min<size_t>(1000, d.size() - i))) return false;
		return true;
	}
	bool verify(const uint8_t hash[32], const std::vector<uint8_t> &sig) override
	{
		// the DER frame of a public key on P-256
		std::vector<uint8_t> der = {0x30, 0x59, 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07, 0x03, 0x42, 0x00};
		der.insert(der.end(), key.begin(), key.end());
		const uint8_t *p = der.data();
		EVP_PKEY *k = d2i_PUBKEY(nullptr, &p, der.size());
		EVP_PKEY_CTX *c = k ? EVP_PKEY_CTX_new(k, nullptr) : nullptr;
		bool good = c && EVP_PKEY_verify_init(c) == 1 && EVP_PKEY_verify(c, sig.data(), sig.size(), hash, 32) == 1;
		EVP_PKEY_CTX_free(c);
		EVP_PKEY_free(k);
		return good;
	}
	void lock() override { CHECK(locks++ == 0); }
	void unlock() override { CHECK(--locks == 0); }
};

static std::string slurp(const std::string &p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void spill(const std::string &p, const std::string &d) { std::ofstream(p, std::ios::binary) << d; }
static bool there(const std::string &p) { struct stat st; return stat(p.c_str(), &st) == 0; }

static void testUpdate()
{
	Sha256 a, b;
	a.add("abc", 3);
	CHECK(a.hex() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
	std::string million(1000000, 'a');
	b.add(million.data(), million.size());
	CHECK(b.hex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
	for (const char *p : {"apps/kreidebahn/boot.dol", "apps/x/a b.txt", "apps/WiiMC-SS/meta.xml"}) CHECK(update::goodPath(p));
	for (const char *p : {"", "apps/", "boot.dol", "nand.bin", "apps/../nand.bin", "apps/./x", "apps//x", "/apps/x", "apps/x/", "apps/x.", "apps/x ", "apps/a:b", "apps/a\\b", "apps/.x", "Apps/x/y", "apps/kreidebahn/update.txt", "apps/kreidebahn/update.todo"})
		CHECK(!update::goodPath(p));

	const std::string card = "out/card/", dol = card + "apps/kreidebahn/boot.dol", extra = card + "apps/new/deep/data.bin", big(300000, 'n');
	auto publish = []() { CHECK(system("KREIDEBAHN_KEY=out/key.pem python3 ../tools/publish.py out/offer out/server > /dev/null") == 0); };
	auto reset = [&]() {
		CHECK(system("rm -rf out/card && mkdir -p out/card/apps/kreidebahn") == 0);
		spill(dol, "old game");
	};
	CHECK(system("rm -rf out/offer out/server && mkdir -p out/offer/apps/kreidebahn out/offer/apps/new/deep && openssl ecparam -name prime256v1 -genkey -noout -out out/key.pem"
				 " && openssl ec -in out/key.pem -pubout -outform DER 2>/dev/null | tail -c 65 > out/key.pub") == 0);
	const std::string pub = slurp("out/key.pub");
	TestHost h;
	h.key.assign(pub.begin(), pub.end());
	spill("out/offer/apps/kreidebahn/boot.dol", big);
	spill("out/offer/apps/new/deep/data.bin", "more");
	publish();
	const std::string list = slurp("out/server/list.txt");

	reset();
	CHECK(update::run(h, card) == update::READY && h.loaded == 2);
	CHECK(slurp(dol) == big && slurp(dol + ".old") == "old game" && slurp(extra) == "more" && !there(dol + ".new") && !there(card + "apps/kreidebahn/update.todo"));
	CHECK(update::run(h, card) == update::CURRENT && h.loaded == 2);

	// signed by somebody else, changed afterwards, or cut off
	TestHost foreign;
	foreign.key.assign(UPDATE_KEY, UPDATE_KEY + 65);
	reset();
	CHECK(update::run(foreign, card) == update::FAILED && slurp(dol) == "old game" && foreign.loaded == 0);
	for (size_t at = 0; at < list.size(); at += 7)
	{
		std::string bad = list;
		bad[at] ^= 1;
		spill("out/server/list.txt", bad);
		CHECK(update::run(h, card) == update::FAILED);
		spill("out/server/list.txt", list.substr(0, at));
		CHECK(update::run(h, card) == update::FAILED);
	}
	spill("out/server/list.txt", list);
	CHECK(slurp(dol) == "old game" && !there(extra));

	h.flip = true; // right list, wrong file
	CHECK(update::run(h, card) == update::FAILED && slurp(dol) == "old game" && !there(dol + ".new"));
	h.flip = false;

	h.loaded = 0; // lost after the first file: nothing is changed, and it is not loaded twice
	h.breakAfter = 1;
	CHECK(update::run(h, card) == update::FAILED && slurp(dol) == "old game" && there(dol + ".new"));
	h.breakAfter = -1;
	CHECK(update::run(h, card) == update::READY && h.loaded == 2 && slurp(dol) == big && slurp(extra) == "more");

	// switched off at any moment of the exchange
	for (int step = 0; step < 4; step++)
	{
		reset();
		CHECK(system("mkdir -p out/card/apps/new/deep") == 0);
		spill(card + "apps/kreidebahn/update.todo", "77\napps/kreidebahn/boot.dol\napps/new/deep/data.bin\nend\n");
		spill(extra + ".new", "more");
		if (step == 0) spill(dol + ".new", big);
		if (step == 1) spill(dol + ".new", big), rename(dol.c_str(), (dol + ".old").c_str());
		if (step == 2) spill(dol, big);
		if (step == 3) spill(dol, big), rename((extra + ".new").c_str(), extra.c_str());
		update::finishInstall(card);
		CHECK(slurp(dol) == big && slurp(extra) == "more" && !there(card + "apps/kreidebahn/update.todo") && slurp(card + "apps/kreidebahn/update.txt") == "77\n");
	}
	reset(); // the list of changes itself was cut off
	spill(card + "apps/kreidebahn/update.todo", "77\napps/kreidebahn/boot.d");
	update::finishInstall(card);
	CHECK(slurp(dol) == "old game" && !there(card + "apps/kreidebahn/update.todo") && !there(card + "apps/kreidebahn/update.txt"));

	// an older list is never installed
	spill(card + "apps/kreidebahn/update.txt", "4000000000\n");
	CHECK(update::run(h, card) == update::CURRENT && slurp(dol) == "old game");

	Player p(3);
	for (int s = update::OFF; s <= update::FAILED; s++) update::state = s, p.see("40_update");
	update::state = update::READY;
	p.see("40_update");
	p.click("SO GEHT'S");
	p.see("41_update_help");
	update::state = update::OFF;
}

static void testWinter()
{
	CHECK(!isFestive(2026, 11, 30) && isFestive(2026, 12, 1) && isFestive(2026, 12, 31) && isFestive(2027, 1, 6) && !isFestive(2027, 1, 7));
	CHECK(!isFestive(2000, 1, 1) && !isFestive(2027, 7, 1)); // clock never set, summer
	festive = true;
	Player p(3);
	p.wait(3);
	p.see("30_winter_title");
	p.click("RENNEN FAHREN");
	p.see("31_winter_select");
	p.point({180, 150});
	p.press(BTN_A);
	p.press(BTN_2);
	p.click("COMPUTER: 0");
	p.click("COMPUTER: 1");
	p.see("32_winter_join");
	p.press(BTN_PLUS);
	for (int i = 0; i < 50 * 9; i++) p.frame(.02f, i % 10 == 0);
	p.see("33_winter_race");
	festive = false;
}

int main(int argc, char **argv)
{
	const int rounds = argc > 1 ? atoi(argv[1]) : 100;
	setvbuf(stdout, NULL, _IONBF, 0);
	if (system("rm -rf out/sd && mkdir -p out/sd"))
		return 1;
	storage::init("out/sd/tracks");
	CHECK(storage::available());
	testTracks();
	testEasy();
	testScribbles(rounds);
	testPlay();
	testUpdate();
	testWinter();
	testMonkeys(rounds / 8 + 1);
	testFiles();
	for (int i = 0; i < SND_COUNT; i++) CHECK(makeSound((Sound)i).size() > 500);
	for (Loop l : {LOOP_MUSIC, LOOP_CHALK, LOOP_RACE, LOOP_ENGINE0})
	{
		auto s = makeLoop(l);
		char n[32];
		snprintf(n, sizeof n, "out/loop%d.raw", l);
		FILE *f = fopen(n, "wb");
		fwrite(s.data(), 2, s.size(), f);
		fclose(f);
	}
	printf("most vertices: %d when a screen opens, %d while it moves\n%s\n", maxVertices, maxAnimated, failed ? "FAILED" : "ALL GOOD");
	return failed != 0;
}
