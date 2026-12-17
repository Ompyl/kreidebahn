#include "update.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

Sha256::Sha256()
{
	static const uint32_t start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	memcpy(h, start, sizeof(h));
}

static inline uint32_t ror(uint32_t x, int n) { return x >> n | x << (32 - n); }

static void sha256Block(uint32_t *h, const uint8_t *p)
{
	static const uint32_t K[64] = {
		0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
		0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
		0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
		0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
	uint32_t w[64];
	for (int i = 0; i < 16; i++)
		w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
	for (int i = 16; i < 64; i++)
		w[i] = w[i - 16] + w[i - 7] + (ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3) + (ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10);
	uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
	for (int i = 0; i < 64; i++)
	{
		uint32_t t = k + (ror(e, 6) ^ ror(e, 11) ^ ror(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
		uint32_t u = (ror(a, 2) ^ ror(a, 13) ^ ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
		k = g; g = f; f = e; e = d + t; d = c; c = b; b = a; a = t + u;
	}
	h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += k;
}

void Sha256::add(const void *data, size_t n)
{
	const uint8_t *p = (const uint8_t *)data;
	while (n)
	{
		size_t at = length % 64, part = 64 - at < n ? 64 - at : n;
		memcpy(block + at, p, part);
		length += part; p += part; n -= part;
		if (length % 64 == 0)
			sha256Block(h, block);
	}
}

void Sha256::raw(uint8_t out[32])
{
	uint64_t bits = length * 8;
	uint8_t one = 0x80, zero = 0, size[8];
	add(&one, 1);
	while (length % 64 != 56) add(&zero, 1);
	for (int i = 0; i < 8; i++) size[i] = bits >> (56 - 8 * i);
	add(size, 8);
	for (int i = 0; i < 32; i++) out[i] = h[i / 4] >> (24 - i % 4 * 8);
}

std::string Sha256::hex()
{
	uint8_t d[32];
	char s[65];
	raw(d);
	for (int i = 0; i < 32; i++) snprintf(s + i * 2, 3, "%02x", d[i]);
	return s;
}

namespace update
{
volatile int state = OFF, percent = 0;
static const char *const STATE_FILE = "apps/kreidebahn/update.txt", *const TODO_FILE = "apps/kreidebahn/update.todo";
constexpr uint32_t MAX_LIST = 64 * 1024, MAX_FILE = 64 * 1024 * 1024;

const char *text()
{
	switch (state)
	{
	case CONNECTING: return "INTERNET: VERBINDE";
	case NO_NETWORK: return "INTERNET: KEINE VERBINDUNG";
	case CHECKING: return "INTERNET: SUCHE UPDATES";
	case LOADING: return "INTERNET: LADE UPDATE";
	case CURRENT: return "ALLES AKTUELL";
	case READY: return "UPDATE GELADEN, GILT AB DEM NÄCHSTEN START";
	case FAILED: return "UPDATE HAT NICHT GEKLAPPT";
	default: return "";
	}
}

// Only plain names below apps/, nothing that could lead out of it
bool goodPath(const std::string &p)
{
	if (p.size() < 6 || p.size() > 120 || p.compare(0, 5, "apps/") != 0 || p.back() == '/' || p == STATE_FILE || p == TODO_FILE)
		return false;
	char before = 0;
	for (char c : p)
	{
		bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
		if (!plain && c != '.' && c != '/' && c != ' ')
			return false;
		if ((c == '.' || c == '/' || c == ' ') && (before == '.' || before == '/' || before == ' '))
			return false;
		before = c;
	}
	return before != '.' && before != ' ';
}

static bool isHash(const std::string &s) { return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string::npos; }

// serial 12 / file <size> <sha256> <path> / end
bool parse(const std::string &body, List &out)
{
	out = List();
	bool end = false;
	for (size_t at = 0; at < body.size() && !end;)
	{
		size_t stop = body.find('\n', at);
		if (stop == std::string::npos)
			return false;
		std::string l = body.substr(at, stop - at);
		at = stop + 1;
		unsigned long n = 0;
		char hash[65];
		int used = 0;
		if (l == "end")
			end = true;
		else if (sscanf(l.c_str(), "serial %lu", &n) == 1 && !out.serial)
			out.serial = n;
		else if (sscanf(l.c_str(), "file %lu %64s %n", &n, hash, &used) == 2 && used > 0)
		{
			File f = {l.substr(used), hash, (uint32_t)n};
			if (!goodPath(f.path) || !isHash(f.hash) || n == 0 || n > MAX_FILE || out.files.size() >= 200)
				return false;
			out.files.push_back(f);
		}
		else
			return false;
	}
	return end && out.serial && !out.files.empty();
}

static bool exists(const std::string &p) { struct stat st; return stat(p.c_str(), &st) == 0; }

static std::string readSmall(const std::string &path)
{
	std::string s;
	if (FILE *f = fopen(path.c_str(), "rb"))
	{
		char b[512];
		size_t n;
		while ((n = fread(b, 1, sizeof(b), f)) > 0 && s.size() < MAX_LIST) s.append(b, n);
		fclose(f);
	}
	return s;
}

static bool writeSmall(const std::string &path, const std::string &s)
{
	FILE *f = fopen(path.c_str(), "wb");
	if (!f)
		return false;
	bool good = fwrite(s.data(), 1, s.size(), f) == s.size();
	return fclose(f) == 0 && good;
}

struct Locked
{
	Host &h;
	Locked(Host &host) : h(host) { h.lock(); }
	~Locked() { h.unlock(); }
};

static bool sameFile(Host &host, const std::string &path, const File &want)
{
	FILE *f;
	{
		Locked l(host);
		struct stat st;
		if (stat(path.c_str(), &st) != 0 || (uint32_t)st.st_size != want.size || !(f = fopen(path.c_str(), "rb")))
			return false;
	}
	Sha256 sha;
	std::vector<uint8_t> b(16 * 1024);
	for (size_t n = 1; n > 0;)
	{
		Locked l(host);
		n = fread(b.data(), 1, b.size(), f);
		sha.add(b.data(), n);
	}
	Locked l(host);
	fclose(f);
	return sha.hex() == want.hash;
}

// The names of the new files are all known and complete when this list exists. Going through it twice does no harm.
bool finishInstall(const std::string &root)
{
	bool good = true;
	std::string todo = readSmall(root + TODO_FILE);
	if (todo.size() > 4 && todo.compare(todo.size() - 4, 4, "end\n") == 0)
	{
		size_t at = todo.find('\n') + 1;
		const std::string serial = todo.substr(0, at);
		for (size_t stop; (stop = todo.find('\n', at)) != std::string::npos; at = stop + 1)
		{
			std::string name = todo.substr(at, stop - at), path = root + name;
			if (name == "end" || !goodPath(name) || !exists(path + ".new"))
				continue;
			if (exists(path))
			{
				::remove((path + ".old").c_str());
				rename(path.c_str(), (path + ".old").c_str());
			}
			if (rename((path + ".new").c_str(), path.c_str()) != 0)
			{
				good = false;
				if (!exists(path)) rename((path + ".old").c_str(), path.c_str());
			}
		}
		good = good && writeSmall(root + STATE_FILE, serial);
	}
	if (exists(root + TODO_FILE))
		::remove((root + TODO_FILE).c_str());
	return good;
}

static bool download(Host &host, const std::string &root, const File &f, uint32_t &done, uint32_t all)
{
	const std::string path = root + f.path + ".new";
	FILE *out;
	{
		Locked l(host);
		for (size_t i = root.size(); (i = path.find('/', i)) != std::string::npos; i++)
			mkdir(path.substr(0, i).c_str(), 0777);
		out = fopen(path.c_str(), "wb");
	}
	if (!out)
		return false;
	Sha256 sha;
	uint32_t size = 0;
	bool good = host.get("files/" + f.hash, f.size, [&](const uint8_t *d, size_t n) {
		sha.add(d, n);
		size += n;
		done += n;
		percent = (int)(done * 100.f / all);
		Locked l(host);
		return size <= f.size && fwrite(d, 1, n, out) == n;
	});
	Locked l(host);
	good = fclose(out) == 0 && good && size == f.size && sha.hex() == f.hash;
	if (!good)
		::remove(path.c_str());
	return good;
}

State run(Host &host, const std::string &root)
{
	state = CHECKING;
	std::string list;
	if (!host.get("list.txt", MAX_LIST, [&](const uint8_t *d, size_t n) { list.append((const char *)d, n); return list.size() <= MAX_LIST; }))
		return FAILED;
	// first line: the signature of everything that follows
	size_t line = list.find('\n');
	if (list.compare(0, 10, "KBUPDATE1 ") != 0 || line == std::string::npos || line < 12 || line > 170 || line % 2)
		return FAILED;
	std::vector<uint8_t> signature;
	for (size_t i = 10; i < line; i += 2)
	{
		unsigned v;
		if (sscanf(list.substr(i, 2).c_str(), "%2x", &v) != 1)
			return FAILED;
		signature.push_back(v);
	}
	const std::string body = list.substr(line + 1);
	uint8_t hash[32];
	Sha256 sha;
	sha.add(body.data(), body.size());
	sha.raw(hash);
	List want;
	if (!host.verify(hash, signature) || !parse(body, want))
		return FAILED;

	unsigned long have = 0;
	{
		Locked l(host);
		sscanf(readSmall(root + STATE_FILE).c_str(), "%lu", &have);
	}
	if (want.serial <= have) // nothing new, or somebody offers an old list again
		return CURRENT;

	std::vector<File> load;
	std::string todo = std::to_string(want.serial) + "\n";
	uint32_t all = 0, done = 0;
	for (auto &f : want.files)
		if (!sameFile(host, root + f.path, f))
		{
			todo += f.path + "\n";
			if (!sameFile(host, root + f.path + ".new", f)) // loaded last time, but not all of the others
				load.push_back(f), all += f.size;
		}
	percent = 0;
	state = LOADING;
	for (auto &f : load)
		if (!download(host, root, f, done, all))
			return FAILED;
	// everything is here and checked, now change it in one go
	Locked l(host);
	const bool changes = todo.find('\n') + 1 < todo.size();
	if (!changes)
		return writeSmall(root + STATE_FILE, todo) ? CURRENT : FAILED;
	if (!writeSmall(root + TODO_FILE, todo + "end\n"))
		return FAILED;
	return finishInstall(root) ? READY : FAILED;
}
}
