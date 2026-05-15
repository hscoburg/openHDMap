# openHDMap Docker GUI Usage

This document describes the supported Docker-based GUI workflow for openHDMap.

## Recommended Path

Use the provided helper script instead of raw `docker run` commands:

```bash
./run_docker_gui.sh
```

The script:

- builds the Docker image automatically if it does not exist yet
- mounts the X11 socket from the host
- enables the required Docker and QtWebEngine runtime flags
- stores openHDMap configuration under `~/.config/openHDMap`
- stores downloaded and generated working data under `~/openHDMap-data`

By default the script uses the image name `openhdmap:22.04`.
You can override it with `OPENHDMAP_DOCKER_IMAGE`.

## One-Time Host Preparation

For interactive GUI runs, `xhost` must be available on the host:

```bash
sudo apt install x11-xserver-utils
```

You also need a working X11 session with `DISPLAY` set:

```bash
echo "$DISPLAY"
```

## Interactive GUI Run

Start the application with host X11 forwarding:

```bash
./run_docker_gui.sh
```

This is the intended Docker mode for actual interactive use.

If you start the script via `sudo`, it reuses the original desktop user's X11
session information and keeps config/data mounts under that user's home
directory instead of `/root`.

## Smoke Test Without a Visible Host Display

To validate the Docker startup path without opening an interactive GUI window:

```bash
./run_docker_gui.sh --smoke-test
```

For a fully headless validation path, use:

```bash
./run_docker_virtual.sh --smoke-test
```

## Environment Variables

The helper scripts support these overrides:

- `OPENHDMAP_DOCKER_IMAGE` to choose a different Docker image tag
- `OPENHDMAP_CONFIG_DIR` to choose a different host configuration directory
- `OPENHDMAP_DATA_DIR` to choose a different persistent host data directory

Example:

```bash
OPENHDMAP_DOCKER_IMAGE=openhdmap:22.04 ./run_docker_gui.sh
```

## Troubleshooting

### `DISPLAY is not set`

You are not running inside an active X11 desktop session.
Either start the script from a graphical session or use a smoke test / headless validation mode instead.

### `xhost is required for GUI Docker runs`

Install `x11-xserver-utils` on the host:

```bash
sudo apt install x11-xserver-utils
```

### `cannot connect to X server`

Check that the host session exposes X11 and that local Docker access is allowed:

```bash
echo "$DISPLAY"
echo "$XAUTHORITY"
xhost
```

The helper script temporarily authorizes local user `root` for the containerized
GUI and revokes that exception automatically on exit.

### Qt / Chromium sandbox warnings

The scripts already set the necessary `QtWebEngine` / Chromium flags for container execution as root.
If you run custom Docker commands instead of the helper scripts, you must carry those flags over yourself.

### Low graphics performance

The GUI script exposes `/dev/dri` for hardware acceleration.
If acceleration still does not work on the host, check GPU permissions and container graphics support on your system.
