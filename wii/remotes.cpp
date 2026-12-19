// Looks over the shoulder of libogc's remote library, which passes every packet to parse_event() (see -wrap in
// the Makefile). It runs in interrupts.
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <stdio.h>
#include <string.h>
#include <wiiuse/wpad.h>
#include "remotes.h"

constexpr u8 REPORT_STATUS = 0x20, REPORT_READ = 0x21, REPORT_ACK = 0x22;
constexpr u32 MOTION_PLUS_ID = 0x04A600FA; // only answers while the Motion Plus is asleep, as it always is here

struct Remote
{
	wiimote_t *wm;
	u32 packets, errors;
	u8 report;
	u8 id[8];
	enum { UNKNOWN, NONE, ADDON, BUILT_IN } motionPlus;
	bool asking;
};
static Remote remote[4];

extern "C" void __real_parse_event(wiimote_t *wm);
extern "C" void __wrap_parse_event(wiimote_t *wm)
{
	Remote *r = wm->unid >= 0 && wm->unid < 4 ? &remote[wm->unid] : nullptr;
	u8 *packet = const_cast<u8 *>(wm->event_buf);
	if (r)
	{
		r->wm = wm;
		r->packets++;
		if (packet[0] != REPORT_STATUS && packet[0] != REPORT_READ && packet[0] != REPORT_ACK)
			r->report = packet[0];
	}
	// When a remote refuses a command, libogc 2.10 waits forever and never sends another one: no pointer, no
	// tilting, no rumble. Go on with the next command instead and ask for the state, as later versions do.
	bool refused = packet[0] == REPORT_ACK && packet[4];
	if (refused)
	{
		packet[4] = 0;
		if (r) r->errors++;
	}
	__real_parse_event(wm);
	if (refused)
		wiiuse_status(wm, nullptr);
}

static void gotId(wiimote_t *wm, ubyte *id, uword length)
{
	Remote &r = remote[wm->unid];
	r.asking = false;
	bool found = length == 6 && id[2] == 0xA6 && id[3] == 0x20 && id[5] == 0x05;
	r.motionPlus = !found ? Remote::NONE : id[0] ? Remote::BUILT_IN : Remote::ADDON;
	if (!length)
		wiiuse_status(wm, nullptr);
}

std::string remotes::info(int k)
{
	static u32 before[4];
	static u64 since[4], asked[4];
	static int rate[4];
	Remote &r = remote[k];
	u32 type;
	if (WPAD_Probe(k, &type) != WPAD_ERR_NONE || !r.wm)
	{
		r.motionPlus = Remote::UNKNOWN;
		r.asking = false;
		asked[k] = 0;
		return "";
	}
	u64 now = gettime();
	if (u32 ms = ticks_to_millisecs(now - since[k]); ms >= 1000)
	{
		rate[k] = since[k] ? (r.packets - before[k]) * 1000 / ms : 0;
		before[k] = r.packets;
		since[k] = now;
	}
	if (!asked[k] || ticks_to_millisecs(now - asked[k]) > 3000) // it can be plugged in at any time
	{
		asked[k] = now;
		u32 level = IRQ_Disable();
		if (!r.asking && !r.wm->cmd_head)
			r.asking = wiiuse_read_data(r.wm, r.id, MOTION_PLUS_ID, 6, gotId);
		IRQ_Restore(level);
	}
	static const char *plus[] = {"?", "NEIN", "ANGESTECKT", "EINGEBAUT"};
	const char *extension = type == WPAD_EXP_NONE ? "KEIN NUNCHUK" : type == WPAD_EXP_NUNCHUK ? "NUNCHUK" : "ANDERES ZUBEHÖR";
	char b[160];
	snprintf(b, sizeof(b), "MOTION PLUS: %s   %s   AKKU %d   %d/S   ART %02X   FEHLER %d", plus[r.motionPlus], extension,
			 WPAD_BatteryLevel(k), rate[k], r.report, (int)r.errors);
	return b;
}
