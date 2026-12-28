#!/usr/bin/env python3
"""Opens the window of the plugin in the mini host under Xvfb and uses it with mouse and keyboard.

    gui_test.py <clap_gui_test> <bluesglow.clap> [name of a test ...]      (needs Xvfb, xdotool)

With clap_gui_test.exe it opens the Windows version under Wine (one test after the other, about 2 minutes for a few).

The plugin writes down what it draws (BLUESGLOW_GUI_LOG): the place and name of everything that can be clicked,
every text with its box, and the values. The tests click by these names, so they do not depend on the design,
and compare the boxes with each other: no text on another one, none cut off, none on a knob.
"""
import concurrent.futures
import os
import shutil
import signal
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
WIDTH, HEIGHT = 1200, 792
PAGES = ["guitar", "pedals", "amp", "cabinet", "studio"]
LEGACY = {"engine", "circuit", "doubler_mix", "doubler_width", "classic_level", "ts_mode"}   # only in projects of older versions
PLACES = {"order_wah", "order_comp", "order_fuzz", "order_ts", "order_horse", "order_boost", "order_vibe", "order_echo",
          "order_treble", "order_radio", "order_breaker", "order_octave"}   # pedals are dragged
MOVED = {"boost_pos"}   # the switch PRE / POST of older projects: such a pedal stands where it is heard, and can be moved like any other
PATIENCE = 40.0   # s: slow computers
WINE = False      # the Windows version


class Trouble(Exception):
    pass


class Picture:
    """one picture of the window, as it was written down"""

    def __init__(self, path):
        self.zones, self.texts, self.values, self.ranges = {}, [], {}, {}
        self.missing, self.preset, self.modified, self.message, self.tip = 0, "", False, "", ""
        self.gliding = False   # pedals are on their way to other places
        self.presses, self.pressed_after = 0, 0   # of the mouse: how many, and the ms between the last two
        self.drawn = 0         # pictures of the amp at work, page "Inside the Amp"
        self.wires = []        # of the page "Inside the Amp": x, y and the way to the other end
        with open(path, encoding="utf-8") as f:
            for line in f:
                p = line.rstrip("\n").split("\t")
                if p[0] == "zone":
                    self.zones[p[1]] = dict(box=[float(v) for v in p[2:6]], param=None if p[6] == "-" else p[6], kind=p[7])
                elif p[0] == "text":
                    self.texts.append((p[1], [float(v) for v in p[2:6]], [float(v) for v in p[6:10]]))
                elif p[0] == "value":
                    self.values[p[1]] = float(p[2])
                    self.ranges[p[1]] = tuple(float(v) for v in p[3:6])
                elif p[0] == "wire":
                    self.wires.append([float(v) for v in p[1:5]])
                elif p[0] == "presses":
                    self.presses, self.pressed_after = int(p[1]), int(p[2])
                elif p[0] == "drawn":
                    self.drawn = int(p[1])
                elif p[0] == "gliding":
                    self.gliding = True
                elif p[0] == "missing pictures":
                    self.missing = int(p[1])
                elif p[0] == "preset":
                    self.preset, self.modified = p[1], p[2] == "modified"
                elif p[0] == "message":
                    self.message = p[1]
                elif p[0] == "tip":
                    self.tip = p[1]


class Window:
    """the plugin in the mini host, on a screen of its own"""

    def __init__(self, state=None, scale=1.0, signal="tone", presets=None, load=True):
        self.tmp = tempfile.mkdtemp(prefix="bluesglow-gui-")
        self.pressed = 0   # so many presses of the mouse the window has to have seen
        self.state = state or os.path.join(self.tmp, "state")
        self.scale = scale
        self.log = os.path.join(self.tmp, "log")
        self.presets = presets or os.path.join(self.tmp, "presets")   # not the presets of the user
        os.makedirs(self.presets, exist_ok=True)
        read, write = os.pipe()
        # -noreset: otherwise it starts anew whenever the last window is closed, and the next one may find no display
        self.server = subprocess.Popen(["Xvfb", "-noreset", "-displayfd", str(write), "-screen", "0", "2400x1600x24"], pass_fds=[write],
                                       stderr=subprocess.DEVNULL)
        os.close(write)
        with os.fdopen(read) as f:
            number = f.readline().strip()
        self.stop = os.path.join(self.tmp, "stop")
        own = dict(DISPLAY=":" + number, BLUESGLOW_GUI_LOG=self.log, BLUESGLOW_PRESET_DIR=self.presets, BLUESGLOW_GUI_STOP=self.stop)
        self.env = dict(os.environ, **own)
        start = [HOST, CLAP, "600", str(scale), signal, self.state]
        if WINE:   # it is only reliable in a clean environment; its current drive is Z:, so it finds the files
            start.insert(0, "wine")
            own.update({k: os.environ[k] for k in ("HOME", "WINEPREFIX") if k in os.environ}, PATH="/usr/bin:/bin", WINEDEBUG="-all", LANG="C.UTF-8", LC_ALL="C.UTF-8")
        self.output = open(os.path.join(self.tmp, "host"), "w+", encoding="utf-8")
        self.host = subprocess.Popen(start, env=own if WINE else self.env, stdout=self.output, stderr=subprocess.STDOUT)
        self.hangs = False

    def __enter__(self):
        try:
            self.wait(lambda: "READY" in self.said(), "the window")
            self.wait(lambda: os.path.exists(self.log), "the first picture")
            if WINE:   # there is no window manager that would give it the keyboard
                self.do("search", "--name", "Bluesglow GUI test", "windowfocus")
            self.settled()
        except Trouble:
            self.__exit__(None, None, None)
            raise
        return self

    def __exit__(self, *unused):
        try:
            self.close()
        finally:
            self.server.terminate()
            self.server.wait()
            self.output.close()
            shutil.rmtree(self.tmp, ignore_errors=True)

    def close(self):
        """closes the window and saves the project"""
        if self.host.poll() is None:
            if WINE:
                open(self.stop, "w").close()
            else:
                self.host.terminate()
            try:
                self.host.wait(60)
            except subprocess.TimeoutExpired:
                self.host.kill()
                self.host.wait()
                self.hangs = True
        if self.hangs:
            raise Trouble("the host does not end")
        if self.host.returncode != 0:
            raise Trouble(f"the host ended with {self.host.returncode}: {self.said()[-800:]}")

    def said(self):
        with open(os.path.join(self.tmp, "host"), encoding="utf-8", errors="replace") as f:
            return f.read()

    def wait(self, true, what):
        until = time.monotonic() + PATIENCE
        while not true():
            if time.monotonic() > until:
                raise Trouble("waited in vain for " + what)
            if self.host.poll() is not None:
                raise Trouble(f"the host ended while waiting for {what}: {self.said()[-800:]}")
            time.sleep(0.02)

    def picture(self):
        return Picture(self.log)

    def until(self, true, what):
        """waits until this is true for the picture"""
        self.wait(lambda: true(self.picture()), what)
        return self.picture()

    def settled(self, quiet=0.25):
        """waits until the window has seen every click and nothing changes any more"""
        until = time.monotonic() + PATIENCE
        while time.monotonic() < until:
            before = os.stat(self.log).st_mtime_ns
            time.sleep(quiet)
            if os.stat(self.log).st_mtime_ns == before:
                p = self.picture()
                if not p.gliding and p.presses >= self.pressed:   # on a busy computer there may be a pause in between
                    return p
        raise Trouble("the picture does not settle")

    def keyboard(self):
        """the window that gets the keys"""
        return subprocess.run(["xdotool", "getwindowfocus"], env=self.env, check=True, capture_output=True, text=True).stdout.strip()

    def do(self, *command):
        subprocess.run(["xdotool", *(str(c) for c in command)], env=self.env, check=True)

    def at(self, name, fx=0.5, fy=0.5):
        # a pedal that still glides would be somewhere else when the click comes
        zones = self.until(lambda p: name in p.zones and not p.gliding, name).zones
        x, y, w, h = zones[name]["box"]
        return round((x + fx * w) * self.scale), round((y + fy * h) * self.scale)

    def move(self, name, fx=0.5, fy=0.5):
        self.do("mousemove", *self.at(name, fx, fy))
        time.sleep(0.03)

    def click(self, name, fx=0.5, fy=0.5, then=None):
        """then: true for the picture after it"""
        self.move(name, fx, fy)
        self.pressed = self.picture().presses + 1
        self.do("click", 1)
        return self.until(then, "what follows a click on " + name) if then else self.settled(0.12)

    def away(self):
        self.do("mousemove", 2, 2)
        time.sleep(0.05)

    def drag(self, name, dx, dy, shift=False, at=(0.5, 0.5)):
        x, y = self.at(name, *at)
        self.pressed = self.picture().presses + 1
        steps = ["mousemove", x, y, "sleep", 0.03, "mousedown", 1, "sleep", 0.03]
        for k in (0.5, 1.0):
            steps += ["mousemove", round(min(max(x + k * dx * self.scale, 0), 2399)), round(min(max(y + k * dy * self.scale, 0), 1599)), "sleep", 0.03]
        steps += ["mouseup", 1, "sleep", 0.03]
        if shift:
            self.do("keydown", "shift")
        self.do(*steps)
        if shift:
            self.do("keyup", "shift")

    def wheel(self, name, notches):
        self.move(name)
        self.do("click", "--repeat", abs(notches), "--delay", 30, 4 if notches > 0 else 5)

    def twice(self, name):
        self.move(name)
        self.do("click", "--repeat", 2, "--delay", 60, 1)

    def page(self, name):
        self.click("page." + name, 0.5, 0.92, then=lambda p: any(n.startswith(PAGE_SIGNS[name]) for n in p.zones))


PAGE_SIGNS = {"guitar": "gate.learn", "pedals": ("pedal.", "shelf."), "amp": "drawer.springs", "cabinet": "ir.load", "studio": "eq_80"}


# ---------------------------------------------------------------- the project
def keys(path):
    """the names and values of a saved project, in their order"""
    with open(path, "rb") as f:
        parts = f.read().split(b"\0")
    return [p.decode("utf-8", "replace") for p in parts]


def saved(path):
    p = keys(path)
    state, values = {}, {}
    at = p.index("__dpf_state_begin__") + 1
    while p[at] != "__dpf_state_end__":
        state[p[at]] = p[at + 1]
        at += 2
    at = p.index("__dpf_parameters_begin__") + 1
    while p[at] != "__dpf_parameters_end__":
        values[p[at]] = float(p[at + 1])
        at += 2
    return state, values


def bytes_of(path):
    with open(path, "rb") as f:
        return f.read()


def project(path, values, state=None):
    """a project with these values"""
    out = ["__dpf_program__", "0", "__dpf_state_begin__"]
    for k, v in (state or {}).items():
        out += [k, v]
    out += ["__dpf_state_end__", "__dpf_parameters_begin__"]
    for k, v in values.items():
        out += [k, repr(v)]
    out += ["__dpf_parameters_end__"]
    with open(path, "wb") as f:
        f.write(b"\0".join(p.encode() for p in out) + b"\0")


# ---------------------------------------------------------------- what is wrong with a picture
def overlap(a, b, less=0.0):
    return (min(a[0] + a[2], b[0] + b[2]) - max(a[0], b[0]) > less) and (min(a[1] + a[3], b[1] + b[3]) - max(a[1], b[1]) > less)


def faults(p, where):
    bad = []

    def fault(text):
        bad.append(f"{where}: {text}")

    if p.missing:
        fault(f"{p.missing} pictures are missing")
    shown = []
    for text, box, clip in p.texts:
        x, y, w, h = box
        if not text.strip() or not overlap(box, clip):
            continue   # scrolled away
        inside = [max(x, clip[0]), max(y, clip[1])]
        inside += [min(x + w, clip[0] + clip[2]) - inside[0], min(y + h, clip[1] + clip[3]) - inside[1]]
        lists = clip[2] < WIDTH and clip[3] < 560   # texts of a list may be cut off above and below
        if inside[2] < w - 0.6 or (inside[3] < h - 0.6 and not lists):
            fault(f"'{text}' is cut off")
        if x < 2 or y < 2 or x + w > WIDTH - 2 or y + h > HEIGHT - 2:
            fault(f"'{text}' leaves the window")
        if h < 8.3:
            fault(f"'{text}' is too small ({h:.1f})")
        shown.append((text, inside))
    for i, (text, box) in enumerate(shown):
        for other, box2 in shown[:i]:
            if overlap(box, box2, 0.3):
                fault(f"'{text}' and '{other}' overlap")
        middle = (box[0] + 0.5 * box[2], box[1] + 0.5 * box[3])
        for name, z in p.zones.items():
            zx, zy, zw, zh = z["box"]
            if z["kind"] == "wall":
                continue
            if z["kind"] == "round":   # knobs and footswitches: the zone is a little larger than what one sees
                r = 0.5 * zw - 3.0
                dx = max(abs(middle[0] - zx - 0.5 * zw) - 0.5 * box[2], 0.0)
                dy = max(abs(middle[1] - zy - 0.5 * zh) - 0.5 * box[3], 0.0)
                # (the small knobs on the page "Inside the Amp" carry their letter)
                if dx * dx + dy * dy < r * r and not (name.startswith("inside.") and len(text) <= 2):
                    fault(f"'{text}' lies on {name}")
            elif z["param"] and overlap(box, z["box"], 0.3):   # on the wah and in displays: all of it
                if not (box[0] > zx + 2 and box[1] > zy + 2 and box[0] + box[2] < zx + zw - 2 and box[1] + box[3] < zy + zh - 2):
                    fault(f"'{text}' lies on {name}")
            elif zh <= 60 and zx < middle[0] < zx + zw and zy < middle[1] < zy + zh and (box[0] < zx + 2 or box[0] + box[2] > zx + zw - 2):
                fault(f"'{text}' does not fit into {name}")
    turned = [(n, z["box"]) for n, z in p.zones.items() if z["param"] or n in p.values]
    for i, (name, a) in enumerate(turned):
        for other, b in turned[:i]:
            if overlap(a, b, 3.0):
                fault(f"{name} and {other} overlap")
    return bad


# ---------------------------------------------------------------- tests
TESTS = {}


def test(f):
    TESTS[f.__name__] = f
    return f


def expect(true, what):
    if not true:
        raise Trouble(what)


@test
def busy_window():
    """a double click counts when the hand was fast enough, also while the window is busy; two slow clicks never do; undo at once"""
    with Window() as w:
        start = w.picture().values["treble"]
        w.drag("treble", 0, -40)
        turned = w.until(lambda p: p.values["treble"] > start + 1, "the turned knob").values["treble"]

        def clicks(pause, before):
            """two clicks, and the window does nothing from shortly before the second (or the first) one until long after it"""
            w.move("treble")
            presses = w.settled().presses
            if before:
                w.host.send_signal(signal.SIGSTOP)
            hand = subprocess.Popen(["xdotool", "click", "1", "sleep", str(pause), "click", "1"], env=w.env)
            try:
                if not before:
                    time.sleep(0.6 * pause)
                    w.host.send_signal(signal.SIGSTOP)
                expect(hand.wait(20) == 0, "xdotool")
                time.sleep(0.6)
            finally:
                w.host.send_signal(signal.SIGCONT)
            w.until(lambda p: p.presses == presses + 2, "both clicks")
            p = w.settled()
            return p.values["treble"], p.pressed_after

        got, after = clicks(0.8, True)
        expect(after >= 800 and got == turned, f"two slow clicks, {after} ms apart, set {turned} to {got}")
        for k in range(8):   # a busy computer may hold up the hand, too: then it was no double click
            got, after = clicks(0.15, False)
            fast = after < 350
            expect(got == (start if fast else turned), f"two clicks {after} ms apart leave {got}, before {turned}, at first {start}")
            if fast:
                break
        expect(fast, f"the hand is never fast enough: {after} ms")

    with Window() as w:   # the first change of all, and undo before the window has shown it
        start = w.picture().values["treble"]
        x, y = w.at("undo")
        w.host.send_signal(signal.SIGSTOP)
        try:
            w.drag("treble", 0, -40)
            w.do("mousemove", x, y, "sleep", 0.03, "click", 1)
        finally:
            w.host.send_signal(signal.SIGCONT)
        p = w.until(lambda p: p.message.startswith("Undone"), "undo right after the first change")
        expect(p.values["treble"] == start, f"undo leaves {p.values['treble']} instead of {start}")


@test
def project_and_preset():
    """a preset is chosen, saved with the project, and is still there; opening the window changes nothing, except once in an older project"""
    d = tempfile.mkdtemp(prefix="bluesglow-gui-")
    try:
        a, b, c = (os.path.join(d, k) for k in "abc")
        with Window(a) as w:
            first = w.picture().preset
            second = w.click("preset.next", then=lambda p: p.preset != first).preset
            name = w.click("preset.next", then=lambda p: p.preset not in (first, second)).preset
            w.close()
        state, values = saved(a)
        expect(state["preset"] == "factory/" + name, f"{name} was chosen, saved is {state['preset']}")

        shutil.copy(a, b)
        with Window(b) as w:
            expect(w.picture().preset == name and not w.picture().modified, "the preset is not shown after opening the project")
            time.sleep(1.0)
            w.close()
            expect("state loaded: yes" in w.said(), "the project was not loaded")
        expect(bytes_of(a) == bytes_of(b), "opening the window changes the project")

        # this sound in A, the next preset in B, back to A
        shutil.copy(a, c)
        with Window(c) as w:
            w.click("slot=1")
            other = w.click("preset.next", then=lambda p: p.preset != name).preset
            w.click("slot=0", then=lambda p: p.preset == name)
            w.close()
        s2, v2 = saved(c)
        expect(s2["compare"].startswith("active=A\n") and f"preset=factory/{other}\n" in s2["compare"] and s2["preset"] == "factory/" + name,
               "A and B are not both in the project")
        expect(len(values) > 100 and values == v2, "back to A does not bring back every setting: "
               + ", ".join(k for k in values if values[k] != v2.get(k)))
        shutil.copy(c, b)
        with Window(b) as w:
            time.sleep(1.0)
            w.close()
        expect(bytes_of(b) == bytes_of(c), "opening the window changes a project with A and B")

        # projects from before 9.0 and from 9.0 to 12.x, whose knobs have other scales. The window turns the knobs to where
        # they stand on those of today, once for good
        for scales in (1, 2):
            old = bytes_of(a).replace(b"\0engine\x002\0", b"\0engine\x00%d\0" % min(scales, 2)).replace(b"\0circuit\x003\0", b"\0circuit\x00%d\0" % scales)
            expect(old != bytes_of(a), "no scales in the project")
            with open(b, "wb") as f:
                f.write(old)
            with Window(b) as w:
                w.until(lambda p: p.values["bass"] != values["bass"], "the bass on its new scale")
                w.close()
            now = saved(b)[1]
            expect(now["engine"] == 2 and now["circuit"] == 3, f"opening a project of the scales {scales} does not bring those of today")
            moved = [k for k in values if k not in LEGACY and values[k] != now[k]]
            expect({"bass", "master"} & set(moved) and len(moved) < 20, f"other knobs than expected have moved: {moved}")
            shutil.copy(b, c)
            with Window(c) as w:
                time.sleep(1.0)
                w.close()
            expect(bytes_of(b) == bytes_of(c), "the second time the window changes the project again")
        return f"{name}, B: {other}"
    finally:
        shutil.rmtree(d, ignore_errors=True)


@test
def two_amps():
    """Carbon and Steel side by side: the switches of one, the filters of the other"""
    with Window() as w:
        w.click("amps")
        w.click("amp_model=5", then=lambda p: p.values["amp_model"] == 5)
        w.click("drawer.dual")
        w.click("ampb_on", then=lambda p: p.values["ampb_on"] == 1)
        while w.picture().values["ampb_model"] != 4:
            before = w.picture().values["ampb_model"]
            w.click("ampb_model.previous", then=lambda p: p.values["ampb_model"] != before)
        w.click("low_filter=0", then=lambda p: p.values["low_filter"] == 0)
        w.click("high_filter=5", then=lambda p: p.values["high_filter"] == 5)
        w.click("drawer.close")
        for name in ("mid_switch", "deep_switch"):
            before = w.picture().values[name]
            w.click(name, then=lambda p: p.values[name] != before)
        w.close()
        v = saved(w.state)[1]
        got = [int(v[k]) for k in ("amp_model", "ampb_on", "ampb_model", "mid_switch", "deep_switch", "low_filter", "high_filter")]
        expect(got == [5, 1, 4, 1, 1, 0, 5], f"saved: {got}")


@test
def typing():
    """the name arrives although the keyboard belongs to the host, and the host gets it back"""
    with Window() as w:
        host = w.keyboard()
        back = lambda: w.wait(lambda: w.keyboard() == host, "the host to get the keyboard back")   # may take a moment on a busy computer
        w.do("key", "a")
        w.click("save", then=lambda p: "name" in p.zones)
        time.sleep(0.5)
        w.do("type", "--delay", 60, "Late Night")
        w.do("key", "Return")
        w.until(lambda p: p.preset == "Late Night", "the saved preset")
        back()
        time.sleep(0.2)
        w.do("key", "b")
        w.click("save", then=lambda p: "name" in p.zones)
        time.sleep(0.5)
        w.click("name")
        w.do("type", "--delay", 60, "er")
        w.do("key", "Return")
        w.until(lambda p: p.preset == "Late Nighter", "the second preset")
        files = sorted(f for f in os.listdir(w.presets) if f.endswith(".bfpreset"))
        expect(files == ["Late Night.bfpreset", "Late Nighter.bfpreset"], f"saved: {files}")

        # the search: words in any order, the arrows go through what was found, Escape gives the keys back
        w.click("preset", 0.4, then=lambda p: "search" in p.zones)
        w.click("search")
        time.sleep(0.5)
        w.do("type", "--delay", 60, "NIGHT late")
        w.until(lambda p: sum(1 for z in p.zones if z.startswith("preset.") and z.count(".") == 1 and z[7:].isdigit()) == 2, "the two presets that fit")
        w.do("key", "Down")
        w.until(lambda p: p.preset == "Late Night", "the next preset found")
        w.do("key", "Escape")
        back()
        time.sleep(0.3)
        w.do("key", "c")
        # DELETE asks once
        mine = [z for z in w.picture().zones if z.startswith("preset.") and z.endswith(".delete")]
        if not mine:
            w.move(sorted(z for z in w.picture().zones if z[7:].isdigit())[0])
            mine = [z for z in w.settled().zones if z.endswith(".delete")]
        expect(mine, "no DELETE for the own presets")
        w.click(mine[0])
        expect(len([f for f in os.listdir(w.presets) if f.endswith(".bfpreset")]) == 2, "deleted without a question")
        w.click(mine[0])
        w.wait(lambda: len([f for f in os.listdir(w.presets) if f.endswith(".bfpreset")]) == 1, "the preset to be deleted")
        w.close()
        keys = [line.split()[2] for line in w.said().splitlines() if line.startswith("HOST KEY")]
        expect(keys == ["a", "b", "c"], f"keys of the host: {keys}")


@test
def favourites():
    """stars next to the name and in the browser, which stays open; the arrows go through the favourites"""
    with Window() as w:
        first = w.picture().preset
        w.click("preset.star")
        w.click("preset", 0.4, then=lambda p: "search" in p.zones)
        w.settled()
        other = "preset.5"
        w.click(other + ".star")
        w.click("show.Favourites", then=lambda p: other in p.zones and "preset.1" not in p.zones)
        name = w.click(other, then=lambda p: p.preset != first).preset
        expect("search" in w.picture().zones, "the browser closes at the first click")
        w.click("dialog.close", then=lambda p: "search" not in p.zones)
        for want in (first, name, first):
            w.click("preset.next", then=lambda p: p.preset == want)
        with open(os.path.join(w.presets, "settings.txt"), encoding="utf-8") as f:
            stars = [line.strip()[10:] for line in f if line.startswith("favourite=")]
        expect(stars == ["factory/" + first, "factory/" + name], f"stored: {stars}")
        w.close()
        expect(saved(w.state)[0]["preset"] == "factory/" + first, "the wrong preset is in the project")


@test
def interface_level():
    """INTERFACE is remembered for a new project, others keep theirs"""
    d = tempfile.mkdtemp(prefix="bluesglow-gui-")
    try:
        a, new, old = (os.path.join(d, k) for k in ("a", "new", "old"))
        presets = os.path.join(d, "presets")
        with Window(a, presets=os.path.join(d, "none")) as w:   # a project without it
            w.close()
        before = bytes_of(a)
        with Window(presets=presets) as w:
            w.page("guitar")
            w.wheel("interface_level", 10)
            w.settled(0.8)
            w.close()
            level = saved(w.state)[1]["interface_level"]
        expect(level > 5, f"the wheel sets {level}")
        with open(os.path.join(presets, "settings.txt"), encoding="utf-8") as f:
            kept = [float(line.split("=")[1]) for line in f if line.startswith("interface_level=")]
        expect(len(kept) == 1 and abs(kept[0] - level) < 0.01, f"remembered: {kept}")
        shutil.copy(os.path.join(HERE, "projects", "6.3.0.state"), old)
        for path, want in ((new, kept[0]), (a, 0.0), (old, 0.0)):
            with Window(path, presets=presets) as w:
                time.sleep(1.2)
                w.close()
            got = saved(path)[1]["interface_level"]
            expect(abs(got - want) < 1e-3, f"{os.path.basename(path)}: {got} instead of {want}")
        expect(bytes_of(a) == before, "the existing project was changed")
        return f"{level:g} dBu"
    finally:
        shutil.rmtree(d, ignore_errors=True)


@test
def first_start():
    """a new user is shown the way to INTERFACE, until they have set it or do not want it"""
    d = tempfile.mkdtemp(prefix="bluesglow-gui-")
    card = lambda p: "interface.card" in p.zones
    try:
        done = []
        for answer in ("interface.without", "interface.set"):
            presets = os.path.join(d, answer)
            with Window(presets=presets) as w:
                w.until(card, "the card")
                w.away()
                found = faults(w.settled(), "with the card")
                w.click("drawer.springs", then=lambda p: "drawer.close" in p.zones and not card(p))
                w.click("drawer.close", then=card)
                w.click(answer, then=lambda p: not card(p))
                if answer == "interface.set":
                    w.until(lambda p: "interface_level" in p.zones, "the page with the knob")
                    w.away()
                    found += faults(w.settled(), "the way to the knob")
                    w.wheel("interface_level", 5)
                    w.until(lambda p: p.values["interface_level"] > 1, "the value")
                    w.page("amp")
                expect(not card(w.settled()), "the card comes again")
                expect(not found, "\n      ".join(found))
            with Window(presets=presets) as w:
                time.sleep(1.2)
                p = w.settled()
                expect(not card(p), f"a new project asks again after {answer}")
                done.append(p.values["interface_level"])
        expect(done[0] == 0 and done[1] > 1, f"INTERFACE of the next project: {done}")
    finally:
        shutil.rmtree(d, ignore_errors=True)


@test
def undo_and_mouse():
    """undo and redo of a knob, a wheel, a switch and a preset; double click, Shift, A/B apart"""
    with Window() as w:
        start = w.picture()
        t = start.values["treble"]
        w.drag("treble", 0, -40)
        turned = w.until(lambda p: p.values["treble"] > t + 1, "the turned knob").values["treble"]
        w.drag("treble", 0, 40, shift=True)
        fine = w.settled().values["treble"]
        expect(0.05 < turned - fine < 0.5, f"with Shift from {turned} to {fine}")
        w.wheel("bass", 3)
        bass = w.settled(0.9).values["bass"]
        expect(bass > start.values["bass"], "the wheel does nothing")
        w.click("bright", then=lambda p: p.values["bright"] != start.values["bright"])
        name = w.click("preset.next", then=lambda p: p.preset != start.preset).preset
        for step, true in ((4, lambda p: p.preset == start.preset and p.modified and p.values["bright"] != start.values["bright"]),
                           (3, lambda p: p.values["bright"] == start.values["bright"] and p.values["bass"] == bass),
                           (2, lambda p: p.values["bass"] == start.values["bass"] and p.values["treble"] == fine),
                           (1, lambda p: p.values["treble"] == turned)):
            w.click("undo", then=true)
        last = w.click("undo", then=lambda p: p.values["treble"] == t)
        expect(last.values == start.values and not last.modified, "undo does not lead back to the start")
        expect("undo" not in w.settled().zones or not w.click("undo").message.startswith("Nothing"), "undo without a step")
        for _ in range(5):
            w.click("redo")
        end = w.until(lambda p: p.preset == name, "redo of the preset")
        expect(not end.modified, "redo does not lead to the preset")
        w.click("slot=1")
        expect(w.picture().values == end.values, "B does not start as a copy of A")
        w.drag("treble", 0, -30)
        w.until(lambda p: p.modified, "a change in B")
        w.click("undo", then=lambda p: not p.modified)
        w.click("slot=0")
        w.click("undo", then=lambda p: p.preset == start.preset)
        w.drag("presence", 0, -50)
        w.settled()
        w.twice("presence")
        w.until(lambda p: p.values["presence"] == p.ranges["presence"][2], "the default value after a double click")


USUAL = ["wah", "comp", "boost", "fuzz", "ts", "horse", "vibe", "echo"]
PEDALS = ["wah", "comp", "fuzz", "ts", "horse", "boost", "vibe", "echo", "treble", "radio", "breaker", "octave"]
DRIVE = {"fuzz", "ts", "horse", "breaker", "octave"}
SHELF = ["wah", "comp", "boost", "treble", "radio", "ts", "horse", "breaker", "fuzz", "octave", "vibe", "echo"]   # by type


def places(p, where):
    """the pedals as one sees them: on the board (two rows), on the shelf or in the signal chain"""
    at = {n[len(where) + 1:-3]: z["box"] for n, z in p.zones.items() if n.startswith(where + ".") and n[len(where) + 1:-3] in PEDALS}
    return sorted(at, key=lambda n: (at[n][1] > 400, at[n][0]))


def order(p):
    """the pedals as the engine has them"""
    return order_of(p.values)


def order_of(v):
    place = lambda n: v.get("order_" + n, 16)   # 16: on the shelf
    if v.get("order_boost", 0) >= 0.5:
        return sorted((n for n in PEDALS if place(n) < 15.5), key=place)
    others = sorted((n for n in USUAL if n != "boost" and v.get("order_" + n, 9) < 15.5), key=lambda n: v.get("order_" + n, 9))   # Pre or Post
    drives = [i for i, n in enumerate(others) if n in DRIVE]
    others.insert(drives[0] if v["boost_pos"] < 0.5 else drives[-1] + 1, "boost")
    return others


def grip(p, name):
    """a point of a pedal on the board without a control"""
    x, y, w, h = p.zones[f"pedal.{name}_on"]["box"]
    others = [z["box"] for n, z in p.zones.items() if not n.startswith("pedal.") and not n.startswith("page.")]
    for fy in (0.55, 0.45, 0.65, 0.95, 0.04):
        for fx in (0.5, 0.3, 0.7, 0.1, 0.9):
            px, py = x + fx * w, y + fy * h
            if not any(b[0] - 3 < px < b[0] + b[2] + 3 and b[1] - 3 < py < b[1] + b[3] + 3 for b in others):
                return fx, fy
    raise Trouble(f"nothing to take the pedal {name} at")


def bring(w, zone, x, y, name=None):
    """takes a pedal and puts it down with its middle at this point of the page"""
    p = w.settled()
    b = p.zones[zone]["box"]
    fx, fy = grip(p, name) if name else (0.85, 0.5)   # on the shelf by its name: it comes to the mouse
    w.drag(zone, x - b[0] - fx * b[2], y - b[1] - fy * b[3], at=(fx, fy))


def swap(w, name, other):
    """from the shelf onto a full board, in place of another one"""
    p = w.settled()
    want = [name if n == other else n for n in order(p)]
    x, y, width, height = p.zones[f"pedal.{other}_on"]["box"]
    bring(w, f"shelf.{name}_on", x + 0.5 * width, y + 0.5 * height)
    w.until(lambda q: order(q) == want and places(q, "pedal") == want and places(q, "chain") == want, f"{name} in place of {other}")
    w.away()
    return w.settled()


def put_away(w, name):
    p = w.settled()
    want = [n for n in order(p) if n != name]
    bring(w, f"pedal.{name}_on", 600, HEIGHT - 25, name)
    w.until(lambda q: order(q) == want and places(q, "pedal") == want and places(q, "chain") == want and name in places(q, "shelf"), f"{name} on the shelf")
    w.away()
    return w.settled()


@test
def shelf():
    """pedals from the shelf onto the board and back: in place of another one, into a gap, by a click; full, empty, undo, saved and found again"""
    with Window() as w:
        w.page("pedals")
        found = []
        p = w.settled()
        expect(order(p) == USUAL and places(p, "shelf") == ["treble", "radio", "breaker", "octave"], f"a new project has {places(p, 'shelf')} on the shelf")
        # by a click on a full board: the last one that is off makes room
        w.click("shelf.treble_on", then=lambda q: order(q) == ["treble"] + USUAL[:-1] and q.values["treble_on"] == 1)
        w.away()
        found += faults(w.settled(), "treble booster by a click")
        w.click("undo", then=lambda q: order(q) == USUAL and q.values["treble_on"] == 0)
        for n in USUAL:
            w.click(f"{n}_on", then=lambda q: q.values[f"{n}_on"] == 1)
        w.click("shelf.treble_on", then=lambda q: "full" in q.message)
        expect(order(w.settled()) == USUAL, "a click changes a full board with nothing but pedals that are on")
        w.away()
        found += faults(w.settled(), "with the message")
        for n in USUAL:
            w.click(f"{n}_on", then=lambda q: q.values[f"{n}_on"] == 0)
        p = swap(w, "treble", "fuzz")
        expect(places(p, "shelf") == ["radio", "breaker", "fuzz", "octave"], f"on the shelf: {places(p, 'shelf')}")
        found += faults(p, "treble booster on the board")
        swapped = order(p)
        w.click("undo", then=lambda q: order(q) == USUAL)
        w.click("redo", then=lambda q: order(q) == swapped)
        found += faults(swap(w, "radio", "wah"), "both boosters on the board")
        # carried in the signal chain a pedal does not fall off
        before = order(w.settled())
        b = p.zones["chain.vibe_on"]["box"]
        w.drag("chain.vibe_on", 0, HEIGHT - 30 - b[1], at=(0.5, 0.4))
        p = w.settled()
        expect(sorted(order(p)) == sorted(before), "a pedal falls out of the signal chain")
        # one after the other onto the shelf, each step looks tidy; the switch of a pedal stays as it is
        w.click("treble_on", then=lambda q: q.values["treble_on"] == 1)
        for name in ("vibe", "comp", "treble", "boost", "echo", "horse", "radio", "ts"):
            p = put_away(w, name)
            found += faults(p, f"{len(order(p))} on the board")
        expect(p.values["treble_on"] == 1 and order(p) == [] and places(p, "shelf") == SHELF, f"the board is not empty, or the shelf not sorted: {places(p, 'shelf')}")
        # by a click: at their usual places, and on
        for name, want in (("horse", ["horse"]), ("treble", ["treble", "horse"]), ("fuzz", ["treble", "fuzz", "horse"]), ("wah", ["treble", "wah", "fuzz", "horse"])):
            w.click(f"shelf.{name}_on", then=lambda q: order(q) == want and q.values[f"{name}_on"] == 1)
        # to the end, where the second row begins with the fifth pedal, and then the board is mixed up
        bring(w, "shelf.radio_on", 780, 580)
        w.until(lambda q: order(q) == want + ["radio"], "the radio boost at the end")
        w.click("order.usual", then=lambda q: order(q) == ["treble", "radio", "wah", "fuzz", "horse"] and "order.usual" not in q.zones)
        w.click("undo", then=lambda q: order(q) == want + ["radio"])
        w.away()
        found += faults(w.settled(), "five on the board")
        expect(not found, "\n      ".join(found))
        w.close()
        got = saved(w.state)[1]
        expect(order_of(got) == want + ["radio"], "the board is not in the project")
        again = os.path.join(w.tmp, "again")
        shutil.copy(w.state, again)
        before = bytes_of(again)
        with Window(again) as w2:
            w2.page("pedals")
            p = w2.settled()
            expect(places(p, "pedal") == want + ["radio"] and len(places(p, "shelf")) == len(PEDALS) - 5, f"after opening the project: {places(p, 'pedal')}")
            w2.close()
        expect(bytes_of(again) == before, "opening the window changes the project")


@test
def pins():
    """the corners of a pedal: away with it, or it stays with every preset, also in the next project"""
    with Window() as w:
        w.page("pedals")
        found = []
        p = w.settled()
        x, y, width, height = p.zones["pedal.comp_on"]["box"]
        w.move("pedal.comp_on", *grip(p, "comp"))
        w.until(lambda q: "away.comp_on" in q.zones and "pin.comp_on" in q.zones, "the corners of the compressor")
        found += faults(w.settled(), "with the corners")
        w.click("away.comp_on", then=lambda q: "comp" not in order(q) and "comp" in places(q, "shelf"))
        w.click("undo", then=lambda q: order(q) == USUAL)
        p = w.settled()
        w.move("pedal.wah_on", *grip(p, "wah"))
        w.until(lambda q: "pin.wah_on" in q.zones, "the pin of the wah")
        w.click("pin.wah_on", then=lambda q: "Stays" in q.message)
        w.away()
        found += faults(w.settled(), "a pedal that stays")
        name = p.preset
        w.click("preset.next", then=lambda q: q.preset != name and "wah" in order(q))
        p = w.settled()
        used = [n for n in PEDALS if p.values[f"{n}_on"] == 1]
        expect(sorted(order(p)) == sorted(set(used) | {"wah"}), f"after a preset with {used} the board holds {order(p)}")
        found += faults(p, "a preset with its own pedals")
        w.move("pedal.wah_on", *grip(p, "wah"))
        w.click("pin.wah_on", then=lambda q: "presets that use it" in q.message)
        w.click("preset.next", then=lambda q: q.preset != p.preset)
        p = w.settled()
        expect(("wah" in order(p)) == (p.values["wah_on"] == 1), "the wah stays without its pin")
        expect(not found, "\n      ".join(found))


@test
def pedalboard():
    """pedals are carried to other places, on the board and in the signal chain; undo, USUAL ORDER, saved and found again"""
    with Window() as w:
        def carry(name, to, where):
            """to the place of another one"""
            zone, target = f"{where}.{name}_on", f"{where}.{to}_on"
            p = w.settled()
            a, b = p.zones[zone]["box"], p.zones[target]["box"]
            want = order(p)
            place = want.index(to)
            want.remove(name)
            want.insert(place, name)
            shift = (b[0] + 0.5 * b[2] - a[0] - 0.5 * a[2], b[1] - a[1])
            w.drag(zone, *shift, at=grip(p, name) if where == "pedal" else (0.5, 0.4))
            p = w.until(lambda q: order(q) == want, f"{name} at the place of {to}: {want}")
            # the others glide to their places, on a busy computer with a pause in between
            w.until(lambda q: places(q, "chain") == want, f"{want} in the chain")
            if where == "pedal":
                w.until(lambda q: places(q, "pedal") == want, f"{want} on the board")
            return w.settled()

        start = w.picture()
        expect(order(start) == USUAL and places(start, "chain") == USUAL, f"the order of a new project: {order(start)}")
        w.page("pedals")
        found = []
        for name, to in (("wah", "echo"), ("echo", "comp"), ("fuzz", "ts"), ("boost", "vibe")):
            carry(name, to, "pedal")
            w.away()
            found += faults(w.settled(), f"{name} at the place of {to}")
        expect("order.usual" in w.picture().zones, "no way back to the usual order")
        moved = order(w.picture())
        for _ in range(4):
            w.click("undo")
        expect(order(w.settled()) == USUAL and "order.usual" not in w.picture().zones, "undo does not lead back")
        for _ in range(4):
            w.click("redo")
        expect(order(w.settled()) == moved, "redo does not bring the order back")
        w.click("order.usual", then=lambda p: order(p) == USUAL)
        w.click("undo", then=lambda p: order(p) == moved)

        # in the chain, on another page; a click there switches the pedal and moves nothing
        w.page("cabinet")
        for name, to in (("vibe", moved[0]), (moved[0], moved[-1])):
            carry(name, to, "chain")
        moved = order(w.picture())
        for name in USUAL:
            on = w.picture().values[name + "_on"]
            w.click(f"chain.{name}_on", 0.5, 0.4, then=lambda p: p.values[name + "_on"] != on)
        expect(order(w.settled()) == moved, "a click moves a pedal")
        expect("ir.load" in w.picture().zones, "a click on a pedal leaves the page")
        # carried around and back again
        x, y = w.at("chain.fuzz_on", 0.5, 0.4)
        w.do("mousemove", x, y, "mousedown", 1, "mousemove", x + 150, y, "sleep", 0.2, "mousemove", x, y, "sleep", 0.2, "mouseup", 1)
        expect(order(w.settled()) == moved, "a pedal that was brought back is somewhere else")
        # a preset brings its own pedals, undo brings back one's own
        name = w.picture().preset
        w.click("preset.next", then=lambda p: p.preset != name and sorted(order(p)) == sorted(n for n in PEDALS if p.values[n + "_on"] == 1))
        w.click("undo", then=lambda p: order(p) == moved)
        expect(not found, "\n      ".join(found))
        w.close()
        got = saved(w.state)[1]
        expect(order_of(got) == moved, "the order is not in the project")
        again = os.path.join(w.tmp, "again")
        shutil.copy(w.state, again)
        before = bytes_of(again)
        with Window(again) as w2:
            w2.page("pedals")
            p = w2.settled()
            expect(places(p, "pedal") == moved and places(p, "chain") == moved, f"after opening the project: {places(p, 'pedal')}")
            w2.close()
        expect(bytes_of(again) == before, "opening the window changes the project")

    # projects of older versions with BOOST in front of the drive pedals and behind them
    d = tempfile.mkdtemp(prefix="bluesglow-gui-")
    try:
        old = os.path.join(d, "old")
        values = {k: v for k, v in got.items() if k not in PLACES}
        for pos, want in ((0.0, USUAL), (1.0, ["wah", "comp", "fuzz", "ts", "horse", "boost", "vibe", "echo"])):
            values["boost_pos"] = pos
            project(old, values)
            with Window(old) as w:
                w.page("pedals")
                p = w.settled()
                expect(places(p, "pedal") == want and places(p, "chain") == want, f"an older project shows {places(p, 'pedal')}")
                w.drag("pedal.echo_on", -p.zones["pedal.echo_on"]["box"][0], -272, at=grip(p, "echo"))
                p = w.until(lambda q: q.values["order_boost"] > 0, "the pedal")
                expect(order(p) == ["echo"] + want[:-1], f"moved in an older project: {order(p)}")
    finally:
        shutil.rmtree(d, ignore_errors=True)


@test
def wheel_in_the_chain():
    """the wheel over the amp and the cabinet in the signal chain, on another page: next one, name of it, one step for undo"""
    amps = ["Blackface '65", "Tweed '57", "Gold ODS", "Brit '62", "Steel '79", "Carbon '06", "Texas '64", "Stack '70"]
    cabinets = [1, 2, 6, 8, 3, 4, 7]   # those with a sound of their own, as the gallery shows them
    names = ["1x12 Open Back", "2x12 Open Back", "2x12 Oval Back", "1x15 Open Back", "4x10 Tweed", "1x12 Closed", "4x12 Closed"]
    with Window() as w:
        w.page("pedals")
        start = w.picture().values
        found = []
        a = int(start["amp_model"])
        for d, notches in ((1, -1), (2, -1), (1, 1)):   # down: the next one
            w.wheel("page.amp", notches)
            p = w.until(lambda q: q.values["amp_model"] == (a + d) % len(amps), f"amp {(a + d) % len(amps)}")
            expect(p.tip.startswith(amps[(a + d) % len(amps)]) and "Wheel" in p.tip, f"the tip says '{p.tip}'")
            found += faults(p, "wheel over the amp")
        expect("wah_mode=0" in w.picture().zones, "the wheel leaves the page")
        at = cabinets.index(int(start["cabinet"]))
        for i in range(1, len(cabinets) + 1):   # once around, without Off and the empty User IR
            want = cabinets[(at + i) % len(cabinets)]
            w.wheel("page.cabinet", -1)
            p = w.until(lambda q: q.values["cabinet"] == want, f"cabinet {want}")
            expect(p.tip.startswith(names[cabinets.index(want)]) and "Wheel" in p.tip, f"the tip says '{p.tip}'")
            found += faults(p, f"wheel over the cabinet, {want}")
        # Undo. Notches less than 0.6 s apart are one step: here in one go, as on a busy computer the turns above may be
        # further apart than that
        time.sleep(1.0)
        w.wheel("page.amp", -3)
        w.until(lambda q: q.values["amp_model"] == (a + 4) % len(amps), "three notches")
        time.sleep(1.0)   # the next turn is a step of its own
        w.wheel("page.cabinet", 2)
        w.until(lambda q: q.values["cabinet"] == cabinets[at - 2], "two notches back")
        w.click("undo", then=lambda q: q.values["cabinet"] == start["cabinet"])
        expect(w.picture().values["amp_model"] == (a + 4) % len(amps), "undo of the cabinet changes the amp")
        w.click("undo", then=lambda q: q.values["amp_model"] == (a + 1) % len(amps))
        expect(w.picture().values["cabinet"] == start["cabinet"], "undo of the amp changes the cabinet")
        for _ in range(3 + len(cabinets)):   # and the turns above, at most one step each
            if w.settled().values["amp_model"] != a:
                w.click("undo")
        others = {k for k, v in w.settled().values.items() if v != start[k]}
        expect(not others, f"the wheel has changed {others}")
        w.click("page.amp", 0.5, 0.5, then=lambda q: "drawer.springs" in q.zones)   # a click still leads to the page
        w.click("page.cabinet", 0.5, 0.5, then=lambda q: "ir.load" in q.zones)
        expect(not found, "\n      ".join(found))
        w.close()


@test
def cabinet_of_the_amp():
    """WITH ITS CABINET: off at first; an amp brings its cabinet, in one step for undo; the wheel as well; Off and User IR stay; it is remembered"""
    own = {0: 1, 1: 3, 2: 4, 3: 7, 4: 2, 5: 6, 6: 8, 7: 7}
    folder = tempfile.mkdtemp(prefix="bluesglow-gui-")

    def choose(w, m):
        w.click("amps", then=lambda p: "dialog" in p.zones)
        return w.click(f"amp_model={m}", then=lambda p: p.values["amp_model"] == m and "dialog" not in p.zones)
    try:
        with Window(presets=folder) as w:
            start = w.picture().values
            expect(choose(w, 7).values["cabinet"] == start["cabinet"], "the cabinet changes although the switch is off")
            w.click("undo", then=lambda p: p.values["amp_model"] == start["amp_model"])
            w.click("amps")
            w.click("cabinet_follows")
            w.away()
            found = faults(w.settled(), "the gallery with the switch on")
            w.click("dialog.close", then=lambda p: "dialog" not in p.zones)
            for m, c in own.items():
                got = choose(w, m).values["cabinet"]
                expect(got == c, f"amp {m} brings cabinet {got}, not {c}")
            w.click("undo", then=lambda p: p.values["amp_model"] == 6 and p.values["cabinet"] == 8)
            w.click("redo", then=lambda p: p.values["amp_model"] == 7 and p.values["cabinet"] == 7)
            time.sleep(1.0)
            w.wheel("page.amp", -2)   # round to the first ones
            w.until(lambda p: p.values["amp_model"] == 1 and p.values["cabinet"] == 3, "the wheel with the cabinet")
            w.click("undo", then=lambda p: p.values["amp_model"] == 7 and p.values["cabinet"] == 7)
            w.page("cabinet")
            for c in (0, 5):
                w.click("cabinets", then=lambda p: "dialog" in p.zones)
                w.click(f"cabinet={c}", then=lambda p: p.values["cabinet"] == c and "dialog" not in p.zones)
                w.page("amp")
                expect(choose(w, 2 + c).values["cabinet"] == c, f"cabinet {c} does not stay")
                w.click("amps")
                w.away()
                found += faults(w.settled(), f"the gallery with cabinet {c}")
                w.click("dialog.close", then=lambda p: "dialog" not in p.zones)
                w.page("cabinet")
            expect(not found, "\n      ".join(found))
        with Window(presets=folder) as w:
            expect(choose(w, 6).values["cabinet"] == 8, "the next project has forgotten the switch")
    finally:
        shutil.rmtree(folder, ignore_errors=True)


@test
def inside_the_amp():
    """INSIDE: every amp with all of its parts, live values that fit, the knobs in the circuit, two amps, and back"""
    texts = lambda p: [t for t, _, _ in p.texts]
    parts = {0: 2, 1: 3, 2: 4, 3: 3, 4: 4, 5: 2, 6: 2, 7: 4}        # tubes of the preamp
    shapes = {0: [4], 1: [], 2: [15], 3: [], 4: [6], 5: [4, 15], 6: [4], 7: []}   # a stage more, drivers, a filter of its own
    bias = {0: -39.4, 1: -45.8, 2: -46.8, 3: -45.8, 4: -52.1, 5: -50.5, 6: -49.8, 7: -41.6}

    def bias_of(p):
        """the value below the word"""
        t = texts(p)
        found = [value for word, value in zip(t, t[1:]) if word == "Bias" and value.endswith(" V")]
        return float(found[0].replace("\u2212", "-").split()[0]) if found else None

    def drawing(p, where):
        """parts keep away from each other, and every wire has a way of its own from one part to the other"""
        bad = []
        boxes = {n: z["box"] for n, z in p.zones.items() if n.startswith("part.")}
        knobs = {n: z["box"] for n, z in p.zones.items() if n.startswith("inside.") and z["param"] and n != "inside.presence"}
        larger = lambda b, d: [b[0] - d, b[1] - d, b[2] + 2 * d, b[3] + 2 * d]
        for i, (n, a) in enumerate(boxes.items()):
            bad += [f"{where}: {n} and {m} are too close" for m, c in list(boxes.items())[:i] if overlap(larger(a, 6), c)]
            bad += [f"{where}: {m} is too close to {n}" for m, c in knobs.items() if overlap(larger(a, 3), c)]
        expect(len(p.wires) >= 14, f"{where}: {len(p.wires)} wires")
        lines = [(min(x, x + w), min(y, y + h), abs(w), abs(h)) for x, y, w, h in p.wires]
        within = lambda x, y, b: b[0] <= x <= b[0] + b[2] and b[1] <= y <= b[1] + b[3]
        for i, (x, y, w, h) in enumerate(p.wires):
            ends = (x, y), (x + w, y + h)
            for n, b in boxes.items():
                if overlap(lines[i], larger(b, -2), -0.5) and not any(within(*e, larger(b, 1)) for e in ends):
                    bad.append(f"{where}: a wire runs through {n}")
            for e in ends:
                if not any(within(*e, larger(b, 3)) for b in boxes.values()) and not any(within(*e, larger(q, 1)) for k, q in enumerate(lines) if k != i):
                    bad.append(f"{where}: a wire ends at {e}, where nothing is")
        return bad

    def look(models):
        found = []
        for m in models:
            d = tempfile.mkdtemp(prefix="bluesglow-gui-")
            try:
                path = os.path.join(d, "a")
                project(path, dict(amp_model=m))
                with Window(path) as w:
                    w.click("inside", then=lambda p: "inside.back" in p.zones)
                    p = w.until(lambda p: bias_of(p) is not None, "values")
                    found += drawing(p, f"amp {m}")
                    names = [n for n in p_names(w)]
                    want = [f"part.{k}" for k in list(range(parts[m])) + [5, 7, 8, 9] + [11, 12, 13, 14] + shapes[m]]
                    expect(sorted(n for n in names if n[5:].isdigit()) == sorted(want), f"amp {m} shows {names}")
                    got = bias_of(p)
                    expect(abs(got - bias[m]) < 0.15, f"amp {m}: the bias is {got} V, not {bias[m]} V")
                    for n in names:
                        w.do("mousemove", *w.at(n), "click", 1)
                        w.do("mousemove", *w.at("inside.back", 0.5, 0.5))
                        time.sleep(0.15)
                        found += faults(w.picture(), f"amp {m}, {n}")
            finally:
                shutil.rmtree(d, ignore_errors=True)
        return found

    def p_names(w):
        return sorted(n for n in w.picture().zones if n.startswith("part."))

    def play():
        with Window(signal="loud") as w:
            w.click("inside", then=lambda p: "inside.back" in p.zones)
            p = w.until(lambda p: any(t.startswith("Overdriven now") for t in texts(p)), "the overdrive")
            # as many new values per second as chosen, two at first; the waves go on in between.
            # A busy computer draws less often: 30 means with every picture
            def changes(seconds):
                last, new, first, end = None, -1, None, time.time() + seconds
                while time.time() < end:
                    p = w.picture()
                    now = tuple(t for t in texts(p) if t.endswith((" V", " mA", " W")))
                    if now != last:
                        new, last, first = new + 1, now, p.drawn if first is None else first
                    time.sleep(0.01)
                return new, p.drawn - first
            slow, drawn = changes(4)
            expect(2 <= slow <= 9, f"{slow} times new values in 4 seconds, not two per second")
            w.click("inside.rate=30", then=lambda p: p.presses >= w.pressed)
            fast, all_of_them = changes(4)
            expect(fast >= 0.7 * all_of_them > 0, f"30 per second: new values {fast} times in {all_of_them} pictures")
            expect(drawn > slow or all_of_them <= 9, f"the waves wait for the numbers: {drawn} pictures, {slow} times new values")
            with open(os.path.join(w.presets, "settings.txt"), encoding="utf-8") as f:
                expect("inside_rate=30\n" in f.read(), "the choice is not remembered")
            w.click("inside.rate=5", then=lambda p: p.presses >= w.pressed)
            # the knobs in the circuit are the knobs of the amp
            treble = p.values["treble"]
            w.drag("inside.treble", 0, -30)
            w.until(lambda p: p.values["treble"] > treble + 0.5, "the knob in the circuit")
            w.do("mousemove", *w.at("variac"), "click", "--repeat", 6, "--delay", 30, 5)   # less mains
            w.until(lambda p: p.values["variac"] < p.ranges["variac"][2] - 0.1, "VARIAC")
            # from part to part by the list on the right
            w.do("mousemove", *w.at("part.7"), "click", 1)
            w.until(lambda p: "Power tubes" in texts(p) and "link.0" in p.zones, "the power tubes")
            w.do("mousemove", *w.at("link.0"), "click", 1)
            w.until(lambda p: "Plate supply" in texts(p) and "Ripple" in texts(p), "the supply behind the power tubes")
            w.click("inside.back", then=lambda p: "drawer.springs" in p.zones)

    def two():
        d = tempfile.mkdtemp(prefix="bluesglow-gui-")
        try:
            path = os.path.join(d, "a")
            project(path, dict(amp_model=0, ampb_on=1, ampb_model=7))
            with Window(path) as w:
                w.click("inside", then=lambda p: "inside.amp=1" in p.zones)
                w.until(lambda p: bias_of(p) is not None, "values")
                w.do("mousemove", *w.at("inside.amp=1"), "click", 1)
                p = w.until(lambda p: "Channel II" in texts(p) and abs((bias_of(p) or 0) - bias[7]) < 0.15 and "inside.ampb_gain" in p.zones, "amp B")
                return faults(p, "two amps")
        finally:
            shutil.rmtree(d, ignore_errors=True)
    with concurrent.futures.ThreadPoolExecutor(1 if WINE else 3) as pool:
        jobs = [pool.submit(look, k) for k in ([0, 3, 6], [1, 4], [2, 5, 7])] + [pool.submit(two)]
        found = sum((j.result() for j in jobs), [])
        pool.submit(play).result()
    expect(not found, "\n      ".join(found[:20]))


@test
def auto_input():
    """AUTO listens and sets INPUT; what it says when that cannot work; not with INTERFACE set"""
    texts = lambda p: [t for t, _, _ in p.texts]
    with Window() as w:
        w.page("guitar")
        w.click("input.auto", then=lambda p: "STOP" in texts(p))
        w.away()
        found = faults(w.picture(), "while AUTO listens")
        w.click("input.auto", then=lambda p: "AUTO" in texts(p) and "STOP" not in texts(p))   # given up
        expect(w.settled().values["input"] == 0, "AUTO that was stopped has changed INPUT")
        w.click("input.auto", then=lambda p: "STOP" in texts(p))
        w.away()
        got = w.until(lambda p: "STOP" not in texts(p), "the end of AUTO")
        found += faults(got, "after AUTO")
        level = got.values["input"]
        expect(4.5 <= level <= 6.0, f"notes at -15 dBFS, and INPUT is set to {level} dB")   # the hardest ones at -10 dBFS
        expect(any(t.startswith("INPUT is set to") for t in texts(got)), "nothing is said about it")
        w.click("undo", then=lambda p: p.values["input"] == 0)
        w.wheel("interface_level", 10)
        w.until(lambda p: "input.auto" not in p.zones, "the end of AUTO with INTERFACE set")
        w.away()
        found += faults(w.settled(), "with INTERFACE set")

    def says(signal):
        with Window(signal=signal) as w:
            w.page("guitar")
            w.click("input.auto", then=lambda p: "STOP" in texts(p))
            w.away()
            p = w.until(lambda q: "STOP" not in texts(q), "the end of AUTO")
            expect(p.values["input"] == 0, f"signal '{signal}': INPUT is set to {p.values['input']}")
            return faults(p, signal), " ".join(texts(p))
    with concurrent.futures.ThreadPoolExecutor(1 if WINE else 3) as pool:
        for (bad, said), want in zip(pool.map(says, ("noise", "soft", "loud")), ("is the guitar plugged in", "gain of the interface up", "The interface clips: turn")):
            found += bad
            expect(want in said, f"it does not say '{want}'")
    expect(not found, "\n      ".join(found))
    return f"{level:+g} dB"


SEEN = {}   # the parameters whose controls were tried, by the three tests that share this work


def controls(who, work):
    seen = SEEN[who] = set()
    with Window() as w:
        def turn():
            """what is turned: to both ends, and back with a double click"""
            w.away()
            p = w.settled()
            for name, z in p.zones.items():
                param = z["param"]
                if not param or param in seen or (param in ("input", "output") and who != "guitar_and_pedals"):   # on every page
                    continue
                seen.add(param)
                low, high, default = p.ranges[param]
                near = 1e-3 * (high - low)
                for goal, way in ((high, -300), (low, 300)):
                    for _ in range(16):   # near the edge of the screen in several goes
                        w.drag(name, 0, way)
                        if abs(w.picture().values[param] - goal) < near:
                            break
                        time.sleep(0.05)
                    w.until(lambda q: abs(q.values[param] - goal) < near, f"{param} at {goal}")
                w.twice(name)
                w.until(lambda q: abs(q.values[param] - default) < near, f"{param} at its default")

        def use(only=None):
            """what is clicked: switches and lists"""
            w.away()
            p = w.settled()

            def chosen(name):
                param, _, value = name.partition("=")
                return bool(value) and param in p.values and p.values[param] == float(value)
            for name, z in sorted(p.zones.items(), key=lambda e: chosen(e[0])):   # what is chosen already comes last: a way back
                param = name.split("=")[0]
                if z["param"] or param not in p.values or param == "tuner_on" or (only and param not in only):
                    continue
                before = w.picture().values[param]
                if "=" in name:
                    want = float(name.split("=")[1])
                    w.click(name, then=lambda q: q.values[param] == want)
                elif param + ".next" in p.zones:
                    if param in seen:
                        continue
                    low, high, _ = p.ranges[param]
                    values = {before}
                    for _ in range(int(high - low)):
                        at = w.picture().values[param]
                        values.add(w.click(param + ".next", then=lambda q: q.values[param] != at).values[param])
                    expect(len(values) == high - low + 1, f"the arrows of {param} reach only {sorted(values)}")
                else:
                    w.click(name, then=lambda q: q.values[param] != before)
                seen.add(param)

        work(w, turn, use)
    return f"{len(seen)} parameters"


@test
def controls_1():
    """guitar and pedals: each control reaches both ends and comes back with a double click"""
    def work(w, turn, use):
        for page in ("guitar", "pedals"):
            w.page(page)
            use()
            turn()
        swap(w, "treble", "comp")   # those from the shelf
        swap(w, "radio", "vibe")
        use({"treble_on", "treble_range", "radio_on"})
        turn()
        swap(w, "breaker", "ts")
        swap(w, "octave", "fuzz")
        use({"breaker_on", "octave_on", "octave_switch"})
        turn()
    return controls("guitar_and_pedals", work)


@test
def controls_2():
    """the same on the pages of the amp and in its drawers"""
    def work(w, turn, use):
        use()
        turn()
        for drawer in ("springs", "tubes", "dual"):
            w.click("drawer." + drawer, then=lambda p: "drawer.close" in p.zones)
            use()
            turn()
            if drawer == "dual":
                for model in (4, 5, 7):
                    while w.picture().values["ampb_model"] != model:
                        at = w.picture().values["ampb_model"]
                        w.click("ampb_model.next", then=lambda p: p.values["ampb_model"] != at)
                    use({"low_filter", "high_filter", "mid_switch", "deep_switch"})
                turn()   # the second volume knob of the Stack
            w.click("drawer.close", then=lambda p: "drawer.close" not in p.zones)
        # the same on the fronts of their own amps
        for model, params in ((4, {"low_filter", "high_filter"}), (5, {"mid_switch", "deep_switch"}), (7, {"gain_normal"})):
            w.click("amps")
            w.click(f"amp_model={model}", then=lambda p: p.values["amp_model"] == model and "dialog" not in p.zones)
            zones = w.settled().zones
            expect(params <= set(zones), f"amp {model} does not show {sorted(params - set(zones))}")
            seen = SEEN["amp"]
            seen -= params
            use(params)
            turn()
    return controls("amp", work)


@test
def controls_3():
    """the same on the pages cabinet and studio, in the settings and the tuner"""
    def work(w, turn, use):
        for page in ("cabinet", "studio"):
            w.page(page)
            use()
            turn()
        w.click("settings", then=lambda p: "quality=1" in p.zones)
        use({"quality"})
        w.click("dialog.close", then=lambda p: "dialog" not in p.zones)
        w.click("tuner_on", then=lambda p: "tuner_mute" in p.zones and p.values["tuner_on"] == 1)
        use({"tuner_mute"})
        w.click("dialog.close", then=lambda p: p.values["tuner_on"] == 0)
        SEEN["rest"].add("tuner_on")
        SEEN["all"] = set(w.picture().values)
    return controls("rest", work)


def every_control():
    """after these three: is there a parameter without a control, or a control of one that is no longer used?"""
    every, seen = SEEN["all"], SEEN["guitar_and_pedals"] | SEEN["amp"] | SEEN["rest"]
    missing, extra = every - seen - LEGACY - PLACES - MOVED, seen & (LEGACY | PLACES | MOVED)
    print("a control for every parameter: " + ("ok" if not missing and not extra else "FAIL   none for " + ", ".join(sorted(missing))
                                                + "; too many: " + ", ".join(sorted(extra))) + f"   ({len(seen)} of {len(every)}, {len(PLACES)} by dragging, {len(LEGACY | MOVED)} only in older projects)")
    return not missing and not extra


def walk(w, tag, found, amps):
    """all pages, drawers and dialogs of a window; returns what is wrong"""
    def look(where):
        w.away()
        found.extend(faults(w.settled(), f"{tag}, {where}"))

    for page in PAGES:
        w.page(page)
        if page == "amp":
            for m in amps:
                w.click("amps")
                w.click(f"amp_model={m}", then=lambda p: p.values["amp_model"] == m and "dialog" not in p.zones)
                look(f"amp {m}")
            for drawer in ("springs", "tubes", "dual"):
                w.click("drawer." + drawer, then=lambda p: "drawer.close" in p.zones)
                look("drawer " + drawer)
                if drawer == "dual":
                    for _ in range(len(kinds(w, "ampb_model"))):
                        at = w.picture().values["ampb_model"]
                        w.click("ampb_model.next", then=lambda p: p.values["ampb_model"] != at)
                        look(f"dual amp with {w.picture().values['ampb_model']:g}")
                w.click("drawer.close", then=lambda p: "drawer.close" not in p.zones)
        elif page == "cabinet":
            for _ in kinds(w, "cabinet"):
                at = w.picture().values["cabinet"]
                w.click("cabinet.next", then=lambda p: p.values["cabinet"] != at)
                look(f"cabinet {w.picture().values['cabinet']:g}")
            w.click("grille")
            look("grille")
        else:
            look(page)
    w.page("amp")
    for name in ("amps", "settings", "save", "tuner_on"):
        w.click(name, then=lambda p: "dialog" in p.zones)
        time.sleep(0.4 if name == "tuner_on" else 0.0)
        look(name)
        w.click("dialog.close", then=lambda p: "dialog" not in p.zones)
    w.page("cabinet")
    w.click("cabinets", then=lambda p: "dialog" in p.zones)
    look("cabinets")
    w.click("dialog.close", then=lambda p: "dialog" not in p.zones)
    w.click("preset", 0.4, then=lambda p: "search" in p.zones)
    look("presets")
    w.move("presets.list")
    for _ in range(12):   # through the whole list
        w.do("click", "--repeat", 5, "--delay", 25, 5)
        look("presets")


def kinds(w, param):
    low, high, _ = w.picture().ranges[param]
    return range(int(low), int(high) + 1)


def ranges():
    with Window() as w:
        return w.picture().ranges


def layout(which):
    r = ranges()
    d = tempfile.mkdtemp(prefix="bluesglow-gui-")
    try:
        path = os.path.join(d, "state")
        values = {k: v[{"low": 0, "high": 1}.get(which, 2)] for k, v in r.items()}
        for k in LEGACY & set(values):
            values[k] = r[k][2]
        values["engine"], values["circuit"], values["tuner_on"] = 2, 3, 0
        for k in PLACES:   # at the upper end they would all stand on the shelf: with the boosters instead of wah and compressor
            values[k] = r[k][2]
        if which == "high":
            values.update(order_treble=1, order_radio=2, order_breaker=7, order_octave=6, order_wah=16, order_comp=16, order_ts=16, order_horse=16)
        state = {}
        if which == "high":   # and long names
            state = {"preset": "", "ir_file": "/home/someone/Impulse Responses/A folder with a long name/An impulse response with a rather long name 48 kHz.wav"}
        if which == "default":
            del path
            path = None
        else:
            project(path, values, state)
        found = []
        with Window(path) as w:
            walk(w, which, found, kinds(w, "amp_model"))
        expect(not found, f"{len(found)} faults\n      " + "\n      ".join(dict.fromkeys(found)))
    finally:
        shutil.rmtree(d, ignore_errors=True)


@test
def layout_default():
    """no text on another one or on a knob, none cut off: every page, amp, cabinet, drawer and dialog"""
    layout("default")


@test
def layout_low():
    """the same with every value at its lower end"""
    layout("low")


@test
def layout_high():
    """the same with every value at its upper end, and long names"""
    layout("high")


@test
def other_sizes():
    """half and one and a half times the size: the same places, and the mouse still finds them"""
    card = lambda p: "interface.card" in p.zones   # comes a moment after the window
    with Window() as w:
        want = w.until(card, "the card of the first start")
    for scale in (0.5, 1.5):
        with Window(scale=scale) as w:
            p = w.until(card, "the card of the first start")
            expect(p.zones == want.zones, f"other places at {scale}")
            found = faults(p, str(scale))
            expect(not found, "\n      ".join(found))
            w.page("studio")
            w.click("eq_on", then=lambda q: q.values["eq_on"] == 1)
            w.drag("eq_80", 0, -30)
            w.until(lambda q: q.values["eq_80"] > 1, "the fader")
            v = w.settled().values["eq_80"]
            expect(5 < v < 9, f"30 of 96 on the fader are {v:.1f} dB at {scale}")


def run(name):
    start = time.monotonic()
    try:
        note = TESTS[name]()
        return name, True, note or "", time.monotonic() - start
    except (Trouble, OSError, subprocess.SubprocessError, KeyError, ValueError) as e:
        return name, False, f"{type(e).__name__}: {e}", time.monotonic() - start


def main():
    global HOST, CLAP, WINE, PATIENCE
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    HOST, CLAP = (os.path.abspath(p) for p in sys.argv[1:3])
    WINE = HOST.endswith(".exe")
    if WINE:
        PATIENCE = 120.0   # draws without a graphics card
    names = sys.argv[3:] or list(TESTS)
    unknown = [n for n in names if n not in TESTS]
    if unknown:
        sys.exit("unknown: " + ", ".join(unknown) + "; there are: " + ", ".join(TESTS))
    bad = 0
    with concurrent.futures.ThreadPoolExecutor(1 if WINE else max(1, min(4, (os.cpu_count() or 2)))) as pool:
        for f in concurrent.futures.as_completed([pool.submit(run, n) for n in names]):
            name, ok, note, seconds = f.result()
            print(f"{name}: {TESTS[name].__doc__.strip().splitlines()[0]}: {'ok' if ok else 'FAIL'}{'   ' + note if note else ''}   ({seconds:.0f} s)", flush=True)
            bad += not ok
    if len(SEEN) == 4 and not bad:
        bad += not every_control()
    print("FAILED" if bad else "ALL OK")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
