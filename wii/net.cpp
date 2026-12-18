// Internet access for updates: HTTP and HTTPS downloads in a thread of low priority.
#include "net.h"
#include <errno.h>
#include <fcntl.h>
#include <gccore.h>
#include <network.h>
#include <ogc/lwp_watchdog.h>
#include <string.h>
#include <unistd.h>
#include "../lib/wolfssl/wolfssl.h"
#include "../src/update.h"
#include "update_key.h"

#ifdef TIMING
#define LOG(...) SYS_Report("KB net " __VA_ARGS__)
#else
#define LOG(...) (void)0
#endif

static mutex_t card;
static volatile bool stopping;
static std::string root;
constexpr int TIMEOUT = 20000; // ms without any progress

static bool late(u64 since) { return stopping || ticks_to_millisecs(gettime() - since) > TIMEOUT; }

static int sendSome(WOLFSSL *, char *d, int n, void *ctx)
{
	int r = net_send(*(int *)ctx, d, n, 0);
	return r >= 0 ? r : r == -EAGAIN ? WOLFSSL_CBIO_ERR_WANT_WRITE : WOLFSSL_CBIO_ERR_GENERAL;
}
static int receiveSome(WOLFSSL *, char *d, int n, void *ctx)
{
	int r = net_recv(*(int *)ctx, d, n, 0);
	return r > 0 ? r : r == 0 ? WOLFSSL_CBIO_ERR_CONN_CLOSE : r == -EAGAIN ? WOLFSSL_CBIO_ERR_WANT_READ : WOLFSSL_CBIO_ERR_GENERAL;
}

struct Connection
{
	int sock = -1;
	WOLFSSL_CTX *ctx = nullptr;
	WOLFSSL *ssl = nullptr;

	~Connection()
	{
		if (ssl) wolfSSL_free(ssl);
		if (ctx) wolfSSL_CTX_free(ctx);
		if (sock >= 0) net_close(sock);
	}
	bool open(const std::string &host, int port, bool tls)
	{
		sockaddr_in a = {};
		a.sin_family = AF_INET;
		a.sin_port = htons(port);
		if (host.find_first_not_of("0123456789.") == std::string::npos)
			a.sin_addr.s_addr = inet_addr(host.c_str());
		else
		{
			hostent *e = net_gethostbyname(host.c_str());
			if (!e || e->h_length != 4 || !e->h_addr_list[0])
			{
				LOG("no address for %s\n", host.c_str());
				return false;
			}
			memcpy(&a.sin_addr, e->h_addr_list[0], 4);
		}
		sock = net_socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
		if (sock < 0)
			return false;
		net_fcntl(sock, F_SETFL, net_fcntl(sock, F_GETFL, 0) | 4 /* IOS_O_NONBLOCK */);
		for (u64 t = gettime();;)
		{
			int r = net_connect(sock, (sockaddr *)&a, sizeof(a));
			if (r >= 0 || r == -EISCONN)
				break;
			if ((r != -EINPROGRESS && r != -EALREADY && r != -EAGAIN) || late(t))
			{
				LOG("connect %d\n", r);
				return false;
			}
			usleep(20000);
		}
		if (!tls)
			return true;
		// The certificate is not checked, the Wii has neither current roots nor a reliable clock.
		// What counts is our own signature on the list of files.
		if (!(ctx = wolfSSL_CTX_new(wolfTLSv1_2_client_method())))
			return false;
		wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_NONE, nullptr);
		wolfSSL_CTX_SetIOSend(ctx, sendSome);
		wolfSSL_CTX_SetIORecv(ctx, receiveSome);
		if (wolfSSL_CTX_UseSNI(ctx, 0, host.c_str(), host.size()) != WOLFSSL_SUCCESS || !(ssl = wolfSSL_new(ctx)))
			return false;
		wolfSSL_SetIOReadCtx(ssl, &sock);
		wolfSSL_SetIOWriteCtx(ssl, &sock);
		for (u64 t = gettime(); wolfSSL_connect(ssl) != WOLFSSL_SUCCESS;)
		{
			int e = wolfSSL_get_error(ssl, 0);
			if ((e != WOLFSSL_ERROR_WANT_READ && e != WOLFSSL_ERROR_WANT_WRITE) || late(t))
			{
				LOG("tls %d\n", e);
				return false;
			}
			usleep(5000);
		}
		return true;
	}
	// one attempt: above 0 bytes, 0 try again, below 0 over
	int attempt(void *d, int n, bool write)
	{
		if (ssl)
		{
			int r = write ? wolfSSL_write(ssl, d, n) : wolfSSL_read(ssl, d, n);
			if (r > 0)
				return r;
			int e = wolfSSL_get_error(ssl, r);
			return e == WOLFSSL_ERROR_WANT_READ || e == WOLFSSL_ERROR_WANT_WRITE ? 0 : -1;
		}
		int r = write ? net_send(sock, d, n, 0) : net_recv(sock, d, n, 0);
		return r > 0 ? r : r == -EAGAIN ? 0 : -1;
	}
	int transfer(void *d, int n, bool write)
	{
		for (u64 t = gettime(); !late(t); usleep(5000))
			if (int r = attempt(d, n, write))
				return r;
		return -1;
	}
};

struct WiiHost : update::Host
{
	bool get(const std::string &name, uint32_t maxSize, const Sink &sink) override
	{
		std::string url = UPDATE_URL + name;
		for (int hops = 0; hops < 5; hops++) // GitHub sends release files from somewhere else
			if (fetch(url, maxSize, sink))
				return !url.empty();
		return false;
	}

	// true when done: url is empty after a failure, or is the new address to go to
	bool fetch(std::string &url, uint32_t maxSize, const Sink &sink)
	{
		const std::string name = url;
		url.clear();
		if (name.compare(0, 7, "http://") != 0 && name.compare(0, 8, "https://") != 0)
			return true;
		const bool tls = name.compare(0, 8, "https://") == 0;
		const size_t from = tls ? 8 : 7, slash = name.find('/', from);
		if (slash == std::string::npos)
			return true;
		std::string host = name.substr(from, slash - from);
		int port = tls ? 443 : 80;
		const size_t colon = host.find(':');
		const std::string request = "GET " + name.substr(slash) + " HTTP/1.1\r\nHost: " + host + "\r\nUser-Agent: Kreidebahn/" VERSION "\r\nConnection: close\r\n\r\n";
		if (colon != std::string::npos)
		{
			port = atoi(host.c_str() + colon + 1);
			host.resize(colon);
		}
		Connection c;
		if (!c.open(host, port, tls))
			return true;
		for (size_t at = 0; at < request.size();)
		{
			int n = c.transfer((void *)(request.data() + at), request.size() - at, true);
			if (n < 0)
				return true;
			at += n;
		}
		// the network module wants aligned memory
		static u8 buffer[8 * 1024] ATTRIBUTE_ALIGN(32);
		std::string head;
		size_t end;
		while ((end = head.find("\r\n\r\n")) == std::string::npos)
		{
			int n = c.transfer(buffer, sizeof(buffer), false);
			if (n < 0 || head.size() > 16 * 1024)
				return true;
			head.append((const char *)buffer, n);
		}
		std::string rest = head.substr(end + 4);
		head.resize(end + 2);
		const int code = head.size() > 12 ? atoi(head.c_str() + 9) : 0;
		std::string lower = head;
		for (char &x : lower) x = tolower(x);
		const size_t location = lower.find("\r\nlocation:");
		if ((code == 301 || code == 302 || code == 303 || code == 307 || code == 308) && location != std::string::npos)
		{
			size_t a = head.find_first_not_of(' ', location + 11), b = head.find("\r\n", a);
			url = head.substr(a, b - a);
			LOG("%d to %.60s\n", code, url.c_str());
			return false;
		}
		head = lower;
		const size_t length = head.find("\r\ncontent-length:");
		const uint32_t size = length == std::string::npos ? 0 : strtoul(head.c_str() + length + 17, nullptr, 10);
		LOG("%.60s: %d, %u bytes\n", name.c_str(), code, (unsigned)size);
		if (code != 200 || size == 0 || size > maxSize || rest.size() > size)
			return true;
		uint32_t left = size - rest.size();
		if (!rest.empty() && !sink((const uint8_t *)rest.data(), rest.size()))
			return true;
		while (left)
		{
			int n = c.transfer(buffer, left < sizeof(buffer) ? left : sizeof(buffer), false);
			if (n < 0 || !sink(buffer, n))
				return true;
			left -= n;
		}
		url = name;
		return true;
	}

	bool verify(const uint8_t hash[32], const std::vector<uint8_t> &signature) override
	{
		int good = 0;
		ecc_key *key = wc_ecc_key_new(nullptr);
		if (!key)
			return false;
		int r = wc_ecc_import_x963(UPDATE_KEY, sizeof(UPDATE_KEY), key);
		if (r == 0)
			r = wc_ecc_verify_hash(signature.data(), signature.size(), hash, 32, &good, key);
		wc_ecc_key_free(key);
		LOG("signature %d, %d\n", r, good);
		return r == 0 && good == 1;
	}
	void lock() override { LWP_MutexLock(card); }
	void unlock() override { LWP_MutexUnlock(card); }
};

static void *work(void *)
{
	WiiHost host;
	wolfSSL_Init();
	for (int tries = 0; tries < 3 && !stopping; tries++)
	{
		for (int i = 0; tries && i < 300 && !stopping; i++) // half a minute later once more
			usleep(100000);
		update::state = update::CONNECTING;
		s32 r = net_init();
		LOG("init %d\n", (int)r);
		if (r < 0)
		{
			update::state = update::NO_NETWORK;
			continue;
		}
		update::state = update::run(host, root);
		LOG("result %d\n", update::state);
		if (update::state != update::FAILED)
			break;
	}
	return nullptr;
}

namespace net
{
void start(const char *r)
{
	root = r;
	LWP_MutexInit(&card, true);
	static lwp_t thread;
	update::finishInstall(root);
	LWP_CreateThread(&thread, work, nullptr, nullptr, 128 * 1024, 20);
}

void stop()
{
	if (root.empty())
		return;
	stopping = true;
	LWP_MutexLock(card); // never given back
}
}
