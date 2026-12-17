// Fetches new files for the SD card in the background. Only lists signed with our own key are accepted,
// so neither the server nor the network has to be trusted. See tools/publish.py for the other side.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <functional>
#include <string>
#include <vector>

struct Sha256
{
	uint32_t h[8];
	uint8_t block[64];
	uint64_t length = 0;
	Sha256();
	void add(const void *data, size_t n);
	std::string hex(); // ends the calculation
	void raw(uint8_t out[32]);
};

namespace update
{
enum State { OFF, CONNECTING, NO_NETWORK, CHECKING, LOADING, CURRENT, READY, FAILED };
extern volatile int state, percent;
const char *text(); // for the screen

struct File { std::string path, hash; uint32_t size; };
struct List { uint32_t serial = 0; std::vector<File> files; };
bool goodPath(const std::string &path);
bool parse(const std::string &body, List &out);

struct Host // what the machine has to offer
{
	typedef std::function<bool(const uint8_t *, size_t)> Sink;
	virtual bool get(const std::string &name, uint32_t maxSize, const Sink &sink) = 0; // name is relative to the server folder
	virtual bool verify(const uint8_t hash[32], const std::vector<uint8_t> &signature) = 0;
	virtual void lock() {}	 // around everything that touches the card
	virtual void unlock() {}
};

bool finishInstall(const std::string &root); // completes an installation that was interrupted by switching off
State run(Host &host, const std::string &root); // root ends with a slash
}
