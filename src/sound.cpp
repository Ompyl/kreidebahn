// All sounds are calculated, there are no audio files.
#include "sound.h"

typedef std::vector<float> Buf;
static std::vector<int16_t> finish(const Buf &b, float level)
{
	float m = .001f;
	for (float v : b) m = fmaxf(m, fabsf(v));
	std::vector<int16_t> o;
	for (float v : b) o.push_back((int16_t)(v / m * level * 32000));
	return o;
}
static float note(int semitones) { return 261.63f * powf(2, semitones / 12.0f); } // from middle C

static void tone(Buf &b, float at, float freq, float len, float vol, float glide = 0)
{
	size_t s = at * RATE, n = len * RATE;
	if (b.size() < s + n) b.resize(s + n);
	float ph = 0;
	for (size_t i = 0; i < n; i++)
	{
		float t = i / (float)RATE, e = fminf(1, t * 200) * powf(1 - t / len, 1.8f);
		ph += TAU * freq * (1 + glide * t / len) / RATE;
		b[s + i] += vol * e * (sinf(ph) + .35f * sinf(2 * ph) + .12f * sinf(3 * ph));
	}
}

// Karplus-Strong string, sounds like a small guitar
static void pluck(Buf &b, float at, float freq, float len, float vol, Rng &r, bool wrap)
{
	size_t n = len * RATE, s = at * RATE, p = (size_t)(RATE / freq);
	if (p < 2) return;
	// the string has a whole number of samples, the rest of the tuning is done by playing it faster
	const float speed = freq * (p + .5f) / RATE;
	float pos = 0, now = 0, after = 0;
	size_t made = 0;
	Buf d(p);
	float last = 0;
	for (float &v : d) { last = last * .45f + r.range(-1, 1) * .55f; v = last; }
	if (!wrap && b.size() < s + n) b.resize(s + n);
	for (size_t i = 0; i < n; i++)
	{
		for (pos += speed; made < pos + 1; made++)
		{
			size_t k = made % p;
			now = after;
			after = d[k];
			d[k] = .4975f * (after + d[(k + 1) % p]);
		}
		float f = pos + 1 - (made - 1), v = now + (after - now) * f;
		float e = i + 400 > n ? (n - i) / 400.0f : 1;
		b[(s + i) % b.size()] += v * vol * e;
	}
}

static void noise(Buf &b, float at, float len, float vol, float low, Rng &r)
{
	size_t s = at * RATE, n = len * RATE;
	if (b.size() < s + n) b.resize(s + n);
	float y = 0;
	for (size_t i = 0; i < n; i++)
	{
		y += (r.range(-1, 1) - y) * low;
		b[s + i] += y * vol * powf(1 - i / (float)n, 2);
	}
}

std::vector<int16_t> makeSound(Sound s)
{
	Buf b;
	Rng r(77 + s);
	switch (s)
	{
	case SND_CLICK: tone(b, 0, note(16), .07f, 1); noise(b, 0, .03f, .6f, .5f, r); return finish(b, .4f);
	case SND_BACK: tone(b, 0, note(9), .09f, 1, -.2f); return finish(b, .4f);
	case SND_BEEP: tone(b, 0, note(9), .22f, 1); return finish(b, .6f);
	case SND_GO: tone(b, 0, note(21), .5f, 1); tone(b, 0, note(16), .5f, .6f); return finish(b, .7f);
	case SND_LAP: tone(b, 0, note(16), .12f, 1); tone(b, .09f, note(21), .25f, 1); return finish(b, .55f);
	case SND_BUMP: noise(b, 0, .16f, 2, .12f, r); tone(b, 0, 95, .14f, .8f, -.4f); return finish(b, .7f);
	case SND_TURBO: tone(b, 0, 220, .38f, .6f, 2.2f); noise(b, 0, .4f, 1.2f, .35f, r); return finish(b, .55f);
	case SND_SLIP: tone(b, 0, 700, .4f, 1, -.65f); return finish(b, .45f);
	case SND_PLACE: noise(b, 0, .05f, 1, .6f, r); tone(b, 0, note(12), .08f, .8f, .3f); return finish(b, .45f);
	default:
	{
		const int n[] = {0, 4, 7, 12, 7, 12, 16};
		for (int i = 0; i < 7; i++) pluck(b, i * .12f, note(n[i] + 12), i == 6 ? 1.1f : .5f, 1, r, false);
		return finish(b, .8f);
	}
	}
}

static std::vector<int16_t> finishMusic(Buf &b)
{
	float peak = .001f;
	for (float v : b) peak = fmaxf(peak, fabsf(v));
	for (float &v : b) v = tanhf(v / peak * 2.6f); // tames the attacks, so the rest can be louder
	return finish(b, .6f);
}

// For the race: an electronic night drive in D minor. These instruments run over the end into the beginning
static void bell(Buf &b, float at, float freq, float len, float vol)
{
	size_t s = at * RATE, n = len * RATE;
	float ph = 0;
	for (size_t i = 0; i < n; i++)
	{
		float t = i / (float)RATE, e = fminf(1, t * 250) * fminf(1, (n - i) / 300.f) * expf(-t * 4);
		ph += freq / RATE;
		ph -= (int)ph;
		b[(s + i) % b.size()] += vol * e * (sinf(TAU * ph) + .45f * sinf(TAU * 2 * ph) * expf(-t * 5) + .3f * sinf(TAU * 4 * ph) * expf(-t * 12));
	}
}

static void bass(Buf &b, float at, float freq, float len, float vol)
{
	static Buf saw; // one period of a soft sawtooth
	if (saw.empty())
		for (int i = 0; i <= 1024; i++)
		{
			float v = 0;
			for (int h = 1; h <= 12; h++) v += sinf(TAU * h * i / 1024) / h;
			saw.push_back(v);
		}
	size_t s = at * RATE, n = len * RATE;
	float ph = 0, y = 0;
	for (size_t i = 0; i < n; i++)
	{
		float t = i / (float)RATE, e = fminf(1, t * 250) * fminf(1, (n - i) / 300.f) * expf(-t * 3);
		ph += freq / RATE;
		ph -= (int)ph;
		y += (saw[(int)(ph * 1024)] - y) * (.06f + .3f * expf(-t * 14)); // gets duller, like a filter closing
		b[(s + i) % b.size()] += y * e * vol;
	}
}

static void kick(Buf &b, float at, float vol)
{
	size_t s = at * RATE, n = .14f * RATE;
	float ph = 0;
	for (size_t i = 0; i < n; i++)
	{
		float t = i / (float)n;
		ph += TAU * (48 + 110 * expf(-t * 7)) / RATE;
		b[(s + i) % b.size()] += sinf(ph) * vol * (1 - t) * fminf(1, i / 40.f);
	}
}

static void drum(Buf &b, float at, float len, float vol, float low, bool bright, Rng &r) // snare or, if bright, hi-hat
{
	size_t s = at * RATE, n = len * RATE;
	float y = 0;
	for (size_t i = 0; i < n; i++)
	{
		float x = r.range(-1, 1);
		y += (x - y) * low;
		b[(s + i) % b.size()] += (bright ? x - y : y) * vol * powf(1 - i / (float)n, 2);
	}
}

static std::vector<int16_t> makeRaceMusic()
{
	Rng r(5);
	const int bars = 16;
	const float half = 30 / 128.0f; // an eighth
	const int chords[8][3] = {{2, 5, 9}, {2, 5, 9}, {-2, 2, 5}, {-2, 2, 5}, {5, 9, 12}, {5, 9, 12}, {0, 4, 7}, {-3, 1, 4}};
	const int tune[bars][8] = { // eighths, -1: the note before rings on
		{26, -1, -1, 21, -1, -1, 24, -1}, {21, -1, -1, -1, -1, -1, -1, -1}, {26, -1, -1, 22, -1, -1, 29, -1}, {26, -1, -1, -1, -1, -1, 24, 26},
		{29, -1, -1, 24, -1, -1, 21, -1}, {24, -1, -1, -1, -1, -1, 21, 24}, {28, -1, -1, 24, -1, -1, 19, -1}, {21, -1, -1, 25, -1, -1, 28, -1},
		{33, -1, 29, -1, 26, -1, 29, -1}, {33, -1, -1, 31, 29, -1, 26, -1}, {34, -1, 29, -1, 26, -1, 29, -1}, {34, -1, -1, 33, 29, -1, 26, -1},
		{33, -1, 29, -1, 24, -1, 29, -1}, {33, -1, -1, 31, 29, -1, 24, -1}, {31, -1, 28, -1, 24, -1, 28, -1}, {25, -1, 28, -1, 31, -1, 33, -1}};
	Buf b((size_t)(bars * 8 * half * RATE));
	for (int bar = 0; bar < bars; bar++)
	{
		const int *c = chords[bar % 8];
		for (int s = 0; s < 16; s++)
		{
			float at = (bar * 16 + s) * half / 2;
			if (s % 4 == 0) kick(b, at, .8f);
			bass(b, at, note(c[0] - 24 + (s % 4 == 3 ? 12 : 0)), half * (s % 4 ? .5f : .45f), s % 4 ? .42f : .3f);
			if (s % 8 == 4) drum(b, at, .16f, .8f, .55f, false, r);
			if (s % 4 == 2) drum(b, at, .06f, .4f, .4f, true, r);
			if (s % 3 == 0) bell(b, at, note(c[s / 3 % 3] + 12), .3f, .2f);
		}
		for (int e = 0; e < 8; e++)
			if (tune[bar][e] >= 0) bell(b, (bar * 8 + e) * half, note(tune[bar][e]), .9f, .7f);
	}
	return finishMusic(b);
}

std::vector<int16_t> makeLoop(Loop l)
{
	Rng r(5);
	if (l == LOOP_RACE)
		return makeRaceMusic();
	if (l == LOOP_CHALK)
	{
		// chalk on a board: filtered noise with a fine stutter, faded into itself
		Buf b(RATE), o(RATE * 3 / 4);
		float lo = 0, hi = 0;
		for (size_t i = 0; i < b.size(); i++)
		{
			lo += (r.range(-1, 1) - lo) * .5f;
			hi += (lo - hi) * .12f;
			b[i] = (lo - hi) * (.55f + .45f * sinf(i * .021f) * sinf(i * .0047f));
		}
		size_t f = b.size() - o.size();
		for (size_t i = 0; i < o.size(); i++)
			o[i] = i < f ? b[i] * (i / (float)f) + b[o.size() + i] * (1 - i / (float)f) : b[i];
		return finish(o, .5f);
	}
	if (l >= LOOP_ENGINE0)
	{
		// whole number of periods, so it repeats without a click
		const int p = 300, n = 20;
		Buf b(p * n);
		for (int i = 0; i < p * n; i++)
		{
			float t = i / (float)p * TAU;
			b[i] = sinf(t) + .6f * sinf(2 * t + .4f) + .4f * sinf(3 * t) + .25f * sinf(5 * t + 1) + .25f * sinf(t * .5f) * sinf(4 * t);
		}
		return finish(b, .5f);
	}
	// Music: 16 bars of C F G Am in a light swing
	const float beat = 60 / 116.0f;
	const int chords[16][3] = {{0, 4, 7}, {0, 4, 7}, {5, 9, 12}, {5, 9, 12}, {7, 11, 14}, {7, 11, 14}, {0, 4, 7}, {0, 4, 7},
							   {9, 12, 16}, {9, 12, 16}, {5, 9, 12}, {5, 9, 12}, {0, 4, 7}, {7, 11, 14}, {0, 4, 7}, {7, 11, 14}};
	// eighths, -1 is a rest
	const int tune[16][8] = {{12, -1, 16, -1, 19, -1, 16, 12}, {14, 16, -1, 12, -1, -1, -1, -1}, {17, -1, 21, -1, 17, -1, 14, -1}, {12, -1, 9, -1, 12, -1, -1, -1},
							 {14, -1, 19, -1, 17, 16, 14, -1}, {11, -1, 14, -1, 7, -1, -1, -1}, {12, -1, 16, -1, 19, 21, 19, 16}, {12, -1, -1, -1, 12, -1, -1, -1},
							 {21, -1, 19, 16, -1, 12, 9, -1}, {12, -1, 16, -1, 14, -1, 12, -1}, {17, -1, 16, 14, -1, 12, 9, -1}, {12, -1, 14, -1, 17, -1, -1, -1},
							 {19, -1, 16, -1, 12, -1, 16, 19}, {17, -1, 14, -1, 11, -1, 14, 17}, {16, -1, 12, -1, 14, 16, 12, -1}, {14, -1, 11, -1, 7, -1, -1, -1}};
	Buf b((size_t)(16 * 4 * beat * RATE));
	for (int bar = 0; bar < 16; bar++)
		for (int e = 0; e < 8; e++)
		{
			float at = (bar * 4 + e / 2 + (e % 2 ? .58f : 0)) * beat;
			if (e % 4 == 0) pluck(b, at, note(chords[bar][e ? 2 : 0] - 24), beat * 1.6f, .9f, r, true);
			if (e % 4 >= 2) pluck(b, at, note(chords[bar][e % 3]), beat * .5f, .28f, r, true);
			if (tune[bar][e] >= 0) pluck(b, at, note(tune[bar][e]), beat * 1.1f, .62f, r, true);
		}
	return finishMusic(b);
}
