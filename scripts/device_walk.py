#!/usr/bin/env python3
"""Drive a connected X4 over USB serial: inject buttons, capture screenshots.

Host-side counterpart to the firmware serial command handler in src/main.cpp:

  CMD:PING           -> PONG
  CMD:SLEEP          -> SLEEP_OK                    (enters production deep sleep)
  CMD:BTN:<NAME>[:<heldMs>] -> BTN_OK:<NAME> | BTN_ERR:<payload> (injects logical button; heldMs 0..10000)
  CMD:SCREENSHOT     -> SCREENSHOT_START:<n> + raw 1bpp framebuffer + SCREENSHOT_END
  CMD:HEAPPROF       -> HEAPPROF:<json>            (free/largest/min/total + block counts)
  CMD:TRMNL_STATUS   -> TRMNL_STATUS:<json>        (non-secret status + durable evidence)
  CMD:TRMNL_RENDER_TEST -> TRMNL_RENDER_TEST:<json> (production pinned-image render diagnostic)
  CMD:TRMNL_VERIFY:n -> TRMNL_VERIFY_OK:<target>    (arm bounded evidence rendezvous)

Together these allow simulator-style interaction runs on real hardware:
press a button, wait for the e-ink refresh, pull the framebuffer as a PNG,
and scan the serial log for errors — all over a single USB cable.

Usage:
  uv run python scripts/device_walk.py ping
  uv run python scripts/device_walk.py shot home.png
  uv run python scripts/device_walk.py press CONFIRM DOWN CONFIRM
  uv run python scripts/device_walk.py hold BACK 1200
  uv run python scripts/device_walk.py wificred "MySSID" "MyPassword"
  uv run python scripts/device_walk.py heapprof
  uv run python scripts/device_walk.py run scripts/walks/example.walk --outdir runs/smoke

Walk file DSL (one command per line, '#' starts a comment):
  press <BTN> [settle_sec]             inject a short press (default settle 2.0s)
  hold <BTN> <held_ms> [settle_sec]    inject one-frame press/release with a claimed duration (0..10000ms)
  activity [name]                      query current activity; fail if name is given and differs
  wait-activity <name> [sec]           poll CMD:ACTIVITY until name matches
  go-home [timeout_sec]                BACK until activity is Home (state-aware, not BACK×N)
  goto Home|Settings|FileTransfer|Opds jump via CMD:GOTO
  settings <json>                      apply the same settings payload as POST /api/settings
  deep-sleep                           enter the production deep-sleep path
  shot <name>                          capture screenshot to NNN-<name>.png in outdir
  heap <label>                         sample heap state into heap.csv (free/largest/blocks)
  sleep <seconds>
  expect <timeout_sec> <regex>         wait until a serial log line matches regex

Buttons: BACK CONFIRM LEFT RIGHT UP DOWN PAGEBACK PAGEFWD
`hold` does not hold a button across loop iterations, so sustained-hold behavior
such as accelerating page-turn repeat is not reproducible by this harness.
"""

import argparse
import glob
import json
import re
import sys
import time
from pathlib import Path

import serial

try:
    from PIL import Image
except ImportError:  # PNG decode degrades to raw dump
    Image = None

BAUD = 115200
FRAME_W, FRAME_H = 800, 480  # raw framebuffer is landscape; rotate for portrait
DEFAULT_SETTLE_S = 2.0  # e-ink refresh + render time after a button press
ERROR_MARKERS = ("[ERR]", "Guru Meditation", "abort()", "Backtrace:", "panic'ed")
RESET_MARKERS = ("rst:0x", "rst:0x3", "Rebooting...", "Guru Meditation")
BUTTONS = ("BACK", "CONFIRM", "LEFT", "RIGHT", "UP", "DOWN", "PAGEBACK", "PAGEFWD")
MAX_HELD_MS = 10000
GOTO_TARGETS = ("Home", "Settings", "FileTransfer", "Opds")


def autodetect_port() -> str:
    candidates = sorted(glob.glob("/dev/ttyACM*") + glob.glob("/dev/ttyUSB*"))
    if not candidates:
        sys.exit("No serial device found (/dev/ttyACM*, /dev/ttyUSB*). Is the X4 plugged in?")
    return candidates[0]


class DeviceLink:
    """Sequential request/response link that tees all log traffic to a file."""

    def __init__(self, port: str, log_path: Path | None):
        self.ser = serial.Serial(port, BAUD, timeout=0.1)
        self.log_file = open(log_path, "a", encoding="utf-8") if log_path else None
        self.errors: list[str] = []
        self.resets: list[str] = []
        self.usb_flaps: list[str] = []

    def close(self):
        self.ser.close()
        if self.log_file:
            self.log_file.close()

    def _record(self, line: str):
        if self.log_file:
            self.log_file.write(line + "\n")
            self.log_file.flush()
        if any(marker in line for marker in ERROR_MARKERS):
            self.errors.append(line)
            print(f"  !! {line}", file=sys.stderr)
        if any(marker in line for marker in RESET_MARKERS):
            self.resets.append(line)
            print(f"  !! reset {line}", file=sys.stderr)

    def _read_raw(self) -> bytes:
        try:
            return self.ser.readline()
        except serial.SerialException as exc:
            self.usb_flaps.append(str(exc))
            print(f"  !! usb {exc}", file=sys.stderr)
            return b""

    def read_line(self, timeout_s: float) -> str | None:
        """Read one text line, recording it; None on timeout."""
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            raw = self._read_raw()
            if not raw:
                continue
            line = raw.decode("utf-8", errors="replace").strip()
            if line:
                self._record(line)
                return line
        return None

    def drain(self, duration_s: float = 0.0):
        """Consume pending log lines (recording them) for duration_s."""
        deadline = time.monotonic() + duration_s
        while True:
            raw = self._read_raw()
            if raw:
                line = raw.decode("utf-8", errors="replace").strip()
                if line:
                    self._record(line)
            elif time.monotonic() >= deadline:
                return

    def command(self, cmd: str, expect: re.Pattern, timeout_s: float = 5.0) -> str:
        """Send CMD:<cmd> and wait for a line matching expect (logging the rest)."""
        self.ser.write(f"CMD:{cmd}\n".encode())
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            line = self.read_line(deadline - time.monotonic())
            if line and expect.search(line):
                return line
        raise TimeoutError(f"No response matching {expect.pattern!r} to CMD:{cmd}")

    def ping(self):
        self.command("PING", re.compile(r"^PONG$"))

    def activity(self) -> tuple[str, int]:
        line = self.command("ACTIVITY", re.compile(r"^ACTIVITY:"), timeout_s=20.0)
        payload = line.split(":", 1)[1]
        name, _, stack_part = payload.partition(" stack=")
        stack = int(stack_part) if stack_part else 0
        return name, stack

    def wait_activity(self, expected: str | tuple[str, ...], timeout_s: float) -> str:
        names = (expected,) if isinstance(expected, str) else expected
        deadline = time.monotonic() + timeout_s
        last = ""
        while time.monotonic() < deadline:
            try:
                last, _ = self.activity()
            except TimeoutError:
                self.drain(min(2.0, max(0.1, deadline - time.monotonic())))
                continue
            if last in names:
                return last
            self.drain(0.4)
        raise TimeoutError(f"Activity stayed {last!r}, expected one of {names!r}")

    def go_home(self, timeout_s: float = 60.0):
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            try:
                name, _ = self.activity()
            except TimeoutError:
                self.drain(2.0)
                continue
            if name == "Home":
                return
            self.press("BACK", settle_s=4.0)
        name, stack = self.activity()
        raise TimeoutError(f"Still in {name!r} stack={stack} after {timeout_s}s of BACK")

    def goto(self, dest: str, settle_s: float = 2.5):
        if dest not in GOTO_TARGETS:
            raise ValueError(f"Unknown goto {dest!r}; expected one of {GOTO_TARGETS}")
        line = self.command(f"GOTO:{dest}", re.compile(r"^GOTO_(OK|ERR):"), timeout_s=20.0)
        if line.startswith("GOTO_ERR"):
            raise RuntimeError(f"Firmware rejected goto {dest}: {line}")
        self.drain(settle_s)

    def terminus_status(self) -> dict:
        line = self.command("TRMNL_STATUS", re.compile(r"^TRMNL_STATUS:"), timeout_s=10.0)
        return json.loads(line.split(":", 1)[1])

    def terminus_render_test(self) -> dict:
        line = self.command("TRMNL_RENDER_TEST", re.compile(r"^TRMNL_RENDER_TEST:"), timeout_s=90.0)
        return json.loads(line.split(":", 1)[1])

    def arm_terminus_verification(self, cycles: int) -> int:
        line = self.command(
            f"TRMNL_VERIFY:{cycles}", re.compile(r"^TRMNL_VERIFY_(OK|ERR):"), timeout_s=10.0
        )
        if line.startswith("TRMNL_VERIFY_ERR"):
            raise RuntimeError(f"Firmware rejected Terminus verification rendezvous: {line}")
        return int(line.rsplit(":", 1)[1])

    def heap_profile(self) -> dict:
        line = self.command("HEAPPROF", re.compile(r"^HEAPPROF:"), timeout_s=25.0)
        return json.loads(line.split(":", 1)[1])

    def apply_settings(self, payload: str):
        line = self.command("SETTINGS:" + payload, re.compile(r"^SETTINGS_(OK|ERR):"), timeout_s=10.0)
        if line.startswith("SETTINGS_ERR"):
            raise RuntimeError(f"Firmware rejected settings update: {line}")

    def deep_sleep(self):
        self.command("SLEEP", re.compile(r"^SLEEP_OK$"))

    def press(self, button: str, settle_s: float = DEFAULT_SETTLE_S, held_ms: int | None = None):
        button = button.upper()
        if button not in BUTTONS:
            raise ValueError(f"Unknown button {button!r}; expected one of {BUTTONS}")
        if held_ms is not None and not 0 <= held_ms <= MAX_HELD_MS:
            raise ValueError(f"held_ms must be between 0 and {MAX_HELD_MS}")
        payload = button if held_ms is None else f"{button}:{held_ms}"
        line = self.command(f"BTN:{payload}", re.compile(rf"^BTN_(OK|ERR):(?:{button}|{re.escape(payload)})$"))
        if line.startswith("BTN_ERR"):
            raise RuntimeError(f"Firmware rejected button activation {payload}")
        self.drain(settle_s)

    def screenshot(self, out_path: Path):
        self.ser.write(b"CMD:SCREENSHOT\n")
        # Wait for the size header, recording interleaved log lines.
        deadline = time.monotonic() + 10.0
        size = None
        while time.monotonic() < deadline:
            line = self.read_line(deadline - time.monotonic())
            if line and line.startswith("SCREENSHOT_START:"):
                size = int(line.split(":", 1)[1])
                break
        if size is None:
            raise TimeoutError("No SCREENSHOT_START header from device")

        data = b""
        deadline = time.monotonic() + 15.0
        while len(data) < size and time.monotonic() < deadline:
            chunk = self.ser.read(size - len(data))
            if chunk:
                data += chunk
        if len(data) != size:
            raise TimeoutError(f"Framebuffer truncated: {len(data)}/{size} bytes")
        self.read_line(2.0)  # consume SCREENSHOT_END

        out_path.parent.mkdir(parents=True, exist_ok=True)
        if Image and size == FRAME_W * FRAME_H // 8:
            img = Image.frombytes("1", (FRAME_W, FRAME_H), data)
            img = img.transpose(Image.ROTATE_270)
            img.save(out_path)
        else:
            out_path = out_path.with_suffix(".raw")
            out_path.write_bytes(data)
        print(f"  saved {out_path}")

    def set_wifi_credential(self, ssid: str, password: str):
        line = self.command(f"WIFICRED:{ssid}\t{password}", re.compile(r"^WIFICRED_(OK|ERR):"), timeout_s=10.0)
        if line.startswith("WIFICRED_ERR"):
            raise RuntimeError(f"Firmware rejected credential update: {line}")

    def expect_log(self, pattern: str, timeout_s: float) -> str:
        regex = re.compile(pattern)
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            line = self.read_line(deadline - time.monotonic())
            if line and regex.search(line):
                return line
        raise TimeoutError(f"No log line matching {pattern!r} within {timeout_s}s")


def run_walk(link: DeviceLink, walk_path: Path, outdir: Path) -> int:
    steps = []
    for lineno, raw in enumerate(walk_path.read_text().splitlines(), start=1):
        text = raw.split("#", 1)[0].strip()
        if text:
            steps.append((lineno, text.split()))

    shot_index = 0
    # Heap samples are appended as they are taken rather than written at the end, so
    # a walk that crashes the device still leaves the samples that led up to it.
    heap_csv = outdir / "heap.csv"
    heap_rows = 0
    for lineno, parts in steps:
        verb, args = parts[0].lower(), parts[1:]
        print(f"[{walk_path.name}:{lineno}] {verb} {' '.join(args)}")
        if verb == "heap":
            label = args[0] if args else f"sample{heap_rows}"
            snap = link.heap_profile()
            if heap_rows == 0:
                outdir.mkdir(parents=True, exist_ok=True)
                heap_csv.write_text("label,t_ms,free,largest,min_free,total,free_blocks,alloc_blocks\n")
            with heap_csv.open("a", encoding="utf-8") as fh:
                fh.write(
                    f"{label},{snap['t']},{snap['free']},{snap['largest']},{snap['min_free']},"
                    f"{snap['total']},{snap['free_blocks']},{snap['alloc_blocks']}\n"
                )
            heap_rows += 1
            # frag% is the headline number: how much of free heap is unreachable to a
            # single allocation. 100% would mean the largest block is zero.
            frag = 100.0 * (1.0 - snap["largest"] / snap["free"]) if snap["free"] else 0.0
            print(
                f"  heap[{label}] free={snap['free']} largest={snap['largest']} "
                f"frag={frag:.0f}% blocks={snap['free_blocks']}free/{snap['alloc_blocks']}alloc"
            )
        elif verb == "press":
            settle = float(args[1]) if len(args) > 1 else DEFAULT_SETTLE_S
            link.press(args[0], settle)
        elif verb == "hold":
            settle = float(args[2]) if len(args) > 2 else DEFAULT_SETTLE_S
            link.press(args[0], settle, int(args[1]))
        elif verb == "activity":
            name, stack = link.activity()
            print(f"  activity {name} stack={stack}")
            if args and name != args[0]:
                sys.exit(f"{walk_path}:{lineno}: expected activity {args[0]!r}, got {name!r}")
        elif verb == "wait-activity":
            expected = args[0]
            timeout_s = float(args[1]) if len(args) > 1 else 30.0
            name = link.wait_activity(expected, timeout_s)
            print(f"  activity {name}")
        elif verb == "go-home":
            timeout_s = float(args[0]) if args else 45.0
            link.go_home(timeout_s)
            name, stack = link.activity()
            print(f"  activity {name} stack={stack}")
        elif verb == "goto":
            dest = args[0]
            settle = float(args[1]) if len(args) > 1 else 2.5
            link.goto(dest, settle)
            name, stack = link.activity()
            print(f"  activity {name} stack={stack}")
        elif verb == "settings":
            link.apply_settings(" ".join(args))
        elif verb == "deep-sleep":
            link.deep_sleep()
        elif verb == "shot":
            shot_index += 1
            link.screenshot(outdir / f"{shot_index:03d}-{args[0]}.png")
        elif verb == "sleep":
            link.drain(float(args[0]))
        elif verb == "expect":
            link.expect_log(" ".join(args[1:]), float(args[0]))
        else:
            sys.exit(f"{walk_path}:{lineno}: unknown verb {verb!r}")

    print(f"\nWalk complete: {shot_index} screenshots in {outdir}")
    failed = False
    if link.resets:
        print(f"{len(link.resets)} unexpected reset line(s):", file=sys.stderr)
        for line in link.resets:
            print(f"  {line}", file=sys.stderr)
        failed = True
    if link.usb_flaps:
        print(f"{len(link.usb_flaps)} USB passthrough flap(s) (not counted as device resets):", file=sys.stderr)
        for line in link.usb_flaps:
            print(f"  {line}", file=sys.stderr)
    if link.errors:
        print(f"{len(link.errors)} error line(s) seen on serial:", file=sys.stderr)
        for err in link.errors:
            print(f"  {err}", file=sys.stderr)
        failed = True
    if failed:
        return 1
    print("No error markers or unexpected resets in serial log.")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", help="serial port (default: autodetect)")
    sub = parser.add_subparsers(dest="action", required=True)

    sub.add_parser("ping", help="check the firmware responds to commands")

    p_shot = sub.add_parser("shot", help="capture one screenshot")
    p_shot.add_argument("output", type=Path)

    p_press = sub.add_parser("press", help="inject one or more button presses")
    p_press.add_argument("buttons", nargs="+", metavar="BTN")
    p_press.add_argument("--settle", type=float, default=DEFAULT_SETTLE_S)

    p_hold = sub.add_parser("hold", help="inject one button activation with an explicit held duration")
    p_hold.add_argument("button", metavar="BTN")
    p_hold.add_argument("held_ms", type=int)
    p_hold.add_argument("--settle", type=float, default=DEFAULT_SETTLE_S)

    p_cred = sub.add_parser("wificred", help="set or update a saved WiFi credential")
    p_cred.add_argument("ssid")
    p_cred.add_argument("password")

    p_settings = sub.add_parser("settings", help="apply a JSON settings payload")
    p_settings.add_argument("json")

    sub.add_parser("deep-sleep", help="enter the production deep-sleep path")
    sub.add_parser("heapprof", help="print one on-demand heap snapshot as JSON")
    sub.add_parser("trmnl-status", help="read non-secret Terminus status and durable refresh evidence")
    sub.add_parser("trmnl-render-test", help="run the production pinned-image render diagnostic")

    p_run = sub.add_parser("run", help="execute a walk file")
    p_run.add_argument("walk", type=Path)
    p_run.add_argument("--outdir", type=Path, default=Path("runs/walk"))

    args = parser.parse_args()
    port = args.port or autodetect_port()

    outdir = getattr(args, "outdir", Path("."))
    log_path = outdir / "serial.log" if args.action == "run" else None
    if log_path:
        outdir.mkdir(parents=True, exist_ok=True)

    link = DeviceLink(port, log_path)
    try:
        link.drain(0.3)  # flush boot/backlog noise
        if args.action == "ping":
            link.ping()
            print("PONG — device is responding")
            return 0
        if args.action == "shot":
            link.screenshot(args.output)
            return 0
        if args.action == "press":
            for btn in args.buttons:
                print(f"press {btn}")
                link.press(btn, args.settle)
            return 0
        if args.action == "hold":
            print(f"hold {args.button} {args.held_ms}ms")
            link.press(args.button, args.settle, args.held_ms)
            return 0
        if args.action == "wificred":
            link.set_wifi_credential(args.ssid, args.password)
            print(f"Credential for {args.ssid!r} saved on device")
            return 0
        if args.action == "settings":
            link.apply_settings(args.json)
            print("Settings applied")
            return 0
        if args.action == "deep-sleep":
            link.deep_sleep()
            print("Deep sleep requested")
            return 0
        if args.action == "heapprof":
            print(json.dumps(link.heap_profile(), indent=2, sort_keys=True))
            return 0
        if args.action == "trmnl-status":
            print(json.dumps(link.terminus_status(), indent=2, sort_keys=True))
            return 0
        if args.action == "trmnl-render-test":
            print(json.dumps(link.terminus_render_test(), indent=2, sort_keys=True))
            return 0
        if args.action == "run":
            link.ping()
            return run_walk(link, args.walk, args.outdir)
        return 2
    finally:
        link.close()


if __name__ == "__main__":
    sys.exit(main())
