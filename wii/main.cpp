// Wii side: GX graphics, remotes, sound and SD card.
#include <asndlib.h>
#include <fat.h>
#include <gccore.h>
#include <malloc.h>
#include <math.h>
#include <ogc/conf.h>
#include <ogc/lwp_watchdog.h>
#include <ogc/stm.h>
#include <sdcard/wiisd_io.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <wiiuse/wpad.h>
#include "../src/game.h"
#include "../src/sound.h"
#include "../src/winter.h"
#include "net.h"
#include "remotes.h"

static GXRModeObj mode;
static void *xfb[2];
static int currentFb;
// Many TVs cut off the edge of the picture: the game stays in the middle, around it is only empty board
constexpr float SAFE = .96f;
static float viewW = W / SAFE, viewH = H / SAFE, left, top;
static u8 *canvas, *brushData[2];
static GXTexObj canvasTex, brushTex[2];
static volatile bool powerOff, resetPressed;

static void makeBrush(int i, int size, float radius)
{
	u8 *d = brushData[i] = (u8 *)memalign(32, size * size);
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++)
		{
			float dx = x + .5f - size / 2, dy = y + .5f - size / 2;
			// I8 textures are stored in blocks of 8x4
			d[((y / 4) * (size / 8) + x / 8) * 32 + (y % 4) * 8 + x % 8] = (u8)(255 * clampf(radius + .5f - sqrtf(dx * dx + dy * dy), 0, 1));
		}
	DCFlushRange(d, size * size);
	GX_InitTexObj(&brushTex[i], d, size, size, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_InitTexObjFilterMode(&brushTex[i], GX_LINEAR, GX_LINEAR);
}

static void initVideo()
{
	VIDEO_Init();
	mode = *VIDEO_GetPreferredMode(nullptr);
	bool wide = CONF_GetAspectRatio() == CONF_ASPECT_16_9;
	mode.viWidth = wide ? 704 : 672;
	mode.viXOrigin = (720 - mode.viWidth) / 2;
	if (!wide)
		viewH = viewW * 3 / 4;
	left = (W - viewW) / 2;
	top = (H - viewH) / 2;
	for (auto &x : xfb)
	{
		x = MEM_K0_TO_K1(SYS_AllocateFramebuffer(&mode));
		VIDEO_ClearFrameBuffer(&mode, x, COLOR_BLACK);
	}
	VIDEO_Configure(&mode);
	VIDEO_SetNextFramebuffer(xfb[0]);
	VIDEO_SetBlack(FALSE);
	VIDEO_Flush();
	VIDEO_WaitVSync();

	const int fifoSize = 512 * 1024;
	void *fifo = memalign(32, fifoSize);
	memset(fifo, 0, fifoSize);
	GX_Init(fifo, fifoSize);
	GX_SetCopyClear({0, 0, 0, 255}, GX_MAX_Z24);
	GX_SetViewport(0, 0, mode.fbWidth, mode.efbHeight, 0, 1);
	GX_SetScissor(0, 0, mode.fbWidth, mode.efbHeight);
	f32 scale = GX_GetYScaleFactor(mode.efbHeight, mode.xfbHeight);
	u32 lines = GX_SetDispCopyYScale(scale);
	GX_SetDispCopySrc(0, 0, mode.fbWidth, mode.efbHeight);
	GX_SetDispCopyDst(mode.fbWidth, lines);
	GX_SetFieldMode(mode.field_rendering, mode.viHeight == 2 * mode.xfbHeight ? GX_ENABLE : GX_DISABLE);
	GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
	GX_SetDispCopyGamma(GX_GM_1_0);
	GX_SetCullMode(GX_CULL_NONE);
	GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
	GX_SetColorUpdate(GX_TRUE);

	Mtx44 p;
	guOrtho(p, top, top + viewH, left, left + viewW, 0, 10);
	GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
	Mtx m;
	guMtxIdentity(m);
	guMtxTransApply(m, m, 0, 0, -5);
	GX_LoadPosMtxImm(m, GX_PNMTX0);
	GX_SetCurrentMtx(GX_PNMTX0);

	GX_ClearVtxDesc();
	GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
	GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XY, GX_F32, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
	GX_SetNumChans(1);
	GX_SetChanCtrl(GX_COLOR0A0, GX_DISABLE, GX_SRC_REG, GX_SRC_REG, GX_LIGHTNULL, GX_DF_NONE, GX_AF_NONE);
	GX_SetNumTexGens(1);
	GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
	GX_SetNumTevStages(1);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_InvVtxCache();

	canvas = (u8 *)memalign(32, GX_GetTexBufferSize(mode.fbWidth, mode.efbHeight, GX_TF_RGBA8, GX_FALSE, 0));
	GX_InitTexObj(&canvasTex, canvas, mode.fbWidth, mode.efbHeight, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_InitTexObjFilterMode(&canvasTex, GX_NEAR, GX_NEAR);
	makeBrush(0, SMALL_SIZE, SMALL_RADIUS);
	makeBrush(1, LARGE_SIZE, LARGE_RADIUS);
	GX_InvalidateTexAll();
}

static void tev(u8 colorIn, u8 alphaB, u8 alphaC, u8 alphaD)
{
	GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, colorIn);
	GX_SetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, alphaB, alphaC, alphaD);
	GX_SetTevColorOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	GX_SetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
}

static void vertex(float x, float y, float u, float v)
{
	GX_Position2f32(x, y);
	GX_TexCoord2f32(u, v);
}

namespace gfx
{
void quads(const BoardVtx *v, int count, Color c, Tex tex)
{
	if (tex == TEX_NONE)
		tev(GX_CC_RASC, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
	else
	{
		tev(GX_CC_RASC, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
		GX_LoadTexObj(&brushTex[tex - 1], GX_TEXMAP0);
	}
	GX_SetChanMatColor(GX_COLOR0A0, {c.r, c.g, c.b, c.a});
	while (count > 0)
	{
		int n = count > 20000 ? 20000 : count;
		GX_Begin(GX_QUADS, GX_VTXFMT0, n);
		for (int i = 0; i < n; i++)
			vertex(v[i].x, v[i].y, v[i].u, v[i].v);
		GX_End();
		v += n;
		count -= n;
	}
}

void saveCanvas()
{
	GX_SetCopyFilter(GX_FALSE, mode.sample_pattern, GX_FALSE, mode.vfilter);
	GX_SetTexCopySrc(0, 0, mode.fbWidth, mode.efbHeight);
	GX_SetTexCopyDst(mode.fbWidth, mode.efbHeight, GX_TF_RGBA8, GX_FALSE);
	GX_CopyTex(canvas, GX_FALSE);
	GX_PixModeSync();
	GX_InvalidateTexAll();
}

void drawCanvas()
{
	tev(GX_CC_TEXC, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
	GX_SetChanMatColor(GX_COLOR0A0, {255, 255, 255, 255});
	GX_LoadTexObj(&canvasTex, GX_TEXMAP0);
	GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
	vertex(left, top, 0, 0);
	vertex(left + viewW, top, 1, 0);
	vertex(left + viewW, top + viewH, 1, 1);
	vertex(left, top + viewH, 0, 1);
	GX_End();
}
}

static void show()
{
	GX_SetCopyFilter(mode.aa, mode.sample_pattern, GX_TRUE, mode.vfilter);
	GX_DrawDone();
	currentFb ^= 1;
	GX_CopyDisp(xfb[currentFb], GX_TRUE);
	GX_DrawDone();
	VIDEO_SetNextFramebuffer(xfb[currentFb]);
	VIDEO_Flush();
	VIDEO_WaitVSync();
}

struct Sample { void *data = nullptr; int size = 0; };
static Sample sounds[SND_COUNT], loops[LOOP_COUNT];
static float loopVolume[LOOP_COUNT], loopPitch[LOOP_COUNT];
static bool loopOn[LOOP_COUNT];
static volatile int musicReady; // how many of the two pieces

static Sample toSample(const std::vector<int16_t> &v)
{
	Sample s;
	s.size = (v.size() * 2) & ~31; // a block of 32 bytes, the rest is not audible
	s.data = memalign(32, s.size);
	if (!s.data)
		return Sample();
	memcpy(s.data, v.data(), s.size);
	DCFlushRange(s.data, s.size);
	return s;
}

static void *musicThread(void *)
{
	loops[LOOP_MUSIC] = toSample(makeLoop(LOOP_MUSIC)); // takes a moment, the title is already shown
	musicReady = 1;
	loops[LOOP_RACE] = toSample(makeLoop(LOOP_RACE));
	musicReady = 2;
	return nullptr;
}

static void initAudio()
{
	ASND_Init();
	for (int i = 0; i < SND_COUNT; i++)
		sounds[i] = toSample(makeSound((Sound)i));
	loops[LOOP_CHALK] = toSample(makeLoop(LOOP_CHALK));
	loops[LOOP_ENGINE0] = toSample(makeLoop(LOOP_ENGINE0));
	for (int i = 1; i < 4; i++)
		loops[LOOP_ENGINE0 + i] = loops[LOOP_ENGINE0];
	ASND_Pause(0);
	static lwp_t thread;
	if (LWP_CreateThread(&thread, musicThread, nullptr, nullptr, 64 * 1024, 30) < 0)
		musicThread(nullptr);
}

namespace audio
{
void play(Sound s, float volume, float pitch)
{
	static int next = 0;
	const int first = LOOP_COUNT, count = 8;
	if (!sounds[s].data)
		return;
	int v = first + next++ % count, vol = (int)(volume * 200);
	ASND_StopVoice(v);
	ASND_SetVoice(v, VOICE_MONO_16BIT, (int)(RATE * pitch), 0, sounds[s].data, sounds[s].size, vol, vol, nullptr);
}

void loop(Loop l, float volume, float pitch)
{
	loopVolume[l] = volume;
	loopPitch[l] = pitch;
}

static void update()
{
	for (int l = 0; l < LOOP_COUNT; l++)
	{
		if ((l == LOOP_MUSIC && musicReady < 1) || (l == LOOP_RACE && musicReady < 2))
			continue;
		int vol = (int)(loopVolume[l] * 255), pitch = (int)(RATE * loopPitch[l]);
		if (vol > 0 && !loopOn[l] && loops[l].data)
			loopOn[l] = ASND_SetInfiniteVoice(l, VOICE_MONO_16BIT, pitch, 0, loops[l].data, loops[l].size, vol, vol) == SND_OK;
		else if (vol <= 0 && loopOn[l])
		{
			ASND_StopVoice(l);
			loopOn[l] = false;
		}
		else if (loopOn[l])
		{
			ASND_ChangeVolumeVoice(l, vol, vol);
			ASND_ChangePitchVoice(l, pitch);
		}
	}
}
}

static int cpuTime; // of the last frame, in microseconds

namespace machine
{
std::string info()
{
	char b[160];
	time_t now = time(nullptr);
	const tm *t = localtime(&now);
	int free = (SYS_GetArena1Size() + SYS_GetArena2Size() + mallinfo().fordblks) / 1024;
	snprintf(b, sizeof(b), "CPU %d.%d MS   FREI %d MB   SD %s   %02d.%02d.%d %02d:%02d", cpuTime / 1000, cpuTime / 100 % 10, free / 1024,
			 storage::available() ? "JA" : "NEIN", t->tm_mday, t->tm_mon + 1, t->tm_year + 1900, t->tm_hour, t->tm_min);
	return b;
}
std::string pad(int k) { return remotes::info(k); }
}

static void readPads(Pad *pads, float *rumble, float dt)
{
	static const int map[][2] = {{WPAD_BUTTON_A, BTN_A}, {WPAD_BUTTON_B, BTN_B}, {WPAD_BUTTON_1, BTN_1}, {WPAD_BUTTON_2, BTN_2}, {WPAD_BUTTON_PLUS, BTN_PLUS}, {WPAD_BUTTON_MINUS, BTN_MINUS}, {WPAD_BUTTON_HOME, BTN_HOME}, {WPAD_BUTTON_UP, BTN_UP}, {WPAD_BUTTON_DOWN, BTN_DOWN}, {WPAD_BUTTON_LEFT, BTN_LEFT}, {WPAD_BUTTON_RIGHT, BTN_RIGHT}};
	static bool rumbling[4], ready[4];
	WPAD_ScanPads();
	for (int k = 0; k < 4; k++)
	{
		Pad &p = pads[k];
		if (p.rumble > 0)
			rumble[k] = fmaxf(rumble[k], p.rumble);
		u32 type;
		int before = p.held;
		p = Pad();
		p.connected = WPAD_Probe(k, &type) == WPAD_ERR_NONE;
		if (!p.connected)
		{
			rumbling[k] = ready[k] = false;
			rumble[k] = 0;
			continue;
		}
		if (!ready[k]) // a remote can join at any time
		{
			WPAD_SetDataFormat(k, WPAD_FMT_BTNS_ACC_IR);
			WPAD_SetVRes(k, (u32)viewW, (u32)viewH);
			ready[k] = true;
		}
		const WPADData *d = WPAD_Data(k);
		u32 held = WPAD_ButtonsHeld(k);
		for (auto &m : map)
			if (held & m[0]) p.held |= m[1];
		if (d->ir.valid)
		{
			p.pointing = true;
			p.pointer = {d->ir.x + left, d->ir.y + top};
		}
		float t = -d->gforce.y; // held sideways, left end up is a turn to the right
		p.tilt = clampf((fabsf(t) < .08f ? 0 : t - copysignf(.08f, t)) * 1.9f, -1, 1);
		if (d->exp.type == WPAD_EXP_NUNCHUK)
		{
			p.nunchuk = true;
			p.stick = clampf(d->exp.nunchuk.js.mag * sinf(d->exp.nunchuk.js.ang * PI / 180), -1, 1);
			if (held & WPAD_NUNCHUK_BUTTON_Z) p.held |= BTN_B;
		}
		p.pressed = p.held & ~before;
		rumble[k] -= dt;
		bool on = rumble[k] > 0;
		if (on != rumbling[k])
			WPAD_Rumble(k, on);
		rumbling[k] = on;
	}
}

// Straight to the power switch. SYS_ResetSystem() would first take the Bluetooth driver apart, while the remotes
// are still saying goodbye; switching off crashed on a real Wii.
static void switchOff()
{
	for (int k = 0; k < 4; k++)
		WPAD_Disconnect(k);
	for (u64 t = gettime(); ticks_to_millisecs(gettime() - t) < 1000; usleep(10000))
	{
		bool gone = true;
		for (int k = 0; k < 4; k++)
			gone = gone && WPAD_Probe(k, nullptr) == WPAD_ERR_NO_CONTROLLER;
		if (gone) break;
	}
	if (CONF_GetShutdownMode() == CONF_SHUTDOWN_IDLE) // WiiConnect24 stays on, with the light as set in the Wii Menu
	{
		int light = CONF_GetIdleLedMode();
		if (light >= 0 && light <= 2) STM_SetLedMode(light);
		STM_ShutdownToIdle();
		sleep(5);
	}
	STM_ShutdownToStandby();
	for (;;) sleep(1); // never back into a program without its devices
}

int main(int, char **argv)
{
	SYS_SetPowerCallback([]() { powerOff = true; });
	SYS_SetResetCallback([](u32, void *) { resetPressed = true; });
	initVideo();
	WPAD_Init();
	WPAD_SetPowerButtonCallback([](s32) { powerOff = true; });
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);

	std::string folder;
	if (fatMountSimple("sd", &__io_wiisd))
	{
		mkdir("sd:/apps", 0777);
		mkdir("sd:/apps/kreidebahn", 0777);
		folder = "sd:/apps/kreidebahn/tracks";
	}
	storage::init(folder);
	if (storage::available())
		net::start("sd:/");
	initAudio();
	(void)argv;

	time_t clock = time(nullptr); // as set in the Wii Menu
	if (const tm *t = localtime(&clock))
	{
		festive = isFestive(t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
#ifdef TIMING
		SYS_Report("KB date %d-%d-%d festive %d\n", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, festive);
#endif
	}
	static Game game;
	game.init((uint32_t)gettime());
	static Pad pads[4];
	float rumble[4] = {};
	u64 last = gettime();
	while (!game.quit && !powerOff && !resetPressed)
	{
		u64 now = gettime();
		float dt = ticks_to_microsecs(now - last) / 1e6f;
		last = now;
		readPads(pads, rumble, dt);
		game.update(dt, pads);
		audio::update();
		game.draw();
		cpuTime = ticks_to_microsecs(gettime() - now);
#ifdef TIMING
		static int frame, worst;
		int us = ticks_to_microsecs(gettime() - now);
		GX_DrawDone();
		int all = ticks_to_microsecs(gettime() - now);
		worst = all > worst ? all : worst;
		if (++frame % 60 == 0)
		{
			SYS_Report("KB screen %d cpu %d us, with gpu %d us, worst %d us, frame %d us, pad %x ir %d %.0f %.0f tilt %.2f / %.2f music %d sd %d\n", game.screen, us, all, worst, (int)(dt * 1e6f), pads[0].held,
					   pads[0].pointing, pads[0].pointer.x, pads[0].pointer.y, pads[0].tilt, pads[1].tilt, musicReady, storage::available());
			worst = 0;
		}
#endif
		show();
	}

	for (int k = 0; k < 4; k++)
		WPAD_Rumble(k, 0);
	ASND_End();
	VIDEO_SetBlack(TRUE);
	VIDEO_Flush();
	VIDEO_WaitVSync();
	net::stop(); // from here on it does not touch the card any more
	fatUnmount("sd:");
	if (powerOff)
		switchOff();
	WPAD_Shutdown();
	// always the Wii Menu, also when the Homebrew Channel started the game
	SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
	return 0;
}
