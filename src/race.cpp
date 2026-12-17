#include "race.h"
#include "winter.h"
#include <algorithm>

constexpr float CAR_R = 10.5f, CAR_SCALE = 1.2f;

void Race::start(Track &t, int l, uint32_t seed)
{
	track = &t;
	laps = l;
	rng = Rng(seed);
	countdown = 3.6f;
	time = sinceFinish = 0;
	finished = 0;
	newRecord = false;
	skids.clear();
	puffs.clear();
	itemIndex.clear();
	for (auto &i : t.items)
	{
		int k = 0;
		t.distance(i.p, &k);
		itemIndex.push_back(k);
	}
	int humans = 0, active = 0, slot = 0;
	for (auto &c : cars)
		active += c.active, humans += c.active && c.human;
	showGhost = active == 1 && humans == 1;
	for (int k = 0; k < 4; k++)
	{
		Car &c = cars[k];
		if (!c.active)
			continue;
		Car n;
		n.active = true; n.human = c.human; n.pad = c.pad; n.color = c.color; n.mode = c.mode;
		n.index = t.size() - 4 - slot / 2 * 4;
		n.total = n.index - t.size();
		Vec d = t.dir(n.index);
		n.p = t.at(n.index) + d.left() * (slot % 2 ? -12.f : 12.f) - d * (slot % 2 ? 8.f : 0.f);
		n.a = atan2f(d.y, d.x);
		n.skill = rng.range(.76f, .92f);
		n.lane = n.laneTarget = slot % 2 ? -10 : 10;
		c = n;
		slot++;
	}
}

// Computer cars look ahead on the centre line and brake for what is coming
Control Race::drive(Car &c, float dt)
{
	const Track &t = *track;
	Control out;
	float speed = c.v.len();
	c.laneTimer -= dt;
	if (c.laneTimer < 0)
	{
		c.laneTimer = rng.range(.8f, 2.5f);
		c.laneTarget = rng.range(-13, 13);
	}
	c.lane += (c.laneTarget - c.lane) * dt * 1.5f;
	float lane = c.lane;
	int ahead = 3 + (int)(speed * .17f / SPACING);
	for (size_t n = 0; n < t.items.size(); n++) // around ink and sponge, over the turbo
	{
		const Item &i = t.items[n];
		Vec d = i.p - c.p;
		if (d.len() > 90 || dot(d, fromAngle(c.a)) < 0)
			continue;
		int k = itemIndex[n];
		float side = dot(i.p - t.at(k), t.dir(k).left());
		lane = i.type == ITEM_TURBO ? side : side > 0 ? side - 25 : side + 25;
		lane = clampf(lane, -18, 18);
	}
	Vec target = t.at(c.index + ahead) + t.dir(c.index + ahead).left() * lane;
	for (int k = 0; k < 4; k++) // do not just push a slower car
		if (cars[k].active && &cars[k] != &c)
		{
			Vec d = cars[k].p - c.p;
			if (d.len() < 34 && dot(d, fromAngle(c.a)) > 8)
				target += fromAngle(c.a).left() * (cross(fromAngle(c.a), d) > 0 ? 12.f : -12.f);
		}
	Vec d = target - c.p;
	float err = wrapAngle(atan2f(d.y, d.x) - c.a);
	out.steer = clampf(err * 2.6f, -1, 1);
	float limit = 1000;
	for (int k = 2; k < 18; k++)
	{
		float r = 1 / std::max(fabsf(t.curvature(c.index + k)), .002f);
		limit = std::min(limit, sqrtf(r * 620) + k * SPACING * .75f);
	}
	limit *= c.skill;
	// a little fairness: wait for the humans far behind, hurry when far behind
	int best = -100000;
	for (auto &o : cars)
		if (o.active && o.human && !o.done)
			best = std::max(best, o.total);
	if (best > -100000)
		limit *= clampf(1 + (best - c.total) * .004f, .70f, 1.10f);
	out.gas = speed < limit;
	out.brake = speed > limit + 28;
	return out;
}

bool Race::onRoad(const Car &c) const
{
	for (int k = -4; k <= 6; k++)
		if ((track->at(c.index + k) - c.p).len() < HALF)
			return true;
	return track->distance(c.p) < HALF + 3; // perhaps on another part of the track
}

void Race::move(Car &c, const Control &in, float dt)
{
	const Track &t = *track;
	bool road = onRoad(c);
	c.turbo -= dt; c.slip -= dt; c.blink -= dt; c.rumble -= dt;
	Vec f = fromAngle(c.a), l = f.left();
	float vf = dot(c.v, f), vl = dot(c.v, l);
	float top = c.mode == STEER_EASY && c.human ? 172 : 205;
	if (!road) top = 88;
	if (c.turbo > 0) top += road ? 110 : 40;
	if (in.brake)
		vf -= (vf > 0 ? 420 : 160) * dt, vf = std::max(vf, -60.f);
	else if (in.gas)
		vf += (top - vf) * (vf < top ? (c.turbo > 0 ? 4.5f : 1.75f) : 2.6f) * dt;
	else
		vf -= vf * (road ? 1.1f : 2.5f) * dt;
	c.steer += (clampf(in.steer, -1, 1) - c.steer) * std::min(1.f, dt * 11);
	float turn = c.steer * 3.9f * clampf(fabsf(vf) / 80, 0, 1) * (1 - .30f * clampf(fabsf(vf) / 205, 0, 1.4f)) * (vf < 0 ? -1 : 1);
	if (c.slip > 0)
		turn += c.spin;
	c.a = wrapAngle(c.a + turn * dt);
	vl *= expf(-(c.slip > 0 ? .8f : road ? 7.5f : 4.5f) * dt);
	// the body turns first, the speed follows
	c.v = f * vf + l * vl;
	c.p += c.v * dt;

	float slide = fabsf(dot(c.v, fromAngle(c.a).left()));
	if (slide > 34 && skids.size() < 170)
		for (int s = -1; s <= 1; s += 2)
		{
			Vec q = c.p - f * 8 + l * (5.5f * s);
			skids.push_back({q - c.v * dt, q, 0});
		}
	if (!road && vf > 50 && rng.f() < dt * 22)
		puffs.push_back({c.p - f * 10, Vec(rng.range(-14, 14), rng.range(-14, 14)), 0, DIM});

	for (int k = 0; k < 4; k++) // edge of the board
	{
		Vec n[4] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
		float d[4] = {c.p.x - 16, W - 16 - c.p.x, c.p.y - 40, H - 14 - c.p.y};
		if (d[k] < 0)
		{
			c.p += n[k] * -d[k];
			float q = dot(c.v, n[k]);
			if (q < 0) c.v -= n[k] * (q * 1.4f);
		}
	}
	for (auto &i : t.items)
	{
		Vec d = c.p - i.p;
		float n = d.len();
		if (i.type == ITEM_TURBO && n < 19 && c.turbo < .5f)
		{
			c.turbo = .75f;
			c.rumble = .2f;
			if (c.human) audio::play(SND_TURBO);
		}
		else if (i.type == ITEM_INK && n < 17 && c.slip < -.9f && c.v.len() > 60)
		{
			c.slip = .6f;
			c.spin = rng.f() < .5f ? -3.2f : 3.2f;
			c.rumble = .3f;
			if (c.human) audio::play(SND_SLIP);
		}
		else if (i.type == ITEM_SPONGE && n < 12 + CAR_R)
		{
			Vec u = d.unit();
			c.p = i.p + u * (12 + CAR_R);
			float q = dot(c.v, u);
			if (q < 0)
			{
				c.v -= u * (q * 1.45f);
				if (q < -50)
				{
					c.rumble = .2f;
					if (c.human) audio::play(SND_BUMP, .8f);
				}
			}
		}
	}
}

void Race::respawn(Car &c)
{
	Vec d = track->dir(c.index);
	c.p = track->at(c.index);
	c.a = atan2f(d.y, d.x);
	c.v = d * 40;
	c.lost = 0;
	c.blink = 1.2f;
	c.slip = c.turbo = 0;
}

void Race::progress(Car &c, float dt)
{
	const Track &t = *track;
	int n = t.size(), best = 0;
	float bd = 1e9f;
	for (int k = -8; k <= 10; k++) // only close by on the line, so crossings and short cuts do not count
	{
		float d = (t.at(c.index + k) - c.p).len() + abs(k) * .01f;
		if (d < bd) { bd = d; best = k; }
	}
	c.index = ((c.index + best) % n + n) % n;
	c.total += best;
	bool stuck = !c.human && c.v.len() < 14;
	c.lost = bd > 72 || stuck ? c.lost + dt : 0;
	if (c.lost > 1.5f)
		respawn(c);

	c.lapTime += dt;
	if (c.human && c.trace.size() < 2900 && c.lapTime >= c.trace.size() * GHOST_STEP)
		c.trace.push_back({c.p.x, c.p.y, c.a});
	if (c.total >= (c.lap + 1) * n)
	{
		c.lap++;
		if (c.bestLap == 0 || c.lapTime < c.bestLap)
			c.bestLap = c.lapTime;
		if (c.human && (track->best == 0 || c.lapTime < track->best))
		{
			track->best = c.lapTime;
			track->bestColor = c.color;
			track->ghost = c.trace;
			newRecord = true;
		}
		c.lapTime = 0;
		c.trace.clear();
		if (c.lap >= laps)
		{
			c.done = true;
			c.finish = time;
			c.place = ++finished;
			if (c.human) audio::play(SND_WIN, 1, c.place == 1 ? 1 : .8f);
		}
		else if (c.human)
			audio::play(SND_LAP);
	}
}

void Race::step(float dt, const Control *humans)
{
	for (auto &s : skids) s.age += dt;
	for (auto &p : puffs) { p.age += dt; p.p += p.v * dt; }
	skids.erase(std::remove_if(skids.begin(), skids.end(), [](const Skid &s) { return s.age > 2.5f; }), skids.end());
	puffs.erase(std::remove_if(puffs.begin(), puffs.end(), [](const Puff &p) { return p.age > .7f; }), puffs.end());
	if (countdown > 0)
	{
		float before = countdown;
		countdown -= dt;
		for (int k = 1; k <= 3; k++)
			if (before >= k && countdown < k)
				audio::play(SND_BEEP);
		if (countdown <= 0)
			audio::play(SND_GO);
		return;
	}
	time += dt;
	if (finished)
		sinceFinish += dt;
	for (int k = 0; k < 4; k++)
	{
		Car &c = cars[k];
		if (!c.active)
			continue;
		Control in;
		if (c.done)
		{
			in = drive(c, dt); // rolls on by itself
			in.gas = in.gas && c.v.len() < 90;
		}
		else if (c.human)
		{
			in = humans[k];
			if (c.mode == STEER_EASY)
			{
				// small children: the car finds its way, they can always steer against it
				Control help = drive(c, dt);
				in.gas = !in.brake && (help.gas || in.gas);
				if (fabsf(in.steer) < .1f)
					in.steer = help.steer;
				else
					in.steer = in.steer * .7f + help.steer * .3f;
			}
		}
		else
			in = drive(c, dt);
		move(c, in, dt);
	}
	for (int a = 0; a < 4; a++)
		for (int b = a + 1; b < 4; b++)
		{
			Car &p = cars[a], &q = cars[b];
			if (!p.active || !q.active || p.blink > 0 || q.blink > 0)
				continue;
			Vec d = q.p - p.p;
			float n = d.len();
			if (n >= 2 * CAR_R)
				continue;
			Vec u = n > .01f ? d * (1 / n) : Vec(1, 0);
			float push = (2 * CAR_R - n) / 2, rel = dot(p.v - q.v, u);
			p.p -= u * push;
			q.p += u * push;
			if (rel > 0)
			{
				p.v -= u * (rel * .8f);
				q.v += u * (rel * .8f);
				if (rel > 55 && (p.human || q.human))
				{
					audio::play(SND_BUMP, clampf(rel / 180, .3f, 1));
					p.rumble = q.rumble = .15f;
				}
			}
		}
	for (auto &c : cars)
		if (c.active)
		{
			if (!c.done)
				progress(c, dt);
			else
			{
				int k;
				if (track->distance(c.p, &k) < HALF)
					c.index = k;
			}
		}
}

bool Race::over() const
{
	int humans = 0, left = 0, all = 0;
	for (auto &c : cars)
		if (c.active)
		{
			all += !c.done;
			humans += c.human;
			left += c.human && !c.done;
		}
	// wait for every human, but nobody has to wait forever
	if (humans ? left == 0 : all == 0)
		return sinceFinish > 2.2f;
	return sinceFinish > 45;
}

int Race::order(int *out) const
{
	int n = 0;
	for (int k = 0; k < 4; k++)
		if (cars[k].active)
			out[n++] = k;
	std::stable_sort(out, out + n, [&](int a, int b) {
		const Car &p = cars[a], &q = cars[b];
		if (p.done != q.done) return p.done;
		if (p.done) return p.place < q.place;
		return p.total > q.total;
	});
	return n;
}

void drawCar(Vec p, float a, int color, float steer, float scale, bool ghost)
{
	Xf xf;
	xf.p = p; xf.a = a; xf.s = scale;
	Color c = CAR_COLORS[color];
	if (ghost)
	{
		stroke(box(-12, -7, 24, 14, 4), Pen(fade(CHALK, .45f), 2.2f, 4, .4f), xf);
		return;
	}
	for (int k = 0; k < 4; k++) // wheels
	{
		Xf w = xf;
		w.p = xf(Vec(k < 2 ? 7.5f : -7.5f, k % 2 ? 7.6f : -7.6f));
		w.a = a + (k < 2 ? steer * .5f : 0);
		stroke({{-2.6f, 0}, {2.6f, 0}}, Pen(CHALK, 3.6f * scale, 1, 0), w);
	}
	Line body = path("M-12,-5Q-12,-7 -9,-7L4,-6Q13,-5 13,0Q13,5 4,6L-9,7Q-12,7 -12,5Z")[0];
	fillConvex(body, {(uint8_t)(c.r / 3), (uint8_t)(c.g / 3), (uint8_t)(c.b / 3), 255}, xf);
	stroke(body, Pen(c, 2.8f * sqrtf(scale), 6, .3f), xf);
	disc(xf(Vec(-1.5f, 0)), 3.9f * scale, CHALK); // helmet
	if (festive) drawHat(xf);
}

void Race::draw() const
{
	for (auto &s : skids)
		stroke({s.a, s.b}, Pen(fade(CHALK, .30f * (1 - s.age / 2.5f)), 2.6f, 1, 0));
	const Car *alone = &cars[0]; // the ghost races against the only car, whichever seat it has
	for (auto &c : cars)
		if (c.active) alone = &c;
	if (showGhost && countdown <= 0 && !alone->done && track->ghost.size() > 1 && !newRecord)
	{
		float q = alone->lapTime / GHOST_STEP;
		size_t i = (size_t)q;
		if (i + 1 < track->ghost.size())
		{
			const Ghost &g = track->ghost[i], &h = track->ghost[i + 1];
			float k = q - i;
			drawCar(Vec(g.x + (h.x - g.x) * k, g.y + (h.y - g.y) * k), g.a + wrapAngle(h.a - g.a) * k, 0, 0, CAR_SCALE, true);
		}
	}
	for (auto &p : puffs)
		stroke(circle(p.p, 3 + p.age * 9), Pen(fade(p.c, 1 - p.age / .7f), 2, 3, .5f));
	for (int k = 3; k >= 0; k--)
	{
		const Car &c = cars[k];
		if (!c.active || (c.blink > 0 && (int)(c.blink * 10) % 2))
			continue;
		if (c.turbo > 0)
			for (int j = -1; j <= 1; j++)
			{
				Vec f = fromAngle(c.a), q = c.p - f * 18 + f.left() * (j * 5.f);
				stroke({q, q - f * (8 + 6 * fabsf(sinf(time * 40 + j * 2)))}, Pen(CAR_COLORS[0], 2.6f, j + 3, .3f));
			}
		drawCar(c.p, c.a, c.color, c.steer, CAR_SCALE);
	}
}
