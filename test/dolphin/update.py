"""Starts an older release, lets it fetch the latest one and leaves to the Wii Menu: update.py <work folder> [port]
KB_DOL is the older boot.dol; put its files into <work folder>/Load/WiiSDSync/apps/kreidebahn before."""
import os, shutil, subprocess, sys, time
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

try:
    wait(14); look("after the update")
    press("home"); wait(1); press("left"); pads.buttons[0].add("a")
    t0 = time.time()
    while p.poll() is None and time.time() < t0 + 30: time.sleep(.1)
    print("ended by itself" if p.poll() is not None else "STILL RUNNING", p.returncode)
finally:
    if p.poll() is None:
        p.terminate(); p.wait()
    for text, file in looks: print(f"{text}: {file}")
