# SPDX-FileCopyrightText: 2026 Contributors to the Eclipse Foundation
# SPDX-License-Identifier: Apache-2.0
# Made with Claude (Claude Code, Anthropic)
"""RoM Fault Campaign Runner: injects the faults of a YAML campaign into the running stack.

    rom-fault-injector list                          bundled campaigns
    rom-fault-injector run thermal_runaway           bundled name, or a path to your own YAML
    rom-fault-injector run my.yaml --dry-run         validate and print the timeline, inject nothing
    rom-fault-injector run manual/board_observe      record for a while, inject nothing (manual test run)
    rom-fault-injector run hardware/board_stuck      judged run with the physical board: you hold the button
                                                     the runner asks for (after `make hw`)

Signal and source faults go to the simulator API (SIMULATOR_URL, default http://127.0.0.1:8080), transport faults
to the vss-uprotocol-client API (PUBLISHER_URL, needs FAULT_API_PORT there). Exit code 0 = completed.
With --uprotocol (or UP_CAMPAIGN_EVENTS=1) the campaign events also go out on up://<UP_AUTHORITY>/1003/1/8005 for the
evidence collector (needs rom-uprotocol, see bus.py).
"""
import argparse
import dataclasses
import os
import sys
from typing import Optional

from rom_common import jsonlog

from . import campaign
from .runner import Runner, RunnerError, timeline

DEFAULT_SIMULATOR_URL = "http://127.0.0.1:8080"


def main(argv: Optional[list] = None) -> int:
    p = argparse.ArgumentParser(prog="rom-fault-injector", description=__doc__.splitlines()[0])
    sub = p.add_subparsers(dest="command", required=True)
    lister = sub.add_parser("list", help="bundled campaigns")
    lister.add_argument("--manual", action="store_true", help="the observe campaigns for manual test runs instead")
    lister.add_argument("--hardware", action="store_true", help="the operator campaigns with the physical board instead")
    r = sub.add_parser("run", help="run a campaign")
    r.add_argument("campaign", help="bundled campaign name or path to a YAML file")
    r.add_argument("--simulator-url", default=os.environ.get("SIMULATOR_URL", DEFAULT_SIMULATOR_URL))
    r.add_argument("--publisher-url", default=os.environ.get("PUBLISHER_URL"))
    r.add_argument("--dfm-url", default=os.environ.get("DFM_URL"), help="DFM bridge fault API (diagnostic faults)")
    r.add_argument("--duration", type=float, help="recording window in seconds (observe campaigns only)")
    r.add_argument("--dry-run", action="store_true", help="validate and print the timeline, inject nothing")
    r.add_argument("--uprotocol", action="store_true", default=os.environ.get("UP_CAMPAIGN_EVENTS", "").lower() in ("1", "true", "yes"),
                   help="also publish the campaign events over uProtocol (evidence collector input)")
    a = p.parse_args(argv)

    if a.command == "list":
        print("\n".join(campaign.bundled_names(a.manual, a.hardware)))
        return 0

    log = jsonlog.get_logger("fault-injector")
    try:
        c = campaign.load(a.campaign)
    except campaign.CampaignError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    if a.duration is not None:
        if not c.observe or a.duration <= 0:
            print("error: --duration is for observe campaigns and must be greater than 0", file=sys.stderr)
            return 2
        c = dataclasses.replace(c, duration_s=a.duration)
    urls = {} if c.source == "board" else {"simulator": a.simulator_url.rstrip("/")}
    if a.publisher_url:
        urls["publisher"] = a.publisher_url.rstrip("/")
    if a.dfm_url:
        urls["dfm"] = a.dfm_url.rstrip("/")
    runner = Runner(c, urls, log)
    try:
        runner.check_urls()
    except RunnerError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    if a.dry_run:
        log.run_id = c.run_id
        log.log("campaign_plan", hazard=c.hazard, safety_goal=c.safety_goal, expected_state=c.expected_state,
                max_detect_ms=c.max_detect_ms, seed=c.seed, duration_s=c.duration_s)
        for at_s, _, action, step in timeline(c):
            log.log("plan_step", at_s=at_s, action=action, target=step.target, type=step.type, cells=step.cells,
                    params=step.params)
        return 0
    if not a.uprotocol:
        return 0 if runner.run() == "completed" else 1
    from . import bus  # needs rom-uprotocol
    publish, close = bus.uprotocol_publisher(log)
    runner.log = bus.CampaignLog(log, publish)
    try:
        return 0 if runner.run() == "completed" else 1
    finally:
        close()


if __name__ == "__main__":
    sys.exit(main())
