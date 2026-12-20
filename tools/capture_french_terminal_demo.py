#!/usr/bin/env python3
"""Capture the real French extended CLI running inside xterm, with keystroke sound.

The dialogue is produced by the native C engine (never scripted), typed into a
real xterm and recorded with x11grab. A keystroke click track is then synthesised
and muxed in: each key press is timestamped during the session, the moment the
first character appears on screen is detected from the video itself (so the audio
stays in sync regardless of the grabber's start-up latency), and one short click
is mixed per key."""

import array
import errno
import fcntl
import math
import os
from pathlib import Path
import pty
import random
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time
import wave

from PIL import Image, ImageChops


ROOT = Path(__file__).resolve().parents[1]
SCRIPT = "scripts/doctor-extended-fr.eliza"
VIDEO = ROOT / "media" / "eliza-6617-demo-fr.mp4"
POSTER = ROOT / "media" / "eliza-6617-demo-fr.png"
WIDTH, HEIGHT = 1920, 1080
COLUMNS, ROWS = 132, 38

SAMPLE_RATE = 44100
INITIAL_PUMP = 3.5      # quiet lead-in so the first key lands well into the video
PRE_FFMPEG_SLEEP = 1.5  # let the greeting paint before recording starts

# Human-paced typing: a varied per-character cadence, the odd pause between words
# or mid-word hesitation, a beat to reread before hitting Enter, and a short
# "thinking" delay before ELIZA's reply shows. Seeded, so the rhythm is stable.
CHAR_DELAY = (0.075, 0.155)
WORD_PAUSE_PROB, WORD_PAUSE = 0.30, (0.25, 0.70)
MIDWORD_PROB, MIDWORD_PAUSE = 0.06, (0.30, 0.60)
PRE_SUBMIT = (0.30, 0.70)
THINKING = (0.90, 1.60)
READING = (2.40, 3.00)
TYPING_SEED = 6617

# A connected conversation: each line answers ELIZA's previous question, so the
# patient's side reads as a real train of thought rather than a feature list.
# A woman, recent graduate, can't land a job, a hard relationship with her
# parents, worried about her children. It exercises the extended behaviours:
# the enriched job-search handling, belief reflection, family with clean echoes,
# the wish branch, a feminine emotion reflection (ELIZA and patient both
# feminine), the context-aware "why" that quotes the previous turn, thanks and
# apology.
INPUTS = (
    "je cherche du travail depuis mon diplôme",
    "je crois que je n'y arriverai jamais",
    "mes parents ne me soutiennent pas",
    "ma mère me critique sans arrêt",
    "je m'inquiète beaucoup pour mes enfants",
    "je veux leur offrir une vie meilleure",
    "je suis complètement épuisée",
    "pourquoi est-ce si dur pour moi",
    "merci de m'écouter",
    "pardon de me plaindre",
)


def require_programs():
    missing = [name for name in ("Xvfb", "xterm", "ffmpeg", "ffprobe")
               if shutil.which(name) is None]
    if missing:
        raise SystemExit("Missing capture tools: " + ", ".join(missing))
    if not (ROOT / "eliza").is_file():
        raise SystemExit("Build the native CLI first with `make all`.")


# --------------------------------------------------------------------------- #
# The typing session (runs inside xterm as `… --session`).                    #
# --------------------------------------------------------------------------- #

def pump(master, duration):
    deadline = time.monotonic() + duration
    while time.monotonic() < deadline:
        wait = min(0.1, deadline - time.monotonic())
        readable, _, _ = select.select([master], [], [], wait)
        if not readable:
            continue
        try:
            data = os.read(master, 4096)
        except OSError as error:
            if error.errno == errno.EIO:
                return
            raise
        if not data:
            return
        sys.stdout.buffer.write(data)
        sys.stdout.buffer.flush()


def echo(text):
    sys.stdout.buffer.write(text.encode("utf-8"))
    sys.stdout.buffer.flush()


def type_line(master, text, log):
    """Type a line with a human cadence. The terminal's own echo is disabled, so
    we render each character ourselves and only hand the finished line to ELIZA
    on Enter — which lets us insert a pause before the reply appears."""
    for character in text:
        kind = "SP" if character == " " else "KS"
        log.write(f"{kind} {time.time():.6f}\n")
        echo(character)
        delay = random.uniform(*CHAR_DELAY)
        if character == " " and random.random() < WORD_PAUSE_PROB:
            delay += random.uniform(*WORD_PAUSE)        # pause between words
        elif character != " " and random.random() < MIDWORD_PROB:
            delay += random.uniform(*MIDWORD_PAUSE)     # momentary hesitation
        time.sleep(delay)
    time.sleep(random.uniform(*PRE_SUBMIT))             # reread before sending
    log.write(f"EN {time.time():.6f}\n")
    echo("\n")                                          # the Enter key
    os.write(master, (text + "\n").encode("utf-8"))     # hand the line to ELIZA


def run_terminal_session():
    random.seed(TYPING_SEED)
    log_path = os.environ.get("ELIZA_DEMO_LOG")
    log = open(log_path, "w", encoding="utf-8") if log_path else open(os.devnull, "w")

    winsize = struct.pack("HHHH", ROWS, COLUMNS, 0, 0)
    child, master = pty.fork()
    if child == 0:
        fcntl.ioctl(0, termios.TIOCSWINSZ, winsize)
        executable = str(ROOT / "eliza")
        os.execv(executable, [executable, "--script", SCRIPT])

    fcntl.ioctl(master, termios.TIOCSWINSZ, winsize)
    # Disable the terminal's input echo so the typing cadence is fully ours and a
    # pause can sit between Enter and ELIZA's reply.
    attrs = termios.tcgetattr(master)
    attrs[3] &= ~termios.ECHO
    termios.tcsetattr(master, termios.TCSANOW, attrs)
    os.kill(child, signal.SIGWINCH)
    try:
        pump(master, INITIAL_PUMP)
        # Show the slash-command help before the conversation begins.
        type_line(master, "/help", log)
        time.sleep(0.4)                             # commands answer instantly
        pump(master, 5.0)                           # time to read the help block
        for text in INPUTS:
            type_line(master, text, log)
            time.sleep(random.uniform(*THINKING))   # ELIZA pauses before replying
            pump(master, random.uniform(*READING))  # reply + next prompt appear
        type_line(master, "/quit", log)
        time.sleep(random.uniform(*THINKING))
        pump(master, 1.2)
        time.sleep(3.0)
    finally:
        log.close()
        try:
            os.close(master)
        except OSError:
            pass

    _, status = os.waitpid(child, 0)
    return os.waitstatus_to_exitcode(status)


# --------------------------------------------------------------------------- #
# Keystroke audio synthesis.                                                   #
# --------------------------------------------------------------------------- #

def one_click(seed, strong):
    """A short, dry key click: a noise burst plus a damped tone. Parameters are
    randomised per key so the track never sounds like one repeated sample."""
    rnd = random.Random(seed)
    duration = rnd.uniform(0.028, 0.040) if strong else rnd.uniform(0.016, 0.026)
    count = int(SAMPLE_RATE * duration)
    decay = rnd.uniform(0.005, 0.008) if strong else rnd.uniform(0.0028, 0.0050)
    tone_hz = rnd.uniform(700, 1200) if strong else rnd.uniform(1500, 2700)
    amp = rnd.uniform(0.26, 0.38) if strong else rnd.uniform(0.14, 0.26)
    noise_mix = rnd.uniform(0.75, 0.90)  # mostly noise keeps it from sounding tonal
    samples = [0.0] * count
    for i in range(count):
        t = i / SAMPLE_RATE
        env = math.exp(-t / decay)
        noise = rnd.random() * 2.0 - 1.0
        tone = math.sin(2.0 * math.pi * tone_hz * t)
        samples[i] = (noise_mix * noise + (1.0 - noise_mix) * tone) * env * amp
    return samples


def build_click_track(events, anchor_video, duration):
    """Place one click per keystroke on a buffer aligned to video time."""
    total = int(SAMPLE_RATE * (duration + 0.05))
    buffer = [0.0] * total
    first_key = events[0][1]
    for index, (kind, when) in enumerate(events):
        start = int((anchor_video + (when - first_key)) * SAMPLE_RATE)
        if start < 0 or start >= total:
            continue
        click = one_click(index * 2654435761, strong=kind in ("SP", "EN"))
        end = min(total, start + len(click))
        for i in range(start, end):
            buffer[i] += click[i - start]

    data = array.array("h", bytes(2 * total))
    for i, value in enumerate(buffer):
        if value > 1.0:
            value = 1.0
        elif value < -1.0:
            value = -1.0
        data[i] = int(value * 32767.0)
    return data


def write_wav(path, samples):
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        wav.writeframes(samples.tobytes())


# --------------------------------------------------------------------------- #
# Finding the first keystroke in the recorded frames (audio/video sync).       #
# --------------------------------------------------------------------------- #

def detect_first_keystroke(video, work_dir, fps=20, window=4.0):
    frames_dir = work_dir / "frames"
    frames_dir.mkdir(exist_ok=True)
    subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(video),
         "-vf", f"fps={fps}", "-t", str(window), str(frames_dir / "f%04d.png")],
        check=True,
    )
    frames = sorted(frames_dir.glob("f*.png"))
    if not frames:
        raise SystemExit("Could not extract frames to synchronise the audio.")
    ref_index = min(int(0.8 * fps), len(frames) - 1)       # stable greeting
    reference = Image.open(frames[ref_index]).convert("L")
    for index in range(ref_index + max(1, int(0.2 * fps)), len(frames)):
        current = Image.open(frames[index]).convert("L")
        diff = ImageChops.difference(current, reference)
        strong = diff.point(lambda p: 255 if p > 60 else 0).histogram()[255]
        if strong > 150:
            return index / fps
    return None


# --------------------------------------------------------------------------- #
# Display / process plumbing.                                                  #
# --------------------------------------------------------------------------- #

def read_display_number(read_fd, process, timeout=10.0):
    """Read the display number Xvfb reports on its -displayfd pipe. Xvfb writes
    it only once the server is ready, so this also serves as the readiness
    signal — no need to scan the shared X socket directory for a free number."""
    deadline = time.monotonic() + timeout
    buffer = b""
    while b"\n" not in buffer:
        if process.poll() is not None:
            raise SystemExit("Xvfb exited before reporting a display.")
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise SystemExit("Timed out waiting for the Xvfb display.")
        readable, _, _ = select.select([read_fd], [], [], min(0.2, remaining))
        if read_fd in readable:
            chunk = os.read(read_fd, 64)
            if not chunk:
                break
            buffer += chunk
    return int(buffer.strip())


def stop_process(process):
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def capture():
    require_programs()
    VIDEO.parent.mkdir(parents=True, exist_ok=True)

    # A private, unpredictable working directory (created mode 0700) via the
    # tempfile module, rather than a guessable path in a shared, world-writable
    # temporary root.
    work_dir = Path(tempfile.mkdtemp(prefix="eliza-demo-"))
    log_path = work_dir / "keys.log"
    silent = work_dir / "silent.mp4"
    clicks = work_dir / "clicks.wav"
    xvfb = terminal = encoder = None
    read_fd, write_fd = os.pipe()

    try:
        # Let Xvfb pick a free display itself and report it on write_fd.
        xvfb = subprocess.Popen(
            ["Xvfb", "-displayfd", str(write_fd), "-screen", "0",
             f"{WIDTH}x{HEIGHT}x24", "-nolisten", "tcp", "-ac", "-noreset"],
            pass_fds=(write_fd,),
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        os.close(write_fd)
        write_fd = None
        display_number = read_display_number(read_fd, xvfb)
        os.close(read_fd)
        read_fd = None

        display = f":{display_number}.0"
        env = dict(os.environ, DISPLAY=f":{display_number}",
                   ELIZA_DEMO_LOG=str(log_path))

        terminal = subprocess.Popen(
            [
                "xterm", "+sb", "-geometry", f"{COLUMNS}x{ROWS}+70+16",
                "-fa", "DejaVu Sans Mono", "-fs", "16",
                "-bg", "#07110e", "-fg", "#d8e6d9", "-cr", "#9be5a7",
                "-title", "ELIZA 6617 — DOCTOR français étendu",
                "-e", sys.executable, str(Path(__file__).resolve()), "--session",
            ],
            cwd=ROOT, env=env,
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
        )
        time.sleep(PRE_FFMPEG_SLEEP)
        if terminal.poll() is not None:
            details = terminal.stderr.read().decode("utf-8", errors="replace")
            raise SystemExit("xterm failed to start: " + details)

        encoder = subprocess.Popen(
            [
                "ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
                "-f", "x11grab", "-framerate", "30", "-draw_mouse", "0",
                "-video_size", f"{WIDTH}x{HEIGHT}", "-i", display,
                "-an", "-c:v", "libopenh264", "-b:v", "3000k",
                "-maxrate", "4000k", "-bufsize", "6000k",
                "-pix_fmt", "yuv420p", "-movflags", "+faststart",
                str(silent),
            ],
            stdin=subprocess.PIPE,
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
        )
        terminal_status = terminal.wait(timeout=120)
        if terminal_status != 0:
            raise SystemExit(f"Terminal session exited with status {terminal_status}.")

        _, encoder_errors = encoder.communicate(input=b"q\n", timeout=20)
        if encoder.returncode != 0:
            raise SystemExit("FFmpeg capture failed: "
                             + encoder_errors.decode("utf-8", errors="replace"))
        encoder = None
    finally:
        stop_process(terminal)
        stop_process(encoder)
        stop_process(xvfb)
        for fd in (read_fd, write_fd):
            if fd is not None:
                os.close(fd)

    duration = float(subprocess.run(
        ["ffprobe", "-v", "error", "-show_entries", "format=duration",
         "-of", "default=noprint_wrappers=1:nokey=1", str(silent)],
        capture_output=True, text=True, check=True).stdout.strip())

    events = []
    for line in log_path.read_text(encoding="utf-8").splitlines():
        kind, when = line.split()
        events.append((kind, float(when)))
    if not events:
        raise SystemExit("No keystrokes were logged; cannot build the audio.")

    anchor = detect_first_keystroke(silent, work_dir)
    if anchor is None:
        # Fall back to the typing schedule's expected lead-in.
        anchor = INITIAL_PUMP - PRE_FFMPEG_SLEEP
        print(f"warning: first keystroke not detected; using fallback anchor {anchor:.2f}s")
    else:
        print(f"first keystroke detected at {anchor:.2f}s of video")

    write_wav(clicks, build_click_track(events, anchor, duration))

    subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
         "-i", str(silent), "-i", str(clicks),
         "-c:v", "copy", "-c:a", "aac", "-b:a", "128k", "-shortest",
         "-movflags", "+faststart", str(VIDEO)],
        check=True,
    )
    subprocess.run(
        ["ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
         "-sseof", "-1", "-i", str(VIDEO), "-frames:v", "1", str(POSTER)],
        check=True, stdout=subprocess.DEVNULL,
    )
    shutil.rmtree(work_dir, ignore_errors=True)

    print(f"Captured actual xterm session: {VIDEO.relative_to(ROOT)}")
    print(f"Extracted preview frame: {POSTER.relative_to(ROOT)}")


def main():
    if len(sys.argv) == 2 and sys.argv[1] == "--session":
        raise SystemExit(run_terminal_session())
    if len(sys.argv) != 1:
        raise SystemExit("Usage: capture_french_terminal_demo.py")
    capture()


if __name__ == "__main__":
    main()
