// Tracks as small text files. Always written to a new file first, so switching off the Wii cannot
// damage a saved track.
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <algorithm>
#include "track.h"

namespace storage
{
static std::string base;
static bool ok = false;

void init(const std::string &folder)
{
	base = folder;
	ok = false;
	if (base.empty())
		return;
	mkdir(base.c_str(), 0777);
	DIR *d = opendir(base.c_str());
	ok = d != nullptr;
	if (d)
		closedir(d);
}
bool available() { return ok; }

static bool read(const std::string &file, Track &t)
{
	FILE *f = fopen((base + "/" + file).c_str(), "r");
	if (!f)
		return false;
	char line[256];
	bool good = fgets(line, sizeof(line), f) && !strncmp(line, "KREIDEBAHN1", 11), end = false;
	while (good && !end && fgets(line, sizeof(line), f))
	{
		line[strcspn(line, "\r\n")] = 0;
		Vec p;
		float a = 0;
		int k = 0;
		if (line[0] == 'n' && line[1] == ' ')
			t.name = std::string(line + 2).substr(0, 40);
		else if (sscanf(line, "p %f %f", &p.x, &p.y) == 2 && t.pts.size() < 2000)
			t.pts.push_back(p);
		else if (sscanf(line, "i %d %f %f %f", &k, &p.x, &p.y, &a) == 4 && k >= 0 && k < ITEM_TYPES && t.items.size() < MAX_ITEMS)
			t.items.push_back({(ItemType)k, p, a});
		else if (sscanf(line, "b %f %d", &a, &k) == 2)
			t.best = a, t.bestColor = k & 3;
		else if (sscanf(line, "g %f %f %f", &p.x, &p.y, &a) == 3 && t.ghost.size() < 3000)
			t.ghost.push_back({p.x, p.y, a});
		else if (!strcmp(line, "end"))
			end = true;
	}
	fclose(f);
	for (Vec p : t.pts)
		good = good && p.x >= 0 && p.x <= W && p.y >= 0 && p.y <= H;
	t.file = file;
	return good && end;
}

static bool write(const std::string &file, const Track &t)
{
	if (!ok)
		return false;
	const std::string path = base + "/" + file, tmp = base + "/save.tmp";
	FILE *f = fopen(tmp.c_str(), "w");
	if (!f)
		return false;
	fprintf(f, "KREIDEBAHN1\nn %s\n", t.name.c_str());
	for (Vec p : t.pts)
		fprintf(f, "p %.1f %.1f\n", p.x, p.y);
	for (auto &i : t.items)
		fprintf(f, "i %d %.1f %.1f %.3f\n", i.type, i.p.x, i.p.y, i.a);
	if (t.best > 0)
		fprintf(f, "b %.3f %d\n", t.best, t.bestColor);
	for (auto &g : t.ghost)
		fprintf(f, "g %.1f %.1f %.2f\n", g.x, g.y, g.a);
	fprintf(f, "end\n");
	bool good = !ferror(f);
	good = fclose(f) == 0 && good;
	if (!good)
	{
		::remove(tmp.c_str());
		return false;
	}
	::remove(path.c_str());
	return rename(tmp.c_str(), path.c_str()) == 0;
}

std::vector<Track> load()
{
	std::vector<Track> out;
	std::vector<std::string> names;
	DIR *d = ok ? opendir(base.c_str()) : nullptr;
	if (!d)
		return out;
	while (dirent *e = readdir(d))
	{
		std::string n = e->d_name;
		if (n.size() == 12 && n.substr(0, 5) == "track" && n.substr(8) == ".txt")
			names.push_back(n);
	}
	closedir(d);
	std::sort(names.begin(), names.end());
	for (auto &n : names)
	{
		Track t;
		if (read(n, t) && t.size() >= 55)
			out.push_back(t);
	}
	return out;
}

static std::string bestFile(const Track &t) { return "best_" + t.name + ".txt"; }

bool save(Track &t)
{
	if (!ok)
		return false;
	if (t.file == "builtin")
		return write(bestFile(t), t);
	if (t.file.empty())
	{
		char name[16];
		for (int i = 1; i < 1000; i++)
		{
			snprintf(name, sizeof(name), "track%03d.txt", i);
			struct stat st;
			if (stat((base + "/" + name).c_str(), &st) != 0)
			{
				if (!write(name, t))
					return false;
				t.file = name;
				return true;
			}
		}
		return false;
	}
	return write(t.file, t);
}

bool remove(const Track &t) { return ok && t.file != "builtin" && !t.file.empty() && ::remove((base + "/" + t.file).c_str()) == 0; }

void loadBest(Track &t)
{
	Track b;
	// only if the track itself is still the same
	if (ok && read(bestFile(t), b) && b.size() == t.size() && (b.at(0) - t.at(0)).len() < 1 && (b.at(40) - t.at(40)).len() < 1)
		t.best = b.best, t.bestColor = b.bestColor, t.ghost = b.ghost;
}
}
