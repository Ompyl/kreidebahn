#pragma once
#include "draw.h"

constexpr float HALF = 27, SPACING = 8; // half road width, distance of the centre points
constexpr float EDGE_X = 30, EDGE_TOP = 48, EDGE_BOTTOM = 26; // keep off the edge of the TV
constexpr int MAX_ITEMS = 8;

enum ItemType { ITEM_TURBO, ITEM_INK, ITEM_SPONGE, ITEM_TYPES };
struct Item { ItemType type; Vec p; float a; };
struct Ghost { float x, y, a; };
constexpr float GHOST_STEP = 0.1f;

enum StrokeResult { STROKE_OK, STROKE_SHORT, STROKE_OPEN, STROKE_TIGHT };

struct Track
{
	Line pts; // closed centre line without repeating the first point
	std::vector<Item> items;
	std::string name, file; // file is empty for built-in tracks
	float best = 0;			// best lap in seconds, 0 is none
	int bestColor = 0;
	std::vector<Ghost> ghost;

	int size() const { return (int)pts.size(); }
	Vec at(int i) const { int n = size(); return pts[((i % n) + n) % n]; }
	Vec dir(int i) const { return (at(i + 2) - at(i - 2)).unit(); }
	float length() const { return size() * SPACING; }
	float distance(Vec p, int *index = nullptr) const; // to the nearest centre point
	float curvature(int i) const;					   // 1 / radius, positive to the right

	StrokeResult fromStroke(const Line &raw);
	bool itemFits(ItemType t, Vec p) const;
	void addItem(ItemType t, Vec p); // snaps the angle to the road
	void draw(uint32_t doodleSeed) const;
	void drawSmall(float x, float y, float w, float h, Color c) const;
};

void drawItem(const Item &i, float size = 1);
std::vector<Track> builtinTracks();

namespace storage
{
	void init(const std::string &folder);
	bool available();
	std::vector<Track> load();
	bool save(Track &t); // picks name and file for a new track
	bool remove(const Track &t);
	// results of built-in tracks are kept in files of their own
	void loadBest(Track &t);
}
