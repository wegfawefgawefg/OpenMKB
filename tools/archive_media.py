#!/usr/bin/env python3
"""Keep the pictures, clips and sounds made along the way, for a making-of video later.

Copies from the coordinator's scratchpad and the owner's uploads into one archive on disk 2, deduplicated by
content, so running it again only adds what's new. Numbered frame dumps (a movie's frame000123.png and so on) are
not copied one by one: a folder of them becomes one small mp4 (960 wide), with the folder's sound if there is one.

  tools/archive_media.py               everything
  tools/archive_media.py --skip trailer2 --skip trailer   leave folders still in use
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess

ARCHIVE = os.path.expanduser("~/openmkb-media")
SCRATCH = "(a local file)
UPLOADS = os.path.expanduser("~/.claude/uploads/9b82f8e4-b54a-4492-8340-845cd256e61e")
KINDS = (".png", ".jpg", ".jpeg", ".gif", ".webp", ".mp4", ".webm", ".mkv", ".mov",
         ".flac", ".wav", ".ogg", ".mp3", ".opus", ".m4a", ".aac")
FRAME = re.compile(r"^(frame_?)?\d{3,}\.png$", re.I)
MAX_BYTES = 400 * 1024 * 1024


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


class Archive:
    def __init__(self):
        os.makedirs(ARCHIVE, exist_ok=True)
        self.index_path = os.path.join(ARCHIVE, "index.json")
        self.index = json.load(open(self.index_path)) if os.path.exists(self.index_path) else {}
        self.done_path = os.path.join(ARCHIVE, "encoded.json")
        self.done = set(json.load(open(self.done_path))) if os.path.exists(self.done_path) else set()
        self.added = 0

    def add(self, src, dest_rel):
        try:
            size = os.path.getsize(src)
        except OSError:
            return
        if size == 0 or size > MAX_BYTES:
            return
        digest = sha(src)
        if digest in self.index:
            return
        dest = os.path.join(ARCHIVE, dest_rel)
        base, ext = os.path.splitext(dest)
        n = 1
        while os.path.exists(dest):
            dest = f"{base}.{n}{ext}"
            n += 1
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        shutil.copy2(src, dest)
        self.index[digest] = os.path.relpath(dest, ARCHIVE)
        self.added += 1

    def encode(self, folder, frames, dest_rel):
        """One frame-dump folder as a small mp4: 60 fps, 960 wide, its .wav if there is one."""
        key = os.path.realpath(folder)
        if key in self.done:
            return
        dest = os.path.join(ARCHIVE, dest_rel)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        frames.sort()
        listing = os.path.join(ARCHIVE, ".frames.txt")
        with open(listing, "w") as f:
            for name in frames:
                f.write(f"file '{os.path.join(folder, name)}'\nduration {1 / 60:.6f}\n")
        cmd = ["nice", "-n", "19", "ffmpeg", "-loglevel", "error", "-y", "-threads", "4",
               "-f", "concat", "-safe", "0", "-i", listing]
        wavs = [w for w in os.listdir(folder) if w.lower().endswith(".wav")]
        if wavs:
            cmd += ["-i", os.path.join(folder, wavs[0]), "-c:a", "aac", "-b:a", "128k", "-shortest"]
        cmd += ["-vf", "scale=960:-2,format=yuv420p", "-r", "60", "-c:v", "libx264", "-crf", "28",
                "-preset", "veryfast", dest]
        ok = subprocess.run(cmd).returncode == 0
        if ok and wavs and os.path.getsize(dest) < 20000:  # a near-empty sound.wav cut the clip to nothing
            drop = cmd.index("-c:a") - 2  # the sound's -i, its path, then 5 audio arguments
            cmd = cmd[:drop] + cmd[drop + 7:]
            ok = subprocess.run(cmd).returncode == 0
        if ok:
            self.done.add(key)
            self.added += 1
        os.remove(listing)

    def save(self):
        json.dump(self.index, open(self.index_path, "w"), indent=0)
        json.dump(sorted(self.done), open(self.done_path, "w"), indent=0)


def sweep(archive, root, label, skip):
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = os.path.relpath(dirpath, root)
        if rel_dir.split(os.sep)[0] in skip:
            dirnames[:] = []
            continue
        dirnames[:] = [d for d in dirnames if d not in (".git", "build", "_deps")]
        frames = [f for f in filenames if FRAME.match(f)]
        dumped = len(frames) > 50
        if dumped:
            archive.encode(dirpath, frames, os.path.join(label, rel_dir.replace(os.sep, "_") + ".mp4"))
        for name in filenames:
            if dumped and FRAME.match(name):
                continue
            if name.lower().endswith(KINDS):
                archive.add(os.path.join(dirpath, name), os.path.join(label, rel_dir, name))
        archive.save()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--skip", action="append", default=[], help="top-level scratch folder to leave")
    args = parser.parse_args()
    archive = Archive()
    sweep(archive, SCRATCH, "scratch", set(args.skip))
    if os.path.isdir(UPLOADS):
        sweep(archive, UPLOADS, "owner-uploads", set())
    archive.save()
    print(f"added {archive.added}; archive at {ARCHIVE}")


if __name__ == "__main__":
    main()
