"""Draws and decorates a track in Dolphin, with the explanations: editor.py <work folder> [port]
Frames that are worth a look are listed at the end."""
import math, os, shutil, subprocess, sys, time
from pads import Pads

DOLPHIN = r"C:\ProgramData\Dolphin-x64\Dolphin.exe"
here = os.path.dirname(os.path.abspath(__file__))
user = os.path.abspath(sys.argv[1])
port = int(sys.argv[2]) if len(sys.argv) > 2 else 26760
dol = os.environ.get("KB_DOL") or os.path.join(here, "..", "..", "build", "boot.dol")
for d in ("Config", "Logs", "Dump"):
    shutil.rmtree(os.path.join(user, d), ignore_errors=True)
os.makedirs(os.path.join(user, "Config"))
os.makedirs(os.path.join(user, "Load", "WiiSDSync"), exist_ok=True)

def config(name, text):
    with open(os.path.join(user, "Config", name), "w") as f:
        f.write(text)
config("Dolphin.ini", "[Analytics]\nPermissionAsked = True\nEnabled = False\n[AutoUpdate]\nUpdateTrack =\n[Interface]\nConfirmStop = False\n"
       "[Core]\nWiiSDCard = True\nWiiSDCardAllowWrites = True\nWiiSDCardEnableFolderSync = True\n[Input]\nBackgroundInput = True\n"
       "[Movie]\nDumpFrames = True\nDumpFramesSilent = True\n[DSP]\nVolume = 0\nDumpAudio = True\nDumpAudioSilent = True\n")
config("GFX.ini", "[Hardware]\nAdapter = 1\n[Settings]\nDumpFramesAsImages = True\nInternalResolution = 1\n")
config("DSUClient.ini", f"[Server]\nEnabled = True\nEntries = test:127.0.0.1:{port};\n")
config("Logger.ini", "[Options]\nVerbosity = 4\nWriteToFile = True\nWriteToConsole = False\n[Logs]\nOSREPORT = True\nOSREPORT_HLE = True\n")
BUTTONS = "Buttons/A = Cross\nButtons/B = Circle\nButtons/1 = Square\nButtons/2 = Triangle\nButtons/- = Share\nButtons/+ = Options\nButtons/Home = R1\nD-Pad/Up = `Pad N`\nD-Pad/Down = `Pad S`\nD-Pad/Left = `Pad W`\nD-Pad/Right = `Pad E`\n"
config("WiimoteNew.ini", "[Wiimote1]\nSource = 1\nDevice = DSUClient/0/test\n" + BUTTONS +
       "IR/Up = `Left Y+`\nIR/Down = `Left Y-`\nIR/Left = `Left X-`\nIR/Right = `Left X+`\n"
       "Extension = Nunchuk\nExtension/Attach MotionPlus = True\nNunchuk/Stick/Left = `Left X-`\nNunchuk/Stick/Right = `Left X+`\n"
       "[Wiimote2]\nSource = 1\nDevice = DSUClient/1/test\n" + BUTTONS +
       "Tilt/Left = `Left X-`\nTilt/Right = `Left X+`\nOptions/Sideways Wiimote = True\nExtension/Attach MotionPlus = True\n"
       "[Wiimote3]\nSource = 1\nExtension/Attach MotionPlus = False\n[Wiimote4]\nSource = 0\n")

pads = Pads(port)
p = subprocess.Popen([DOLPHIN, "-u", user, "-b", "-e", dol])
print("dolphin pid", p.pid)
log = os.path.join(user, "Logs", "dolphin.log")
frames = os.path.join(user, "Dump", "Frames")
shown, looks, start = 0, [], time.time()

def wait(seconds):
    global shown
    goal, stop = shown + round(seconds * 60), time.time() + 40 + seconds * 5
    while shown < goal:
        if os.path.exists(os.path.join(frames, f"framedump_{shown + 1}.png")): shown += 1
        elif p.poll() is not None or time.time() > stop or time.time() > start + 240: sys.exit(f"stopped at frame {shown}, exit code {p.poll()}")
        else: time.sleep(.003)

def press(*keys, pad=0):
    pads.buttons[pad] |= set(keys); wait(.15)
    pads.buttons[pad] -= set(keys); wait(.35)

def look(text):
    looks.append((text, os.path.join(frames, f"framedump_{shown - 3}.png")))

def point(x, y): # on the board of 854 x 480
    pads.stick[0] = ((x - 427) / 454, (189.5 - y) / 273); wait(.6)

try:
    wait(4)
    pads.stick[1] = (-1, 0)
    for found in range(15):
        wait(1)
        if any("/ -1.00" in l for l in open(log, errors="replace")): break
    point(427, 304); press("a"); wait(1)
    point(772, 416); look("info button"); press("a"); wait(.5); look("info")
    point(427, 375); press("a"); wait(.5); look("closed")
    at = lambda a: ((427 + 220 * math.cos(a) - 427) / 454, (189.5 - 250 - 110 * math.sin(a)) / 273)
    pads.stick[0] = at(0); wait(1); pads.buttons[0].add("a")
    for i in range(132):
        pads.stick[0] = at(i / 120 * 2 * math.pi); wait(.05)
    pads.buttons[0].clear(); wait(1.5)
    point(360, 25); look("sponge"); press("a")
    point(427, 360); press("a"); look("placed")
    point(780, 70); look("undo"); press("a"); wait(.3); look("undone")
    point(735, 25); look("ready"); press("a"); wait(1); look("join")
finally:
    if p.poll() is None:
        p.terminate(); p.wait()
    for text, file in looks: print(f"{text}: {file}")
