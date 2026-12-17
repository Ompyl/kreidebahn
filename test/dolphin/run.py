"""Plays the real Wii build in Dolphin with its own user folder: run.py <work folder> [seconds of race]"""
import math, os, shutil, subprocess, sys, time
from pads import Pads

DOLPHIN = r"C:\ProgramData\Dolphin-x64\Dolphin.exe"
here = os.path.dirname(os.path.abspath(__file__))
user = os.path.abspath(sys.argv[1])
race_time = float(sys.argv[2]) if len(sys.argv) > 2 else 25
extra = sys.argv[3:]  # more Dolphin options, such as -C SYSCONF.IPL.AR=0 for a 4:3 TV
dol = os.environ.get("KB_DOL") or os.path.join(here, "..", "..", "build", "boot.dol")
for d in ("Config", "Logs", "Dump"):
    shutil.rmtree(os.path.join(user, d), ignore_errors=True)
os.makedirs(os.path.join(user, "Config"))
os.makedirs(os.path.join(user, "Load", "WiiSDSync"), exist_ok=True)

def config(name, text):
    with open(os.path.join(user, "Config", name), "w") as f:
        f.write(text)
config("Dolphin.ini", """[Analytics]
PermissionAsked = True
Enabled = False
[AutoUpdate]
UpdateTrack =
[Interface]
ConfirmStop = False
[Core]
WiiSDCard = True
WiiSDCardAllowWrites = True
WiiSDCardEnableFolderSync = True
[Input]
BackgroundInput = True
[Movie]
DumpFrames = True
DumpFramesSilent = True
[DSP]
DumpAudio = True
DumpAudioSilent = True
""")
config("GFX.ini", "[Settings]\nDumpFramesAsImages = True\nInternalResolution = 1\n")
config("DSUClient.ini", "[Server]\nEnabled = True\nEntries = test:127.0.0.1:26760;\n")
config("Logger.ini", "[Options]\nVerbosity = 4\nWriteToFile = True\nWriteToConsole = False\n[Logs]\nOSREPORT = True\nOSREPORT_HLE = True\nBOOT = True\nMASTER = True\n")
BUTTONS = "Buttons/A = Cross\nButtons/B = Circle\nButtons/1 = Square\nButtons/2 = Triangle\nButtons/- = Share\nButtons/+ = Options\nButtons/Home = R1\nD-Pad/Up = `Pad N`\nD-Pad/Down = `Pad S`\nD-Pad/Left = `Pad W`\nD-Pad/Right = `Pad E`\n"
config("WiimoteNew.ini", "[Wiimote1]\nSource = 1\nDevice = DSUClient/0/test\n" + BUTTONS +
       "IR/Up = `Left Y+`\nIR/Down = `Left Y-`\nIR/Left = `Left X-`\nIR/Right = `Left X+`\n"
       "[Wiimote2]\nSource = 1\nDevice = DSUClient/1/test\n" + BUTTONS +
       "Tilt/Left = `Left X-`\nTilt/Right = `Left X+`\nOptions/Sideways Wiimote = True\n[Wiimote3]\nSource = 0\n[Wiimote4]\nSource = 0\n")

pads = Pads()
p = subprocess.Popen([DOLPHIN, "-u", user, "-b", *extra, "-e", dol])
print("dolphin pid", p.pid)
log = os.path.join(user, "Logs", "dolphin.log")
frames = os.path.join(user, "Dump", "Frames")
shown = 0

def wait(seconds):
    """Emulated time, counted in dumped frames: dumping makes Dolphin slower than a Wii."""
    global shown
    goal, stop = shown + round(seconds * 60), time.time() + 60 + seconds * 10
    while shown < goal:
        if os.path.exists(os.path.join(frames, f"framedump_{shown + 1}.png")):
            shown += 1
        elif p.poll() is not None or time.time() > stop:
            sys.exit(f"stopped at frame {shown}, exit code {p.poll()}")
        else:
            time.sleep(0.003)

def press(*keys, pad=0):
    pads.buttons[pad] |= set(keys)
    wait(.15)
    pads.buttons[pad] -= set(keys)
    wait(.35)

def step(text):
    print(f"{shown:6} {text}", flush=True)

try:
    wait(5)
    # Dolphin takes a while to find the pads: wait until the game reports a tilt
    pads.stick[1] = (-1, 0)
    for _ in range(120):
        wait(1)
        if any("/ -1.00" in l for l in open(log, errors="replace")): break
    pads.stick[1] = (0, 0)
    wait(1); step("title")
    pads.stick[0] = (0.3, 0.3); wait(1.5); step("pointer right up")
    pads.stick[0] = (-0.3, -0.3); wait(1.5); step("pointer left down")
    pads.stick[0] = (0, 0); wait(1)
    press("down"); press("down"); step("second button"); press("a")  # draw a track
    wait(1.5); step("paint")
    r = lambda a: (0.50 * math.cos(a) + .08 * math.cos(3 * a), 0.42 * math.sin(a))
    pads.stick[0] = r(0); wait(1)
    pads.buttons[0].add("a")
    for i in range(132):
        pads.stick[0] = r(i / 120 * 2 * math.pi)
        wait(.05)
        if i == 70: step("painting")
    pads.buttons[0].clear(); wait(1.5); step("painted")
    pads.stick[0] = (0.3, 0.1); wait(.5)
    press("down")
    for _ in range(6): press("right")
    step("ready?"); press("a"); wait(1.5); step("join")
    press("2"); press("2", pad=1); press("1", pad=1)
    pads.stick[1] = (0.5, 0); wait(2); step("tilt right")
    pads.stick[1] = (-0.5, 0); wait(2); step("tilt left")
    pads.stick[1] = (0, 0)
    press("plus"); wait(2); step("countdown"); wait(2.5); step("race")
    pads.buttons[0].add("2"); pads.buttons[1].add("2")
    for i in range(int(race_time / .5)):
        pads.buttons[0] ^= {"down"}
        wait(.5)
        if i == 5: step("racing")
    step("racing")
    pads.buttons[0].clear(); pads.buttons[1].clear(); wait(.2)
    press("home"); wait(1); step("pause")
    press("home"); wait(1); step("goes on")
    press("home"); wait(.5)
    for k in ("down", "down", "down"): press(k)
    step("stop?"); press("a"); wait(1.5); step("select")
    press("home"); wait(1); press("home"); wait(1); press("left"); step("ask quit")
    pads.buttons[0].add("a")
    for _ in range(40):
        if p.poll() is not None: break
        time.sleep(.5)
    print("ended by itself" if p.poll() is not None else "still running", p.returncode)
finally:
    if p.poll() is None:
        p.terminate(); p.wait()
