"""Prepare the pinned upstream's original media and Tiled object layers locally."""
from pathlib import Path
import ast
import json
import base64
import itertools
import re
import struct
import shutil
import subprocess
import sys
from tiled import read_export

source, dest = map(Path, sys.argv[1:3])
dest.mkdir(parents=True, exist_ok=True)
rooms = [f"rm{i}" for i in range(1, 29)] + ["rmBoss", "rmBossAfter", "rmCredits"]
groups = ["Walls", "Transitions", "Enemies", "Pickups", "Water", "Breakables", "Vines", "Saves"]

def number(value):
    return format(float(value) / 4, ".10g")

# Each room is small enough to submit individually to the public evaluator.
for name in rooms:
    root = read_export(source / "maps" / (name + ".lua"))
    layers = {layer["name"]: layer for layer in root["layers"]}
    for layer in layers.values():
        if layer.get("draworder") == "topdown":
            layer["objects"].sort(key=lambda obj: obj["y"] + obj["height"])
    fields = [name, number(int(root.get("width")) * 128), number(int(root.get("height")) * 128)]
    for group in groups:
        objects = []
        for obj in layers.get(group, {}).get("objects", []):
            values = [number(obj.get(key, 0)) for key in ("x", "y", "width", "height")]
            props = obj["properties"] or {}
            if group == "Water":
                values.append("#t" if obj.get("type") == "top" else "#f")
            if group == "Saves":
                values.append(str(props["num"]))
            if group == "Walls":
                values.extend("#t" if props.get(side) else "#f"
                              for side in ("up", "down", "left", "right", "dontDraw"))
            if group == "Transitions":
                values += [obj.get("name")] + [number(props[k]) for k in ("spawnX", "spawnY", "relativeX", "relativeY")]
            elif group in ("Pickups", "Enemies"):
                values += [obj.get("type") or obj.get("name") or "egg"]
            if group == "Enemies":
                values.append(props.get("arg", "#f"))
            objects.append("#(" + " ".join(values) + ")")
        fields.append("(" + " ".join(objects) + ")")
    bounds = layers["Room"]["objects"][0]
    fields.append("#(" + " ".join(number(bounds.get(k)) for k in ("x", "y", "width", "height")) + ")")
    # Use the exported layer actually loaded by the published game.
    tiles = [gid for gid, in struct.iter_unpack("<I", base64.b64decode(layers["Main_Tiles"]["data"]))]
    width = int(root.get("width"))
    if len(tiles) != width * int(root.get("height")) or set(tiles) - {0, 1}:
        raise ValueError(f"Unexpected tile layer in {name}")
    runs = []
    for row in range(int(root.get("height"))):
        col = 0
        for gid, group in itertools.groupby(tiles[row * width:(row + 1) * width]):
            length = sum(1 for _ in group)
            if gid:
                runs.append(f"#({col * 32} {row * 32} {length * 32} 32)")
            col += length
    fields.append("(" + " ".join(runs) + ")")
    (dest / (name + ".scm")).write_text("(set! rooms (cons '#(" + " ".join(fields) + ") rooms))\n", encoding="utf-8")

textures = ["environment/bg", "environment/wall", "environment/rockySurface", "newPlayer/newPlayer",
            "enemies/flyerBody", "enemies/spikeBody", "enemies/starfish", "enemies/bossBody",
            "enemies/egg", "environment/vine", "environment/crack", "items/blaster", "items/rocketLauncher",
            "items/spearGun", "items/aquaPack", "items/healthPickup", "enemies/flyerEye", "enemies/bigBossEye",
            "newPlayer2/armBlaster", "newPlayer2/armRocket", "newPlayer2/armSpearLoaded",
            "newPlayer2/body", "newPlayer2/helmet", "newPlayer/jetpack", "newPlayer/aquapack",
            "newPlayer2/arm", "enemies/flyerWing1", "enemies/flyerWing2", "enemies/spikeProj",
            "player/bomb", "newPlayer/spear", "enemies/evilBubble"]
for tex in textures:
    shutil.copyfile(source / "sprites" / (tex + ".png"), dest / (tex.replace("/", "_") + ".png"))
for tex in ["newPlayer2/backArm", "newPlayer2/armSpear", "items/pickup_back", "environment/waterSheet", "environment/breakParticle",
            *[f"fire/fire_{i}" for i in range(1, 6)]]:
    shutil.copyfile(source / "sprites" / (tex + ".png"), dest / (tex.replace("/", "_") + ".png"))
shutil.copyfile(source / "maps/tilesheets/sheet1.png", dest / "tile.png")
for side, transform in [("down", "vflip"), ("right", "transpose=clock"), ("left", "transpose=clock,hflip")]:
    subprocess.run([sys.argv[3], "-nostdin", "-loglevel", "error", "-y", "-i",
                    dest / "environment_rockySurface.png", "-vf", transform,
                    dest / ("surface_" + side + ".png")], check=True)
# Rasterize the static menu at the reference canvas resolution with its original font.
font_dir = source / "fonts/russoone"
def menu_text(name, width, height, size, message):
    draw = (f"drawtext=fontfile=RussoOne-Regular.ttf:text={message}:fontsize={size}:"
            "fontcolor=white:x=(w-text_w)/2:y=(h-text_h)/2")
    subprocess.run([sys.argv[3], "-nostdin", "-loglevel", "error", "-y", "-f", "lavfi",
                    "-i", f"color=black@0:s={width}x{height},format=rgba", "-vf", draw,
                    "-frames:v", "1", str((dest / (name + ".png")).resolve())], cwd=font_dir, check=True)

menu_text("title", 1152, 176, 146, "CAVERN")
for name, caption in [("new_game", "New Game"), ("continue", "Continue")]:
    menu_text(name, 360, 72, 48, caption)
for icon in ["sound", "github"]:
    shutil.copyfile(source / "sprites/ui" / (icon + ".png"), dest / (icon + ".png"))
shutil.copyfile(font_dir / "OFL.txt", dest / "menu-font-LICENSE.txt")
for sound in ["player/laser2", "player/bombShot", "player/spear", "player/playerHurt", "itemGet", "enemies/enemyHurt", "player/explosion", "ui/text", "ui/click", "enemies/helloBoss", "enemies/bossLaser", "enemies/bossDie",
              "enemies/bossExplode", "enemies/starfish", "enemies/spikes", "player/splash"]:
    shutil.copyfile(source / "sounds" / (sound + ".wav"), dest / (Path(sound).name + ".wav"))
for name in ["menu", "cavern", "danger", "boss", "ending", "intro"]:
    subprocess.run([sys.argv[3], "-nostdin", "-loglevel", "error", "-y", "-i", source / "music" / (name + ".ogg"),
                    dest / (name + ".wav")], check=True)
for category in ["sprites", "maps", "music", "sounds"]:
    shutil.copyfile(source / category / "LICENSE.txt", dest / (category + "-LICENSE.txt"))

for family, filename in [("vt323", "VT323-Regular"), ("russoone", "RussoOne-Regular")]:
    shutil.copyfile(source / "fonts" / family / (filename + ".ttf"), dest / (filename + ".ttf"))
shutil.copyfile(source / "fonts/vt323/SIL Open Font License.txt", dest / "intro-font-LICENSE.txt")

# Extract the original messages as data without loading a Lua runtime.
messages = (source / "source/text/messages.lua").read_text(encoding="utf-8")
pages = []
for name, body in re.findall(r"^messages\.(\w+) = \{([^}]+)\}", messages, re.M):
    words = []
    for line in body.splitlines():
        quoted = re.search(r'"(?:[^"\\]|\\.)*"', line)
        if quoted:
            fragment = ast.literal_eval(quoted[0])
            if line.strip().startswith(".."):
                words[-1] += fragment
            else:
                words.append(fragment)
    pages.append("(" + name + " " + " ".join(map(json.dumps, words)) + ")")
(dest / "messages.scm").write_text("(define messages '(" + " ".join(pages) + "))\n", encoding="utf-8")
