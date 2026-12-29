#!/usr/bin/env python3
"""Films the takes of the Tomba! trailer (plan 0182) with psxport's `tools/port/film.py`.

    python3 tools/trailer.py                    every take of both games, to scratch/film/takes/<name>.mov
    python3 tools/trailer.py t2_wide_43 ...     only these takes
    python3 tools/trailer.py --list

It needs a build in build/agent, both discs (PSXPORT_TOMBA1_DISC, PSXPORT_TOMBA2_DISC), ffmpeg and a display; the
workspace's `ally.py run` gives all of them. A *moment* is a place reached by a warp and saved as a state; a *take*
loads its moment, so two takes of one moment differ only in their settings. A moment made again in another run is the
same one, since the clock and the random numbers start from the same place. Takes with the same `pair` are filmed again
until the game stands in the same state at the end of each.

The games' own music is off and their effects are kept: Tomba! 2's own Music volume is 0 and its Voices are off;
Tomba! has no such option, so its own stopBgm is called before the moment is saved.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import time
from collections.abc import Mapping
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "external/psxport/tools/port"))

import film as filming  # noqa: E402
from film import Film  # noqa: E402

SETTINGS = {"aspect": "1", "fps60": "1", "ires": "0"}  # 16:9, 60 fps, the highest resolution
AT_START = ("aspect", "fps60")  # read when the game starts: a take that changes one gets a run of its own
QUIET = {"PSXPORT_TOMBA2_MUSIC_VOLUME": "0", "PSXPORT_TOMBA2_VOICES_OFF": "1"}
STOP_BGM = "call 80020C00 1"  # Tomba!'s stopBgm(1)
# What two takes of a pair must agree on when they end: Tomba's position and the game's clock.
SIGNATURE = {1: ("r 1F8000D0 16", "r 800974D4 4"), 2: ("r 1F8000D0 12", "r 1F80017C 2")}
# The clock and the seed of rand, set before a moment is reached, so that every run reaches the same one.
SEED = {1: ("w32 800974D4 0", "w32 8009B138 1"), 2: ("w16 1F80017C 0", "w32 80105EE8 1")}
SETTLE = 4  # game frames between loading a moment and the first picture
FIRST = {1: "0/4", 2: "0/0"}  # where a new game is sent first

Event = tuple[int, str]


@dataclass(frozen=True)
class Moment:
    title: int
    place: str  # a control command that arrives there
    wait: int = 240  # game frames until the arrival and its autosave notice are over
    prepare: tuple[Event, ...] = ()  # then commands at a game frame
    settings: Mapping[str, str] = field(default_factory=dict)


@dataclass(frozen=True)
class Take:
    moment: str
    pictures: int
    events: tuple[Event, ...] = ()
    settings: Mapping[str, str] = field(default_factory=dict)
    pair: str = ""
    alone: bool = False  # leaves a menu or the touch buttons up: a run of its own


def frames(*events: Event, to: float = 2) -> tuple[Event, ...]:
    """Events given in Tomba! 2's own frames, of which one is `to` pictures."""
    return tuple((round(at * to), command) for at, command in events)


def hops(first: int, last: int, every: int, held: int = 20) -> tuple[Event, ...]:
    """Jumps from `first` to `last`."""
    return tuple((at, f"tap x {held}") for at in range(first, last, every))


P = "PSXPORT_TOMBA2_"
WATER, FIRE = {P + "BETTER_WATER": "1"}, {P + "BETTER_FIRE": "1"}
SEA = {**WATER, P + "SEA_AND_SKY": "1", P + "SUN_SHADOWS": "1"}
NATIVE = {"ires": "1"}
NARROW, FIELDS_30 = {"aspect": "0"}, {"fps60": "0"}

RIGHT, LEFT = (2, "press right"), (2, "press left")
# Through the fishermen's town without a stop, in game frames.
ROUTE: tuple[Event, ...] = ((2, "press right"), *((at, f"tap x {held}") for at, held in (
    (34, 20), (66, 20), (101, 12), (145, 20), (190, 12), (259, 6), (326, 12), (365, 20), (430, 12))))
HALFWAY = 138

MOMENTS = {
    "t1_jungle": Moment(1, "warp 10/6", 420),
    "t1_ropes": Moment(1, "warp 7/2", 420, ((2, "press right"), (30, "tap x 20"), (110, "release right"), (620, "stop"))),
    "t1_sheep": Moment(1, "warp 7/2", 420, ((2, "press right"), (30, "tap x 20"), (110, "release right"))),
    "t2_town": Moment(2, "warp 0/0"),
    "t2_green": Moment(2, "warp 0/0", 240, (*(e for e in ROUTE if e[0] < HALFWAY), (HALFWAY, "stop"))),
    "t2_cliff": Moment(2, "warp 0/11"),
    "t2_torrent": Moment(2, "warp 0/2"),
    "t2_pipe": Moment(2, "warp 1/5"),
    "t2_ice": Moment(2, "boss 1", 150, settings={P + "BOSS_FIGHTS": "1", P + "BETTER_FIRE": "1", P + "COLD": "1"}),
    "t2_suits": Moment(2, "warp 0/0", 240, ((1, "items-all"), (60, "stop"))),
}

ICE_PIG = frames((2, "press right"), (7, "tap x 12"), (12, "tap o 6"), (26, "release right"), (27, "press left"), (39, "tap x 12"), (45, "tap o 6"),
                 (78, "tap x 12"), (83, "tap o 6"), (102, "tap x 6"), (108, "tap o 6"))
CLIFF = (LEFT, *hops(40, 300, 90))
JUNGLE = (RIGHT, *hops(60, 480, 90))
GREEN = (RIGHT, *frames(*((at - HALFWAY, command) for at, command in ROUTE if at >= HALFWAY)))
STAY = hops(20, 300, 100)


def thumb(down: int, last: int) -> tuple[Event, ...]:
    """The stick held right. The first touch only brings the buttons up."""
    return ((2, "touch 0 tap 330 780"), (down, "touch 0 down 330 780"), (down + 4, "touch 0 move 400 780"), (down + 8, "touch 0 move 460 780"),
            (last, "touch 0 up 460 780"))


def downs(first: int, count: int, every: int = 18) -> tuple[Event, ...]:
    return tuple((first + index * every, "tap down") for index in range(count))


JUMP_1, JUMP_2 = "touch 1 tap 1676 824 20", "touch 1 tap 1680 816"

TAKES = {
    # Widescreen
    "t1_wide_43": Take("t1_jungle", 360, JUNGLE, NARROW, "t1_wide"),
    "t1_wide_169": Take("t1_jungle", 360, JUNGLE, pair="t1_wide"),
    "t2_wide_43": Take("t2_cliff", 300, CLIFF, NARROW, "t2_wide"),
    "t2_wide_169": Take("t2_cliff", 300, CLIFF, pair="t2_wide"),
    # One run through the fishermen's town, as it is by default and with one thing changed
    "t2_green": Take("t2_green", 240, GREEN, pair="t2_green"),
    "t2_green_30fps": Take("t2_green", 240, GREEN, FIELDS_30, "t2_green"),
    "t2_green_native": Take("t2_green", 240, GREEN, NATIVE, "t2_green"),
    "t2_green_sea": Take("t2_green", 240, GREEN, SEA, "t2_green"),
    # A boss fight with hits, and at the original resolution
    "t2_boss": Take("t2_ice", 270, ICE_PIG, pair="t2_boss"),
    "t2_boss_native": Take("t2_ice", 270, ICE_PIG, NATIVE, "t2_boss"),
    # Better water and better fire
    "t2_water_off": Take("t2_torrent", 240, STAY, pair="t2_water"),
    "t2_water_on": Take("t2_torrent", 240, STAY, WATER, "t2_water"),
    "t2_fire_off": Take("t2_pipe", 300, STAY, pair="t2_fire"),
    "t2_fire_on": Take("t2_pipe", 300, STAY, FIRE, "t2_fire"),
    # Touch
    "t1_touch": Take("t1_jungle", 360, (*thumb(20, 350), (88, JUMP_1), (212, JUMP_1), (300, JUMP_1)), alone=True),
    "t2_touch": Take("t2_green", 300, (*thumb(20, 290), *((at, f"{JUMP_2} {held}") for at, held in ((46, 20), (136, 12), (256, 6)))), alone=True),
    # The Options menu from the pause menu, one key changed
    "t1_options": Take("t1_jungle", 600, ((30, "tap start"), (70, "tap down"), (100, "tap x"), *downs(150, 3), (220, "tap x"), *downs(270, 9),
                                          (460, "tap x"), (520, "key g tap")), alone=True),
    "t2_options": Take("t2_green", 600, ((30, "tap start"), (80, "tap x"), *downs(130, 5), (240, "tap x"), *downs(300, 8), (470, "tap x"),
                                         (530, "key g tap")), alone=True),
    # What his suits can do, on the Items page and in the menu
    "t2_suits": Take("t2_suits", 480, ((10, "tap t"), (90, "tap down"), *downs(120, 3, 30), (240, "tap select"), (300, "tap x"), (350, "tap right"),
                                       (390, "tap x")), alone=True),
    "t2_abilities": Take("t2_suits", 540, ((20, "tap start"), (60, "tap x"), *downs(110, 4), (200, "tap x"), (250, "tap x"), (310, "tap right"),
                                           (360, "tap right"), (400, "tap down"), (430, "tap right"), (470, "tap down"), (500, "tap right")), alone=True),
    # Quick save, a hit, quick load; the whole town at three times the speed
    "t1_quick": Take("t1_ropes", 390, (RIGHT, *hops(4, 390, 90), (60, "key f5 tap"), (260, "key f9 tap"))),
    "t2_speed": Take("t2_town", 330, ((0, "key 53 down"), *frames(*ROUTE, to=2 / 3), (325, "key 53 up"))),
    # End cards
    "t1_end": Take("t1_sheep", 180),
    "t2_end": Take("t2_town", 180, (), SEA),
}


def during(settings: Mapping[str, str]) -> dict[str, str]:
    return {name: value for name, value in settings.items() if name not in AT_START}


def run_of(name: str) -> tuple[int, str, tuple[tuple[str, str], ...]]:
    """What two takes must share to be filmed in one run."""
    take = TAKES[name]
    return (MOMENTS[take.moment].title, name if take.alone else "",
            tuple((key, take.settings[key]) for key in AT_START if key in take.settings))


class Set:
    """One game's run and its saved moments."""

    states: dict[str, Path] = {}  # by moment, shared by the runs
    ends: dict[str, str] = {}  # by pair

    def __init__(self, title: int, start: Mapping[str, str], out: Path, size: tuple[int, int]) -> None:
        self.title = title
        self.takes = out
        name = "-".join([f"tomba{title}", *(f"{key}{value}" for key, value in start.items())])
        self.film = Film(ROOT / "build/agent/bin/tomba2_port", out.parent / "runs" / name, disc=os.environ[f"PSXPORT_TOMBA{title}_DISC"],
                         settings={**SETTINGS, **start}, size=size, environment=QUIET)
        self.scale = size[0] / 1920
        self.half = start.get("fps60") == "0"  # the game shows 30 pictures a second
        self.applied: dict[str, str] = {}
        self._start()

    def _start(self) -> None:
        film = self.film
        film.wait(200)
        for _ in range(80):
            if "ok" in film.send(f"warp {FIRST[self.title]}"):
                break
            for button in ("start", "cross"):
                film.send(f"tap {button}")
                film.wait(40)
        else:
            raise RuntimeError("the game did not start")
        film.wait(700)
        self.base = self._save("base")

    def _save(self, name: str) -> Path:
        path = self.film.out / f"{name}.state"
        self.film.send(f"state save {path}")
        return path

    def _step(self, frames: int) -> None:
        """So many game frames of a paused game."""
        end = self.film.client.frame() + frames
        if frames > 0:
            self.film.send(f"step {frames}")
        while self.film.client.frame() < end:
            time.sleep(0.005)

    def _release(self) -> None:
        for button in ("left", "right", "up", "down", "x", "o", "sq", "t"):
            self.film.send(f"release {button}")

    def _apply(self, settings: Mapping[str, str]) -> None:
        for name in self.applied.keys() - settings.keys():
            self.film.send(f"setires {SETTINGS['ires']}" if name == "ires" else f"cvar {name}")
        for name, value in settings.items():
            self.film.send(f"setires {value}" if name == "ires" else f"cvar {name} {value}")
        self.applied = dict(settings)

    def _moment(self, name: str) -> Path:
        if name not in self.states:
            moment, film = MOMENTS[name], self.film
            self._apply(moment.settings)
            film.send("pause")
            film.send(f"state load {self.base}")
            for command in SEED[self.title]:
                film.send(command)
            print(f"[trailer] {name}: {film.send(moment.place)}", flush=True)
            self._step(moment.wait)
            if self.title == 1:
                film.send(STOP_BGM)
            now = 0
            for at, command in moment.prepare:
                self._step(at - now)
                now = at
                self._release() if command == "stop" else film.send(command)
            self._release()
            self._step(10)
            self.states[name] = self._save(name)
        return self.states[name]

    def _film(self, name: str, take: Take) -> Path:
        step = 2 if self.half else 1
        events = ((0, "play"), *take.events, (take.pictures, "pause"))
        filming.FPS = 60 // step
        path = self.film.take(name, take.pictures // step, [(at // step, self._placed(command)) for at, command in events])
        if self.half:  # each picture twice, so that it matches the 60 fps take picture by picture
            single = path.rename(path.with_suffix(".single.mov"))
            subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(single), "-vf", "fps=60", "-c:v", "libx264", "-preset",
                            "veryfast", "-crf", "8", "-pix_fmt", "yuv444p", "-c:a", "copy", str(path)], check=True)
            single.unlink()
        return path

    def _placed(self, command: str) -> str:
        """A touch given for 1920x1080, at this film's size."""
        words = command.split()
        if words[0] == "touch":
            words[3:5] = [str(round(int(word) * self.scale)) for word in words[3:5]]
        return " ".join(words)

    def take(self, name: str) -> None:
        take = TAKES[name]
        state = self._moment(take.moment)
        for _ in range(8):
            self._apply(during({**MOMENTS[take.moment].settings, **take.settings}))
            self.film.send("pause")
            self.film.send(f"state load {state}")
            self._step(SETTLE)  # the picture that stood before the load is gone
            path = self._film(name, take)
            end = " ".join(self.film.send(command) for command in SIGNATURE[self.title])
            self._release()
            self.film.send("play")
            print(f"[trailer] {name}: ends at {end}", flush=True)
            if not take.pair or self.ends.setdefault(take.pair, end) == end:
                break
        else:
            print(f"[trailer] {name}: never ended as the first of its pair did", flush=True)
        path.replace(self.takes / path.name)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("takes", nargs="*")
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--out", type=Path, default=ROOT / "scratch/film/takes")
    parser.add_argument("--size", default="1920x1080", help="a smaller one for a trial")
    options = parser.parse_args()
    wanted = options.takes or list(TAKES)
    if unknown := [name for name in wanted if name not in TAKES]:
        parser.error(f"no such take: {', '.join(unknown)}")
    if options.list:
        for name in wanted:
            print(f"{name:20} {TAKES[name].pictures / 60:4.1f} s  {TAKES[name].moment}")
        return 0
    width, height = map(int, options.size.split("x"))
    options.out.mkdir(parents=True, exist_ok=True)
    for run in sorted({run_of(name) for name in wanted}):
        title, _, start = run
        with (stage := Set(title, dict(start), options.out.resolve(), (width, height))).film:
            for name in wanted:
                if run_of(name) == run:
                    stage.take(name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
