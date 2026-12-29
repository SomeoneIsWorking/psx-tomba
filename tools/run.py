#!/usr/bin/env python3
"""Build and launch the Tomba! and Tomba! 2 native PC product (in-window title picker).

Each title's disc comes from PSXPORT_TOMBA1_DISC / PSXPORT_TOMBA2_DISC (environment or .env).
"""

from __future__ import annotations

import os
from collections.abc import Sequence
from pathlib import Path

from port import launcher
from port.launch_environment import player_environment

ROOT = Path(__file__).resolve().parents[1]


def launch(prepare_only: bool) -> None:
    launcher.preflight()
    program = launcher.build_product(ROOT, "tomba2_port", os.environ)
    if prepare_only:
        launcher.say("Tomba is built and ready.")
        return
    env = player_environment(os.environ, product="tomba2")
    env.setdefault("PSXPORT_DEBUG_SERVER", "1")
    env.setdefault("PSXPORT_NO_TERRAIN", "0")
    launcher.exec_product(program, [], env, ROOT)


def main(argv: Sequence[str] | None = None) -> int:
    parser = launcher.argument_parser(__doc__.splitlines()[0], disc=False)
    args = parser.parse_args(argv)
    return launcher.main(lambda: launch(args.prepare_only))


if __name__ == "__main__":
    raise SystemExit(main())
