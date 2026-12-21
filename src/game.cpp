#include "game.h"
#include "winter.h"
#include "update.h"
#include <stdio.h>
#include <algorithm>

enum Id
{
	ID_RACE = 1, ID_PAINT, ID_HELP, ID_BACK, ID_PREV, ID_NEXT, ID_TURBO, ID_INK, ID_SPONGE, ID_UNDO, ID_NAME, ID_READY,
	ID_LAPS, ID_COMPUTERS, ID_START, ID_AGAIN, ID_OTHER, ID_RESUME, ID_YES, ID_NO, ID_DELETE, ID_INFO, ID_TRACK = 100
};
constexpr int PER_PAGE = 6;

std::string timeText(float s)
{
	char b[40];
	if (s <= 0) return "-";
	int h = (int)(s * 100 + .5f);
	if (h >= 6000) snprintf(b, sizeof(b), "%d:%02d,%02d", h / 6000, h / 100 % 60, h % 100);
	else snprintf(b, sizeof(b), "%d,%02d", h / 100, h % 100);
	return b;
}

void Game::init(uint32_t seed)
{
	rng = Rng(seed);
	tracks = builtinTracks();
	for (auto &t : tracks)
	{
		t.file = "builtin";
		storage::loadBest(t);
	}
	for (auto &t : storage::load())
		tracks.push_back(t);
	go(TITLE);
}

void Game::say(const std::string &s, float seconds) { message = s; messageTime = seconds; }

std::string Game::randomName()
{
	static const char *a[] = {"WILDE", "FLOTTE", "KRUMME", "SCHNELLE", "VERRÜCKTE", "LANGE", "MÜDE", "FRECHE", "RUNDE", "GEHEIME", "LUSTIGE", "KLEINE", "LECKERE"};
	static const char *b[] = {"NUDEL", "SCHNECKE", "WURST", "BANANE", "SCHLEIFE", "GURKE", "KATZE", "SOCKE", "WOLKE", "RAKETE", "KURVE", "TOMATE"};
	for (int tries = 0;; tries++)
	{
		std::string n = std::string(a[rng.below(sizeof(a) / sizeof(*a))]) + " " + b[rng.below(sizeof(b) / sizeof(*b))];
		bool used = false;
		for (auto &t : tracks) used = used || t.name == n;
		if (!used || tries > 60) return n;
	}
}

void Game::go(Screen s)
{
	screen = s;
	shown = 0;
	askQuit = paused = askDelete = missing = info = needRelease = false;
	painting = false;
	focus = -1;
	if (s != PAINT)
		audio::loop(LOOP_CHALK, 0);
	if (s != RACE)
		for (int k = 0; k < 4; k++)
			audio::loop((Loop)(LOOP_ENGINE0 + k), 0);
	audio::loop(LOOP_RACE, 0);
	audio::loop(LOOP_MUSIC, s == RACE ? 0 : s == PAINT || s == DECORATE ? .22f : .4f);
	if (s == PAINT) drawing.clear();
	if (s == SELECT) page = std::min(page, ((int)tracks.size() - 1) / PER_PAGE);
	layout();
	dirty = true;
}

void Game::layout()
{
	buttons.clear();
	auto add = [&](float x, float y, float w, float h, const std::string &l, int id) { buttons.push_back({x, y, w, h, l, id}); };
	if (askQuit || askDelete)
	{
		add(267, 262, 140, 52, "JA", ID_YES);
		add(447, 262, 140, 52, "NEIN", ID_NO);
		return;
	}
	if (info)
	{
		add(327, 352, 200, 46, "ALLES KLAR", ID_BACK);
		return;
	}
	if (paused)
	{
		add(297, 176, 260, 50, "WEITER", ID_RESUME);
		add(297, 240, 260, 50, "NEU STARTEN", ID_AGAIN);
		add(297, 304, 260, 50, "AUFHÖREN", ID_OTHER);
		return;
	}
	char b[40];
	switch (screen)
	{
	case TITLE:
		add(277, 208, 300, 56, "RENNEN FAHREN", ID_RACE);
		add(277, 276, 300, 56, "STRECKE MALEN", ID_PAINT);
		add(277, 344, 300, 56, "SO GEHT'S", ID_HELP);
		break;
	case HELP:
		add(327, 404, 200, 46, "ALLES KLAR", ID_BACK);
		break;
	case SELECT:
		for (int i = 0; i < PER_PAGE && page * PER_PAGE + i < (int)tracks.size(); i++)
			add(82 + i % 3 * 236, 82 + i / 3 * 160, 218, 146, "", ID_TRACK + page * PER_PAGE + i);
		add(82, 408, 150, 44, "ZURÜCK", ID_BACK);
		add(302, 408, 250, 44, "NEUE MALEN", ID_PAINT);
		if (page > 0) add(34, 196, 40, 80, "<", ID_PREV);
		if ((page + 1) * PER_PAGE < (int)tracks.size()) add(780, 196, 40, 80, ">", ID_NEXT);
		break;
	case DECORATE:
		add(36, 8, 118, 34, "TURBO", ID_TURBO);
		add(162, 8, 118, 34, "TINTE", ID_INK);
		add(288, 8, 144, 34, "SCHWAMM", ID_SPONGE);
		add(462, 8, 196, 34, "ANDERER NAME", ID_NAME);
		add(670, 8, 148, 34, "FERTIG!", ID_READY);
		add(768, 50, 50, 34, "ZURÜCK", ID_UNDO); // drawn as an arrow
		break;
	case JOIN:
		add(52, 404, 130, 48, "ZURÜCK", ID_BACK);
		snprintf(b, sizeof(b), "RUNDEN: %d", laps);
		add(196, 404, 160, 48, b, ID_LAPS);
		snprintf(b, sizeof(b), "COMPUTER: %d", computers);
		add(370, 404, 190, 48, b, ID_COMPUTERS);
		add(660, 404, 142, 48, "LOS! (+)", ID_START);
		if (tracks[current].file != "builtin")
			add(574, 404, 72, 48, "WEG", ID_DELETE);
		break;
	case RESULT:
		add(232, 398, 180, 50, "NOCHMAL", ID_AGAIN);
		add(442, 398, 180, 50, "ANDERE", ID_OTHER);
		break;
	case PAINT:
		add(774, 404, 36, 36, "i", ID_INFO);
		break;
	case RACE:
		break;
	}
}

Vec Game::cursor() const { return usedPointer && pad[master].pointing ? pad[master].pointer : padCursor; }

void Game::menuInput(Pad *pads)
{
	const Pad &p = pad[master];
	if (p.pointing)
	{
		Vec d = p.pointer - padCursor;
		if (usedPointer || d.len() > 25) // the pointer takes over again when it is moved
		{
			usedPointer = true;
			padCursor = p.pointer;
			int f = -1;
			for (size_t i = 0; i < buttons.size(); i++)
			{
				auto &b = buttons[i];
				if (p.pointer.x >= b.x - 4 && p.pointer.x <= b.x + b.w + 4 && p.pointer.y >= b.y - 4 && p.pointer.y <= b.y + b.h + 4)
					f = (int)i;
			}
			if (f != focus && f >= 0)
				pads[master].rumble = .04f;
			focus = f;
		}
	}
	Vec dir;
	if (p.pressed & BTN_UP) dir = {0, -1};
	if (p.pressed & BTN_DOWN) dir = {0, 1};
	if (p.pressed & BTN_LEFT) dir = {-1, 0};
	if (p.pressed & BTN_RIGHT) dir = {1, 0};
	if ((dir.x || dir.y) && !buttons.empty())
	{
		usedPointer = false;
		if (p.pointing) padCursor = p.pointer;
		if (focus < 0)
			focus = 0;
		else
		{
			auto mid = [&](int i) { return Vec(buttons[i].x + buttons[i].w / 2, buttons[i].y + buttons[i].h / 2); };
			auto next = [&](Vec dir) {
				int best = -1;
				float bd = 1e9f;
				for (int i = 0; i < (int)buttons.size(); i++)
				{
					Vec d = mid(i) - mid(focus);
					float along = dot(d, dir), side = fabsf(cross(d, dir));
					if (i != focus && along > 8 && (screen != DECORATE || !dir.x || side < 20) && along + side * 2.2f < bd)
						bd = along + side * 2.2f, best = i;
				}
				return best;
			};
			int best = next(dir);
			// around a race the remote is mostly held sideways, there "right" on its pad is up
			if (best < 0 && (paused || screen == JOIN || screen == RESULT))
				best = next({dir.y, -dir.x});
			if (best >= 0) focus = best;
		}
	}
	int ok = screen == JOIN && !askDelete ? BTN_A : BTN_A | BTN_2; // 2 takes a seat on the join screen
	if ((p.pressed & ok) && focus >= 0 && focus < (int)buttons.size())
		activate(buttons[focus].id);
}

void Game::back()
{
	audio::play(SND_BACK);
	if (askQuit || askDelete)
	{
		askQuit = askDelete = false;
		focus = -1;
		layout();
		return;
	}
	if (info)
	{
		info = false;
		needRelease = true; // or the button that closed it would draw at once
		focus = -1;
		layout();
		return;
	}
	switch (screen)
	{
	case TITLE: askQuit = true; layout(); focus = 1; break;
	case HELP: case SELECT: go(TITLE); break;
	case PAINT: go(TITLE); break;
	case DECORATE: go(PAINT); break;
	case JOIN: case RESULT: go(SELECT); break;
	case RACE: break;
	}
}

// Written after the race and not during it, as this takes a moment
void Game::saveRecord()
{
	if (race.newRecord && !storage::save(tracks[current]) && storage::available())
		say("BESTZEIT KONNTE NICHT GESPEICHERT WERDEN");
	race.newRecord = false;
}

void Game::activate(int id)
{
	audio::play(SND_CLICK);
	if (id >= ID_TRACK)
	{
		current = id - ID_TRACK;
		go(JOIN);
		return;
	}
	switch (id)
	{
	case ID_RACE: go(SELECT); break;
	case ID_PAINT: go(PAINT); break;
	case ID_HELP: go(HELP); break;
	case ID_BACK: back(); break;
	case ID_PREV: page--; go(SELECT); break;
	case ID_NEXT: page++; go(SELECT); break;
	case ID_TURBO: tool = ITEM_TURBO; break;
	case ID_INK: tool = ITEM_INK; break;
	case ID_SPONGE: tool = ITEM_SPONGE; break;
	case ID_UNDO:
		if (!draft.items.empty()) { draft.items.pop_back(); dirty = true; }
		break;
	case ID_NAME: draft.name = randomName(); dirty = true; break;
	case ID_READY:
		if (!storage::save(draft))
			say("OHNE SD-KARTE BLEIBT DIE STRECKE NUR BIS ZUM AUSSCHALTEN", 5);
		tracks.push_back(draft);
		current = (int)tracks.size() - 1;
		page = current / PER_PAGE;
		go(JOIN);
		break;
	case ID_LAPS: laps = laps == 3 ? 5 : laps == 5 ? 10 : 3; layout(); break;
	case ID_COMPUTERS:
		if (!maxComputers()) say("ALLE AUTOS SIND SCHON BESETZT");
		computers = (computers + 1) % (maxComputers() + 1);
		layout();
		break;
	case ID_START: startRace(); break;
	case ID_AGAIN: if (screen == RACE) saveRecord(); startRace(); break;
	case ID_OTHER: if (screen == RACE) saveRecord(); go(SELECT); break;
	case ID_RESUME: paused = missing = false; layout(); break;
	case ID_DELETE: askDelete = true; layout(); focus = 1; break;
	case ID_INFO:
		info = true;
		audio::loop(LOOP_CHALK, chalkVolume = 0);
		layout();
		focus = 0;
		break;
	case ID_NO: back(); break;
	case ID_YES:
		if (askQuit) quit = true;
		else if (askDelete)
		{
			storage::remove(tracks[current]);
			tracks.erase(tracks.begin() + current);
			current = 0;
			go(SELECT);
		}
		break;
	}
}

int Game::humans() const
{
	int n = 0;
	for (auto &s : seats) n += s.human;
	return n;
}

int Game::maxComputers() const { return std::min(3, 4 - humans()); }

void Game::startRace()
{
	if (!humans() && !computers)
	{
		say("DRÜCKE ZUERST 2 ZUM MITFAHREN!");
		return;
	}
	int free = computers;
	for (int k = 0; k < 4; k++)
	{
		Car c;
		c.color = k;
		c.human = seats[k].human;
		c.pad = seats[k].pad;
		c.mode = seats[k].mode;
		c.active = c.human || free-- > 0;
		race.cars[k] = c;
	}
	race.start(tracks[current], laps, rng.next());
	rest = 0;
	go(RACE);
}

void Game::finishPainting()
{
	Track t;
	StrokeResult r = t.fromStroke(drawing);
	painting = false;
	if (r == STROKE_OK)
	{
		audio::play(SND_LAP);
		draft = t;
		draft.name = randomName();
		go(DECORATE);
		return;
	}
	audio::play(SND_BACK);
	say(r == STROKE_SHORT ? "ZU KURZ! MAL EINE GRÖSSERE RUNDE" : r == STROKE_OPEN ? "MAL WEITER BIS ZURÜCK ZUM START" : "ZU ENG! MAL GRÖSSERE KURVEN", 4);
	drawing.clear();
	shown = 0;
}

void Game::updatePaint(float dt)
{
	const Pad &p = pad[master];
	const int arrows = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT;
	if (p.held & arrows)
	{
		if (usedPointer) padCursor = cursor();
		usedPointer = false;
		Vec d((p.held & BTN_RIGHT ? 1.f : 0) - (p.held & BTN_LEFT ? 1.f : 0), (p.held & BTN_DOWN ? 1.f : 0) - (p.held & BTN_UP ? 1.f : 0));
		padCursor += d * (200 * dt);
	}
	else if (p.pointing && (!painting || usedPointer))
	{
		usedPointer = true;
		padCursor = p.pointer;
	}
	padCursor.x = clampf(padCursor.x, EDGE_X + 6, W - EDGE_X - 6);
	padCursor.y = clampf(padCursor.y, EDGE_TOP + 6, H - EDGE_BOTTOM - 6);
	Vec c = padCursor; // stays where it was while the pointer is off the screen
	float speed = 0;
	bool hold = p.held & (BTN_A | BTN_B);
	if (!hold) needRelease = false;
	if (needRelease) hold = false;
	const MenuButton &i = buttons[0];
	focus = !painting && c.x > i.x - 6 && c.x < i.x + i.w + 6 && c.y > i.y - 6 && c.y < i.y + i.h + 6 ? 0 : -1;
	if (focus == 0)
	{
		if (p.pressed & (BTN_A | BTN_B)) { activate(ID_INFO); return; }
		hold = false;
	}
	if (!painting && hold && shown > .25f && ((p.pressed & (BTN_A | BTN_B)) || drawing.empty()))
	{
		painting = true;
		drawing.clear();
		messageTime = 0;
	}
	if (painting)
	{
		// the line follows the hand a little behind, that takes out the shaking
		Vec last = drawing.empty() ? c : drawing.back(), next = last + (c - last) * std::min(1.f, dt * 14);
		if (drawing.empty() || (next - last).len() > 3)
		{
			speed = dt > 0 ? (next - last).len() / dt : 0;
			if (drawing.size() < 1500) drawing.push_back(next);
		}
		float len = 0;
		for (size_t i = 1; i < drawing.size(); i++) len += (drawing[i] - drawing[i - 1]).len();
		bool home = len > 480 && (drawing.back() - drawing.front()).len() < 24;
		if (home || !hold)
			finishPainting();
	}
	chalkVolume += (clampf(speed / 400, 0, .55f) - chalkVolume) * std::min(1.f, dt * 12);
	if (screen == PAINT)
		audio::loop(LOOP_CHALK, chalkVolume > .03f ? chalkVolume : 0, 1 + chalkVolume * .3f);
}

void Game::updateDecorate()
{
	const Pad &p = pad[master];
	if (p.pressed & (BTN_PLUS | BTN_MINUS))
	{
		tool = (ItemType)((tool + (p.pressed & BTN_PLUS ? 1 : ITEM_TYPES - 1)) % ITEM_TYPES);
		audio::play(SND_CLICK);
	}
	Vec c = cursor();
	if (!usedPointer || !p.pointing || c.y < EDGE_TOP || focus >= 0)
		return;
	if (p.pressed & BTN_A)
	{
		if (draft.itemFits(tool, c))
		{
			draft.addItem(tool, c);
			audio::play(SND_PLACE);
			dirty = true;
		}
		else
		{
			audio::play(SND_BACK);
			say((int)draft.items.size() >= MAX_ITEMS ? "MEHR PASST NICHT DRAUF" : "HIER GEHT DAS NICHT", 1.5f);
		}
	}
	if (p.pressed & BTN_B)
		for (size_t i = 0; i < draft.items.size(); i++)
			if ((draft.items[i].p - c).len() < 24)
			{
				draft.items.erase(draft.items.begin() + i);
				audio::play(SND_BACK);
				dirty = true;
				break;
			}
}

void Game::updateJoin(Pad *pads)
{
	for (int k = 0; k < 4; k++)
	{
		Seat *mine = nullptr, *empty = nullptr;
		for (auto &s : seats)
		{
			if (s.human && s.pad == k) mine = &s;
			if (!s.human && !empty) empty = &s;
		}
		if (mine && !pad[k].connected) { *mine = Seat(); continue; }
		if ((pad[k].pressed & BTN_2) && mine)
		{
			// on to the next car that nobody has
			int from = mine - seats, to = from;
			do to = (to + 1) % 4; while (to != from && seats[to].human);
			if (to != from)
			{
				std::swap(seats[from], seats[to]);
				pads[k].rumble = .08f;
				audio::play(SND_PLACE, 1, 1 + to * .12f);
			}
		}
		else if ((pad[k].pressed & BTN_2) && empty)
		{
			empty->human = true;
			empty->pad = k;
			empty->mode = STEER_PAD;
			pads[k].rumble = .15f;
			audio::play(SND_PLACE, 1, 1 + (empty - seats) * .12f);
		}
		else if ((pad[k].pressed & BTN_1) && mine)
		{
			mine->mode = (Steering)((mine->mode + 1) % STEER_MODES);
			audio::play(SND_CLICK);
		}
		else if ((pad[k].pressed & BTN_MINUS) && mine)
		{
			*mine = Seat();
			audio::play(SND_BACK);
		}
		if (pad[k].pressed & BTN_PLUS)
		{
			startRace();
			return;
		}
	}
	// somebody took the car of a computer
	if (computers > maxComputers())
	{
		computers = maxComputers();
		layout();
	}
}

void Game::updateRace(float dt, Pad *pads)
{
	Control in[4];
	for (int k = 0; k < 4; k++)
	{
		Car &c = race.cars[k];
		if (!c.active || !c.human || c.pad < 0)
			continue;
		const Pad &p = pad[c.pad];
		if (!p.connected && !c.done)
		{
			paused = missing = true;
			layout();
			return;
		}
		// The remote is held sideways, so "up" on its pad is on the left
		float s = (p.held & BTN_DOWN ? 1.f : 0) - (p.held & BTN_UP ? 1.f : 0);
		if (c.mode == STEER_TILT && s == 0) s = p.tilt;
		if (p.nunchuk)
		{
			if (fabsf(p.stick) > .15f) s = p.stick;
			in[k].gas = p.held & BTN_A;
			in[k].brake = p.held & BTN_B;
		}
		in[k].steer = s;
		in[k].gas = in[k].gas || (p.held & BTN_2);
		in[k].brake = in[k].brake || (p.held & BTN_1);
	}
	race.step(dt, in);
	for (int k = 0; k < 4; k++)
	{
		Car &c = race.cars[k];
		if (c.active && c.human && c.pad >= 0 && c.rumble > 0) pads[c.pad].rumble = c.rumble;
	}
	if (race.over())
	{
		bool record = race.newRecord;
		saveRecord();
		race.newRecord = record; // still shown on the next screen
		go(RESULT);
	}
}

// Hidden: hold B, 1, - and down for a second
void Game::updateDebug(float dt)
{
	const int combo = BTN_B | BTN_1 | BTN_MINUS | BTN_DOWN;
	bool held = false;
	for (auto &p : pad)
		held = held || (p.held & combo) == combo;
	float before = comboHeld;
	comboHeld = held ? comboHeld + std::min(dt, .1f) : 0;
	if (before < 1 && comboHeld >= 1)
	{
		debug = !debug;
		debugAge = 1; // fill it at once
		debugFrames = 0;
		slowest = 0;
		audio::play(SND_LAP);
	}
	if (!debug)
		return;
	debugAge += dt;
	debugFrames++;
	slowest = std::max(slowest, dt);
	if (debugAge < .5f)
		return;
	char b[200];
	static const char *names[] = {"TITEL", "HILFE", "AUSWAHL", "MALEN", "DEKO", "MITSPIELER", "RENNEN", "ERGEBNIS"};
	debugLines.clear();
	snprintf(b, sizeof(b), "VERSION " VERSION "   %s   BILDER/S %d   LÄNGSTES %d MS", names[screen], (int)(debugFrames / debugAge + .5f), (int)(slowest * 1000 + .5f));
	debugLines.push_back(b);
	debugLines.push_back(machine::info());
	snprintf(b, sizeof(b), "%s   STRECKEN %d", *update::text() ? update::text() : "INTERNET: AUS", (int)tracks.size());
	debugLines.push_back(b);
	for (int k = 0; k < 4; k++)
		debugLines.push_back(pad[k].connected ? machine::pad(k) : "");
	debugAge = slowest = 0;
	debugFrames = 0;
}

void Game::drawDebug()
{
	const float size = 14, high = 23, x = 36;
	int lines = 3;
	for (auto &p : pad)
		lines += p.connected ? 2 : 1;
	float y = 58;
	fillRect(x - 14, y - 11, W - 2 * x + 28, lines * high + 12, {0, 0, 0, 235});
	auto line = [&](const std::string &s, Color c) {
		float w = textWidth(s.c_str(), size);
		plainText(s.c_str(), x, y, w > W - 2 * x ? size * (W - 2 * x) / w : size, c);
		y += high;
	};
	for (int i = 0; i < 3 && i < (int)debugLines.size(); i++)
		line(debugLines[i], CHALK);
	static const char *names[] = {"A", "B", "1", "2", "+", "-", "HOME", "HOCH", "RUNTER", "LINKS", "RECHTS"}; // in the order of Button
	for (int k = 0; k < 4; k++)
	{
		const Pad &p = pad[k];
		char b[120];
		if (!p.connected)
		{
			snprintf(b, sizeof(b), "%d: NICHT VERBUNDEN", k + 1);
			line(b, {0xB0, 0xB0, 0xAC, 255});
			continue;
		}
		snprintf(b, sizeof(b), "%d%s: KIPPEN %.2f   ZEIGER ", k + 1, k == master ? " (MENÜ)" : "", p.tilt);
		std::string s = b;
		snprintf(b, sizeof(b), "%d/%d", (int)p.pointer.x, (int)p.pointer.y);
		s += p.pointing ? b : "-";
		snprintf(b, sizeof(b), "   STICK %.2f", p.stick);
		if (p.nunchuk) s += b;
		s += "   TASTEN";
		for (int i = 0; i < 11; i++)
			if (p.held >> i & 1) s += std::string(" ") + names[i];
		line(s, CAR_COLORS[1]);
		line(3 + k < (int)debugLines.size() ? debugLines[3 + k] : "", CHALK);
	}
}

void Game::update(float dt, Pad *pads)
{
	for (int k = 0; k < 4; k++)
		pad[k] = pads[k];
	updateDebug(dt);
	dt = clampf(dt, 0, .1f);
	clock += dt;
	shown += dt;
	messageTime -= dt;
	if (!painting && (screen != RACE || paused))
	{
		// whoever presses something controls the menu, except while everybody is choosing a car
		for (int k = 0; k < 4 && screen != JOIN; k++)
			if (pad[k].pressed && k != master)
			{
				master = k;
				break;
			}
		if (!pad[master].connected)
			for (int k = 0; k < 4; k++)
				if (pad[k].connected) { master = k; break; }
	}

	if (screen == RACE)
	{
		if (!paused)
		{
			for (int k = 0; k < 4; k++)
				if (pad[k].pressed & (BTN_HOME | BTN_PLUS))
				{
					paused = true;
					master = k;
					usedPointer = true;
					focus = -1;
					layout();
					audio::play(SND_BACK);
					break;
				}
			// fixed steps, so the cars drive the same on 50 and 60 Hz
			rest += dt;
			const float step = 1 / 120.f;
			while (rest >= step && screen == RACE && !paused)
			{
				rest -= step;
				updateRace(step, pads);
			}
		}
		else if (pad[master].pressed & BTN_HOME)
			activate(ID_RESUME);
		else
			menuInput(pads);
		if (screen == RACE) // from the start signal on, quiet during a pause
		{
			// a little faster as soon as the first car is in its last lap
			bool last = false;
			for (auto &c : race.cars)
				last = last || (c.active && c.lap >= race.laps - 1);
			musicSpeed = race.countdown > 0 ? 1 : musicSpeed + ((last ? 1.1f : 1) - musicSpeed) * std::min(1.f, dt * 3);
			audio::loop(LOOP_RACE, race.countdown > 0 ? 0 : paused ? .07f : .22f, musicSpeed);
		}
		if (screen == RACE)
			for (int k = 0; k < 4; k++)
			{
				Car &c = race.cars[k];
				float v = c.v.len();
				audio::loop((Loop)(LOOP_ENGINE0 + k), c.active && !paused ? (c.human ? .10f : .04f) + v / 205 * (c.human ? .07f : .03f) : 0, .75f + v / 170 + k * .06f);
			}
		return;
	}
	if (screen == TITLE && update::state == update::READY && !updateShown)
	{
		updateShown = true;
		say("UPDATE GELADEN! ES GILT AB DEM NÄCHSTEN START", 6);
	}
	if (pad[master].pressed & BTN_HOME) { back(); return; }
	if (askQuit || askDelete || info)
	{
		if (pad[master].pressed & BTN_B) back();
		else menuInput(pads);
		return;
	}
	if ((pad[master].pressed & BTN_B) && (screen == HELP || screen == SELECT || screen == JOIN)) { back(); return; }
	Screen before = screen;
	if (screen == PAINT) updatePaint(dt);
	else if (screen == JOIN) updateJoin(pads);
	if (screen != before || screen == PAINT) return;
	menuInput(pads);
	if (screen == DECORATE) updateDecorate();
}

static void remoteIcon(float x, float y, float s, float a, Color c)
{
	Xf xf; xf.p = {x, y}; xf.s = s; xf.a = a;
	strokes(path("M-40,-10L38,-11Q42,-11 42,-6L42,7Q42,11 37,11L-39,11Q-43,11 -43,7L-43,-6Q-43,-10 -38,-10M-34,-2L-30,-2L-30,-6L-26,-6L-26,-2L-22,-2L-22,2L-26,2L-26,6L-30,6L-30,2L-34,2Z"), Pen(c, 2.8f, 3, .4f), xf);
	stroke(circle({-10, 0}, 4.5f), Pen(c, 2.6f, 2, .2f), xf);
	stroke(circle({20, 0}, 3.6f), Pen(c, 2.6f, 2, .2f), xf);
	stroke(circle({31, 0}, 3.6f), Pen(c, 2.6f, 2, .2f), xf);
}

static uint32_t doodleSeed(const Track &t) { return (uint32_t)(t.pts[0].x * 13 + t.size()); }

void Game::drawStatic()
{
	fillRect(-OVER_X, -OVER_Y, W + 2 * OVER_X, H + 2 * OVER_Y, BOARD);
	Rng r(3);
	// as far from the board in every channel, or rounding on the Wii tints the many thin layers
	const Color dust = {BOARD.r + 208, BOARD.g + 208, BOARD.b + 208, 255};
	for (int i = 0; i < 16; i++) // wiped chalk
	{
		Vec p(r.range(0, W), r.range(0, H)), d = fromAngle(r.range(-.5f, .5f)) * r.range(90, 220);
		stroke({p - d, p + d * .2f, p + d}, Pen(fade(dust, .008f), r.range(60, 130), i, 3));
	}
	switch (screen)
	{
	case TITLE:
	{
		text("KREIDEBAHN", W / 2, 70, 64, CHALK, 1, 8);
		text("VERSION " VERSION, W - 44, 466, 11, fade(DIM, .8f), 2);
		stroke({{182, 162}, {420, 155}, {672, 160}}, Pen(CAR_COLORS[0], 5, 4, 1.6f));
		stroke(circle({130, 300}, 72, 52), Pen(DIM, 3, 7, 1.5f));
		stroke(circle({130, 300}, 42, 24), Pen(DIM, 3, 8, 1.5f));
		stroke({{130, 324}, {130, 352}}, Pen(DIM, 3, 8, .5f));
		if (festive)
		{
			drawFir({725, 372}, 2);
			drawGround();
			break;
		}
		Xf x; x.p = {725, 305}; x.s = 2.4f;
		strokes(path("M0,18L0,0M0,0Q-12,-2 -7,-9Q-8,-20 0,-13Q8,-20 7,-9Q12,-2 0,0M0,12Q8,10 10,4"), Pen(DIM, 1.4f, 8, .4f), x);
		break;
	}
	case HELP:
		text("SO GEHT'S", W / 2, 36, 30, CHALK, 1);
		text("MALEN", 60, 92, 21, CAR_COLORS[0]);
		text("ZEIG AUF DEN FERNSEHER, HALTE A GEDRÜCKT UND MAL EINE RUNDE.", 60, 126, 14);
		text("KOMM WIEDER ZUM START ZURÜCK, DANN WIRD EINE RENNSTRECKE DARAUS.", 60, 152, 14);
		text("FAHREN", 60, 198, 21, CAR_COLORS[1]);
		remoteIcon(690, 245, 1.9f, 0, CHALK);
		text("HALTE DIE FERNBEDIENUNG QUER.", 60, 232, 14);
		text("2: GAS     1: BREMSE     STEUERKREUZ: LENKEN", 60, 258, 14);
		text("MIT 1 WÄHLST DU VOR DEM RENNEN: KREUZ, KIPPEN ODER LEICHT.", 60, 300, 14);
		drawItem({ITEM_TURBO, {80, 356}, 0});
		text("SCHNELLER", 108, 349, 14);
		drawItem({ITEM_INK, {300, 356}, 0});
		text("RUTSCHIG", 332, 349, 14);
		drawItem({ITEM_SPONGE, {510, 356}, 0});
		text("IM WEG", 540, 349, 14);
		break;
	case SELECT:
		text("WELCHE STRECKE?", W / 2, 34, 28, CHALK, 1);
		for (auto &b : buttons)
			if (b.id >= ID_TRACK)
			{
				const Track &t = tracks[b.id - ID_TRACK];
				stroke(box(b.x, b.y, b.w, b.h, 10), Pen(DIM, 2.6f, b.id, .8f));
				t.drawSmall(b.x + 24, b.y + 15, b.w - 48, b.h - 70, CHALK);
				float size = std::min(14.f, 14.f * (b.w - 24) / textWidth(t.name.c_str(), 14));
				text(t.name.c_str(), b.x + b.w / 2, b.y + b.h - 43, size, CHALK, 1);
				if (t.best > 0)
					text(timeText(t.best).c_str(), b.x + b.w / 2, b.y + b.h - 21, 12, CAR_COLORS[t.bestColor], 1);
				else
					text("NOCH KEINE ZEIT", b.x + b.w / 2, b.y + b.h - 20, 10.5f, DIM, 1);
			}
		break;
	case PAINT:
		stroke(box(EDGE_X, EDGE_TOP, W - 2 * EDGE_X, H - EDGE_TOP - EDGE_BOTTOM, 16), Pen(fade(DIM, .6f), 2.4f, 4, 1.2f));
		text("HALTE A UND MAL EINE RUNDE", W / 2, 22, 18, CHALK, 1);
		break;
	case DECORATE:
		draft.draw(doodleSeed(draft));
		text(draft.name.c_str(), W / 2, H - 22, 13, CHALK, 1);
		break;
	case JOIN:
	{
		const Track &t = tracks[current];
		text(t.name.c_str(), W / 2, 34, 28, CHALK, 1);
		t.drawSmall(590, 92, 200, 120, CHALK);
		text("BESTE RUNDE", 690, 234, 12, DIM, 1);
		text(timeText(t.best).c_str(), 690, 256, 20, t.best > 0 ? CAR_COLORS[t.bestColor] : DIM, 1);
		text("2: MITFAHREN", 690, 292, 14, CHALK, 1);
		text("NOCHMAL 2: ANDERES AUTO", 690, 316, 12, DIM, 1);
		text("1: LENKUNG ÄNDERN", 690, 337, 12, DIM, 1);
		text("-: DOCH NICHT", 690, 358, 12, DIM, 1);
		break;
	}
	case RACE:
		tracks[current].draw(doodleSeed(tracks[current]));
		break;
	case RESULT:
		text("ZIEL!", W / 2, 34, 40, CHALK, 1);
		break;
	}
}

// Explains the button under the pointer
void Game::drawTip()
{
	if (screen != DECORATE || focus < 0 || focus >= (int)buttons.size())
		return;
	const MenuButton &b = buttons[focus];
	const char *tip = "", *more = nullptr;
	switch (b.id)
	{
	case ID_TURBO: tip = "WER DRÜBERFÄHRT, WIRD KURZ SCHNELLER."; break;
	case ID_INK: tip = "WER DRÜBERFÄHRT, RUTSCHT AUS."; break;
	case ID_SPONGE: tip = "STEHT IM WEG. WER DAGEGENFÄHRT, PRALLT AB."; break;
	case ID_UNDO: tip = "NIMMT DAS LETZTE DING WIEDER WEG."; break;
	case ID_NAME: tip = "GIBT DER STRECKE EINEN ANDEREN NAMEN."; break;
	case ID_READY: tip = "SPEICHERT DIE STRECKE. DANN KÖNNT IHR FAHREN."; break;
	}
	if (b.id >= ID_TURBO && b.id <= ID_SPONGE)
		more = "A: AUF DIE STRASSE SETZEN     B: WIEDER WEGNEHMEN";
	float w = std::max(textWidth(tip, 14), more ? textWidth(more, 12) : 0) + 36, h = more ? 62 : 38;
	float x = b.id == ID_UNDO ? b.x - 12 - w : clampf(b.x + b.w / 2 - w / 2, 36, W - 36 - w);
	Line l = box(x, 50, w, h, 10);
	fillConvex(l, {0x1A, 0x1E, 0x20, 255});
	stroke(l, Pen(CAR_COLORS[1], 3, 5, .7f));
	text(tip, x + w / 2, 62, 14, CHALK, 1);
	if (more) text(more, x + w / 2, 89, 12, DIM, 1);
}

void Game::drawInfo()
{
	fillRect(-OVER_X, -OVER_Y, W + 2 * OVER_X, H + 2 * OVER_Y, {0, 0, 0, 150});
	Line l = box(92, 62, 670, 352, 18);
	fillConvex(l, BOARD);
	stroke(l, Pen(CHALK, 4, 6, 1));
	text("SO MALST DU EINE STRECKE", W / 2, 84, 24, CAR_COLORS[0], 1);
	static const char *lines[] = {
		"HALTE A GEDRÜCKT UND MAL EINE RUNDE AUF DIE TAFEL.",
		"KOMM WIEDER ZUM KREIS AM START ZURÜCK, DANN IST SIE FERTIG.",
		"MAL SCHÖN GROSS. GANZ ENGE KURVEN KLAPPEN NICHT.",
		"DIE STRASSE DARF SICH AUCH KREUZEN.",
		"DANACH KANNST DU DAS HIER DRAUFSETZEN:",
	};
	for (int i = 0; i < 5; i++)
		text(lines[i], W / 2, 130 + i * 29, 14, CHALK, 1);
	static const char *names[] = {"TURBO", "TINTE", "SCHWAMM"};
	for (int i = 0; i < ITEM_TYPES; i++)
	{
		drawItem({(ItemType)i, {202.f + i * 180, 298}, 0});
		text(names[i], 232 + i * 180, 291, 14);
	}
	text("HOME: ZURÜCK ZUM MENÜ", W / 2, 328, 11, DIM, 1);
}

void Game::drawButtons()
{
	for (size_t i = 0; i < buttons.size(); i++)
	{
		const MenuButton &b = buttons[i];
		bool hot = (int)i == focus;
		bool on = screen == DECORATE && b.id == ID_TURBO + tool;
		Color c = hot ? CAR_COLORS[0] : CHALK;
		if (b.id >= ID_TRACK)
		{
			if (hot) stroke(box(b.x - 5, b.y - 5, b.w + 10, b.h + 10, 13), Pen(c, 4.6f, b.id, 1));
			continue;
		}
		if (b.id == ID_INFO)
		{
			if (painting) continue;
			Vec m(b.x + b.w / 2, b.y + b.h / 2);
			disc(m, b.w / 2, BOARD);
			stroke(circle(m, b.w / 2), Pen(c, hot ? 4.4f : 2.8f, 3, .6f));
			disc(m + Vec(0, -8), 2.4f, c);
			stroke({m + Vec(0, -2), m + Vec(0, 9)}, Pen(c, 3.6f, 3, .2f));
			continue;
		}
		if (b.id == ID_UNDO)
		{
			if (draft.items.empty() && !hot) c = DIM;
			Line l = box(b.x, b.y, b.w, b.h, 10);
			fillConvex(l, BOARD); // the road may be under it
			stroke(l, Pen(c, hot ? 4.4f : 2.8f, 3, .9f));
			Xf x; x.p = {b.x + b.w / 2, b.y + b.h / 2};
			strokes(path("M-12,-4L4,-4Q13,-4 13,3Q13,10 4,10L-4,10M-5,-11L-12,-4L-5,3"), Pen(c, 3.2f, 4, .4f), x);
			continue;
		}
		if (on) fillConvex(box(b.x, b.y, b.w, b.h, 10), {0x1C, 0x4A, 0x5A, 255});
		stroke(box(b.x, b.y, b.w, b.h, 10), Pen(c, hot ? 4.4f : 2.8f, (int)i + 2, .9f));
		if (b.id >= ID_TURBO && b.id <= ID_SPONGE)
		{
			drawItem({(ItemType)(b.id - ID_TURBO), {b.x + 25, b.y + b.h / 2}, 0}, .72f);
			text(b.label.c_str(), b.x + 46 + (b.w - 58) / 2, b.y + (b.h - 14) / 2, 14, c, 1);
			continue;
		}
		float size = std::min(b.h * .40f, 21.f);
		float w = textWidth(b.label.c_str(), size);
		if (w > b.w - 22) size *= (b.w - 22) / w;
		text(b.label.c_str(), b.x + b.w / 2, b.y + (b.h - size) / 2, size, c, 1);
	}
}

void Game::draw()
{
	if (dirty)
	{
		boil = 0;
		drawStatic();
		flush();
		gfx::saveCanvas();
		dirty = false;
	}
	else
		gfx::drawCanvas();
	boil = clock + .01f;
	if (festive) // less snow where it would be in the way
		screen == PAINT || screen == DECORATE || screen == RACE ? drawSnow(clock, 35, .45f) : drawSnow(clock, 90, .7f);

	char b[80];
	switch (screen)
	{
	case TITLE:
	{
		if (festive) drawLights(clock);
		float q = fmodf(clock * 120, W + 260) - 130; // a car keeps driving past
		int lap = (int)(clock * 120 / (W + 260));
		drawCar({q, 438 + sinf(clock * 9) * .8f}, sinf(clock * 2.2f) * .05f, lap % 4, 0, 1.7f);
		stroke({{q - 34, 444}, {q - 60, 442}}, Pen(fade(DIM, .8f), 2.6f, 4, 1));
		stroke({{q - 36, 432}, {q - 52, 433}}, Pen(fade(DIM, .8f), 2.6f, 6, 1));
		break;
	}
	case HELP:
		text("VERSION " VERSION, 60, 456, 11, DIM);
		text(update::text(), W - 60, 456, 11, DIM, 2);
		break;
	case PAINT:
		if (painting && drawing.size() > 1)
		{
			stroke(drawing, Pen(CHALK, 5, 1, 0));
			stroke(circle(drawing[0], 18 + 2 * sinf(clock * 6)), Pen(CAR_COLORS[0], 3.4f, 3, .5f));
		}
		else if (!painting)
		{
			// shows how it is done
			Line l = circle({W / 2, 254}, 150, 80, -90, 270);
			float k = std::min(fmodf(clock * .35f, 1.35f), 1.f);
			stroke(l, Pen(fade(DIM, .55f), 4, 5, 2.4f), Xf(), k);
			Vec tip = l[(size_t)(k * (l.size() - 1))];
			remoteIcon(tip.x + 44, tip.y + 40, .9f, .75f, fade(DIM, .9f));
		}
		break;
	case DECORATE:
	{
		Vec c = cursor();
		if (usedPointer && pad[master].pointing && c.y > EDGE_TOP && focus < 0)
		{
			int i = 0;
			draft.distance(c, &i);
			Vec d = draft.dir(i);
			if (draft.itemFits(tool, c)) drawItem({tool, c, atan2f(d.y, d.x)});
			else stroke(circle(c, 15), Pen(CAR_COLORS[2], 3, 2, .5f));
		}
		break;
	}
	case JOIN:
	{
		static const char *modes[] = {"STEUERKREUZ", "KIPPEN", "LEICHT"};
		int free = computers;
		for (int k = 0; k < 4; k++)
		{
			float x = 52 + k % 2 * 256, y = 92 + k / 2 * 150;
			bool human = seats[k].human, cpu = !human && free-- > 0;
			stroke(box(x, y, 240, 134, 12), Pen(human ? CAR_COLORS[k] : DIM, human ? 4 : 2.6f, k + 3, .9f));
			if (human || cpu)
			{
				float wob = human ? sinf(clock * 3 + k) * .12f : 0;
				drawCar({x + 60, y + 50}, wob, k, wob * 3, human ? 2.6f : 1.8f);
				text(CAR_NAMES[k], x + 116, y + 26, 18, CAR_COLORS[k]);
				if (human) snprintf(b, sizeof(b), "SPIELER %d", seats[k].pad + 1);
				else snprintf(b, sizeof(b), "COMPUTER");
				text(b, x + 116, y + 58, 13, human ? CHALK : DIM);
				text(human ? modes[seats[k].mode] : "2: MITFAHREN", x + 120, y + 101, human ? 14 : 11, human ? CHALK : DIM, 1);
			}
			else
				text("DRÜCKE 2", x + 120, y + 58, 17, fade(DIM, .6f + .4f * sinf(clock * 4)), 1);
		}
		break;
	}
	case RACE:
	{
		race.draw();
		int ord[4], n = race.order(ord);
		for (int i = 0; i < n; i++)
		{
			const Car &c = race.cars[ord[i]];
			float x = 44 + i * 142;
			snprintf(b, sizeof(b), "%d.", i + 1);
			text(b, x, 22, 16);
			drawCar({x + 42, 30}, 0, c.color, 0, 1.1f);
			snprintf(b, sizeof(b), "%d/%d", std::min(c.lap + 1, race.laps), race.laps);
			text(c.done ? "ZIEL" : b, x + 66, 23, 13, c.done ? CAR_COLORS[c.color] : CHALK);
		}
		const Track &t = tracks[current];
		if (race.showGhost)
		{
			snprintf(b, sizeof(b), "RUNDE %s", race.countdown > 0 ? "0,00" : timeText(std::max(.01f, race.cars[ord[0]].lapTime)).c_str());
			text(b, 330, 23, 14);
		}
		snprintf(b, sizeof(b), "BESTE %s", timeText(t.best).c_str());
		text(b, W - 44, 24, 12, t.best > 0 ? CAR_COLORS[t.bestColor] : DIM, 2);
		if (race.countdown > 0 && race.countdown < 3)
		{
			float k = ceilf(race.countdown), f = race.countdown - k + 1;
			snprintf(b, sizeof(b), "%d", (int)k);
			text(b, W / 2, 190 - f * 10, 80 + 24 * f, fade(CHALK, f * 1.6f), 1, 10);
		}
		else if (race.countdown <= 0 && race.time < .9f)
			text("LOS!", W / 2, 190, 84, fade(CAR_COLORS[3], 1.8f - race.time * 2), 1, 10);
		break;
	}
	case RESULT:
	{
		int ord[4], n = race.order(ord);
		for (int i = 0; i < n; i++)
		{
			const Car &c = race.cars[ord[i]];
			float y = 104 + i * 66, in = clampf(shown * 3 - i * .6f, 0, 1), x = 150 - (1 - in) * (1 - in) * 700;
			snprintf(b, sizeof(b), "%d.", i + 1);
			text(b, x, y + 8, i ? 26 : 34);
			drawCar({x + 100, y + 22}, i ? 0 : sinf(clock * 5) * .15f, c.color, 0, i ? 1.9f : 2.5f);
			text(CAR_NAMES[c.color], x + 160, y + 12, 22, CAR_COLORS[c.color]);
			if (!c.human) text("COMPUTER", x + 262, y + 18, 12, DIM);
			text(c.done ? timeText(c.finish).c_str() : "-", x + 440, y + 12, 20, CHALK, 2);
			if (c.bestLap > 0)
			{
				snprintf(b, sizeof(b), "RUNDE %s", timeText(c.bestLap).c_str());
				text(b, x + 466, y + 18, 12, DIM);
			}
		}
		if (race.newRecord)
		{
			snprintf(b, sizeof(b), "NEUE BESTZEIT: %s", timeText(tracks[current].best).c_str());
			text(b, W / 2, 368, 17, CAR_COLORS[1], 1);
		}
		break;
	}
	default:
		break;
	}

	if (askQuit || askDelete || paused)
	{
		fillRect(-OVER_X, -OVER_Y, W + 2 * OVER_X, H + 2 * OVER_Y, {0, 0, 0, 150});
		Line l = box(222, 110, 410, 268, 18);
		fillConvex(l, BOARD);
		stroke(l, Pen(CHALK, 4, 6, 1));
		text(askQuit ? "SPIEL BEENDEN?" : askDelete ? "STRECKE LÖSCHEN?" : missing ? "FERNBEDIENUNG WEG?" : "PAUSE", W / 2, paused ? 134 : 180, 24, CHALK, 1);
	}
	if (info) drawInfo();
	drawButtons();
	drawTip();
	if (messageTime > 0)
	{
		float size = 17, w = textWidth(message.c_str(), size);
		if (w > W - 150) size *= (W - 150) / w, w = W - 150;
		Line l = box(W / 2 - w / 2 - 25, 216, w + 50, 50, 12);
		fillConvex(l, {0x1A, 0x1E, 0x20, 255});
		stroke(l, Pen(CAR_COLORS[1], 3.4f, 5, .8f));
		text(message.c_str(), W / 2, 241 - size / 2, size, CHALK, 1);
	}
	if (debug) drawDebug();
	if (pad[master].connected && (screen != RACE || paused) && (screen == PAINT || (usedPointer && pad[master].pointing)))
	{
		Vec c = cursor(); // a piece of chalk, its tip is the exact spot
		Xf x; x.p = c; x.a = .75f;
		Line l = box(3, -6, 30, 12, 3);
		fillConvex(l, {0x60, 0x60, 0x5C, 255}, x);
		stroke(l, Pen(CHALK, 3, 2, .3f), x);
		disc(c, 3, CAR_COLORS[0]);
	}
	boil = 0;
	flush();
}
