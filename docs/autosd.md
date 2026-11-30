<!-- Made with Claude (Claude Code, Anthropic) -->
# RoM on Eclipse AutoSD

The same stack as [`infra/ankaios/rom.yaml`](../infra/ankaios/rom.yaml) (host Ankaios, `make final-run`), but running
inside the Eclipse AutoSD QEMU image: Podman + Ankaios on AutoSD, SELinux enforcing, workloads start at every boot.
The scripts are adapted from the deploy scripts of the FEVengers repository (EPL-2.0, see the header of each file).

> **Status:** written from the existing Ankaios setup and the FEVengers AutoSD deployment; **not yet run on an AutoSD
> image**. The first run is the verification (see [what to check first](#what-to-check-on-the-first-run)).

## One command

```bash
make autosd-setup          # = deploy/setup-all.sh: host packages, image download (424 MB), boot, Ankaios, build, deploy
make autosd-campaigns      # all bundled campaigns on AutoSD, verdicts + bundle -> runs/autosd-<time>/
make autosd-campaigns C="thermal_runaway sensor_stuck_cell3"
```

Every step skips what is already done. Needs a Linux host with KVM, internet, and about 15 GB free for the builds.

| Step | Script / make target | What it does |
|---|---|---|
| 1 | `deploy/install-host-deps.sh` | QEMU, OVMF, ssh, Podman on this machine |
| 2–3 | `autosd/autosd.sh setup` / `start` (`make autosd-up`) | downloads the pinned AutoSD image into `autosd/`, boots it (8 GB RAM, 4 CPUs) |
| 4 | `deploy/setup-autosd.sh` | installs Ankaios v1.0.4 in the image as user units; agent `rom_hpc` |
| 5 | `deploy/build-images.sh` (`make autosd-images`) | builds `localhost/rom/<service>:dev` for the 8 services, writes `build/images/<service>.tar` |
| 6 | `deploy/deploy-to-autosd.sh` (`make autosd-deploy`) | creates network + volumes, loads changed images, applies [`rom-autosd.yaml`](../infra/ankaios/rom-autosd.yaml), makes it the startup manifest |

Other commands: `deploy/deploy-to-autosd.sh status | check | sync | clear-faults | reset [--yes]`,
`autosd/autosd.sh status | ssh | stop`.

## What differs from `rom.yaml`

| Topic | `rom.yaml` (host) | `rom-autosd.yaml` (AutoSD) |
|---|---|---|
| Network and volumes | created by `scripts/final_run.sh` | created by `deploy-to-autosd.sh` (`/var/lib/rom/prepare.sh`), re-run by the agent unit before every boot start |
| Ports | `127.0.0.1:7690`, `127.0.0.1:8082`, none for MQTT | `1883`, `7690`, `8082` published on all guest interfaces: QEMU's user-mode forward does not reach a loopback-only publish |
| SELinux | not relevant | `--security-opt=label=disable` on dfm, opensovd, evidence-collector (iceoryx2 tmpfs volumes, evidence volume) |
| Persistence | everything torn down at the end | startup manifest in `/var/lib/ankaios/state.yaml`: the stack comes back after a reboot |
| Campaigns | `final_run.sh` | `deploy-to-autosd.sh campaigns`: the same one-shot `campaigns` workload (`restartPolicy: NEVER`) |
| Zenoh | `ZENOH_LISTEN` / `ZENOH_CONNECT` with `tcp/<alias>:7447` | unchanged: explicit TCP between containers, no multicast scouting, so AutoSD's IPv6 setting does not matter |

## Ports on this machine

| Host | Guest | Use |
|---|---|---|
| 2222 (loopback) | 22 | SSH, used by the scripts |
| 1883 (network) | 1883 | MQTT broker; the AZ3166 publishes here |
| 7690 (loopback) | 7690 | SOVD: `http://localhost:7690/sovd/v1/apps/battery_guardian/faults` |
| 8082 (loopback) | 8082 | evidence collector: `http://localhost:8082/ui/`, `/evidence/summary`, `/evidence/bundle.zip` |

Only 1883 is open to the network; the REST ports have no authentication. Change with `FORWARDS="1883:1883 7690:7690 8082:8082"`.
The dashboard's Live Monitoring and Safety Evidence views work against the forwarded 8082 (`make dashboard`);
its "Run Scenario" button runs `docker compose` locally and does not apply to AutoSD, use `make autosd-campaigns`.

## What to check on the first run

1. **Podman network DNS** (`--network-alias`): on the target, `podman network create rom` and a container resolving
   `guardian`. If AutoSD has no netavark / aardvark-dns, the fallback is host networking with one Zenoh port per service
   (guardian, vss-uprotocol-client and the collector all use 7447 today).
2. **SELinux:** `ausearch -m avc -ts recent` on the target after the first start; extend `label=disable` if a workload is denied.
3. **tmpfs volumes** `rom-iceoryx2-shm` / `rom-iceoryx2` mount into dfm and opensovd, and SOVD shows the
   guardian's faults (`make autosd-campaigns C=thermal_runaway`, then `GET /sovd/v1/apps/battery_guardian/faults`).
4. **Disk and RAM:** about nine images are loaded into the image's disk; 8 GB RAM is a first guess.

## Not covered

- **Hardware path (AZ3166 as cell 1):** the manifest runs the simulator like `rom.yaml`. The MQTT→KUKSA `adapter` has no
  image yet, so the board's data reaches mosquitto but not the guardian.
- **Dashboard** is not a workload; it runs on the host against the forwarded ports.
- **License:** the scripts are EPL-2.0 material from the FEVengers repository inside an Apache-2.0 repository; settle
  that before a release (see `comparison.md`, section 5).
