"""Makes a signed update out of a folder that looks like the SD card.

publish.py <card folder> <output folder>   every file below <card folder>/apps is offered to the Wii
publish.py --new-key                       makes the key pair, only once

Each list replaces the one before, so the folder always has to hold everything the Wii should have.
The private key stays outside of the repository. Without it the Wii accepts no more updates."""
import hashlib, os, pathlib, re, shutil, subprocess, sys, time

KEY = pathlib.Path(os.environ.get("KREIDEBAHN_KEY", pathlib.Path.home() / ".kreidebahn" / "update-key.pem"))
HEADER = pathlib.Path(__file__).resolve().parent.parent / "wii" / "update_key.h"
openssl = shutil.which("openssl") or r"C:\Program Files\Git\mingw64\bin\openssl.exe"

def run(*args, data=None):
    return subprocess.run([openssl, *map(str, args)], input=data, stdout=subprocess.PIPE, check=True).stdout

def public_point():
    return run("ec", "-in", KEY, "-pubout", "-outform", "DER", "-conv_form", "uncompressed")[-65:]

if sys.argv[1:] == ["--new-key"]:
    if KEY.exists():
        sys.exit(f"{KEY} already exists, a new one would lock out every Wii with the old one")
    KEY.parent.mkdir(parents=True, exist_ok=True)
    run("ecparam", "-name", "prime256v1", "-genkey", "-noout", "-out", KEY)
    p = public_point()
    HEADER.write_text("// Public half of the key that signs updates, made by tools/publish.py\nstatic const unsigned char UPDATE_KEY[65] = {\n"
                      + "".join("\t" + ", ".join(f"0x{b:02x}" for b in p[i:i + 13]) + ",\n" for i in range(0, 65, 13)) + "};\n")
    sys.exit(f"key: {KEY}\npublic half: {HEADER}")

if len(sys.argv) != 3:
    sys.exit(__doc__)
card, out = map(pathlib.Path, sys.argv[1:])
if HEADER.exists() and "KREIDEBAHN_KEY" not in os.environ:
    if bytes(int(x, 16) for x in re.findall(r"0x(\w\w)", HEADER.read_text())) != public_point():
        sys.exit("the key does not match wii/update_key.h")
(out / "files").mkdir(parents=True, exist_ok=True)
lines, wanted = [f"serial {int(time.time())}"], set()
for f in sorted((card / "apps").rglob("*")):
    if not f.is_file():
        continue
    name, data = f.relative_to(card).as_posix(), f.read_bytes()
    # the same rules as goodPath() in src/update.cpp
    if not re.fullmatch(r"apps(/[A-Za-z0-9_-]+([. ][A-Za-z0-9_-]+)*)+", name) or len(name) > 120 or not 0 < len(data) <= 64 << 20:
        sys.exit(f"cannot offer {name}: plain names and 1 byte to 64 MB only")
    h = hashlib.sha256(data).hexdigest()
    (out / "files" / h).write_bytes(data)
    wanted.add(h)
    lines.append(f"file {len(data)} {h} {name}")
if not 0 < len(wanted) or len(lines) > 201:
    sys.exit("between 1 and 200 files, please")
body = ("\n".join(lines) + "\nend\n").encode()
if len(body) > 60000:
    sys.exit("too many files")
signature = run("dgst", "-sha256", "-sign", KEY, data=body)
(out / "list.txt").write_bytes(b"KBUPDATE1 " + signature.hex().encode() + b"\n" + body)
for f in (out / "files").iterdir():
    if f.name not in wanted:
        f.unlink()
print(body.decode(), end="")
