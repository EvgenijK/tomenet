#!/usr/bin/env python3
"""SV-B-001 checks through production editor, SDL adapter and native scene."""
from pathlib import Path
import os
import subprocess
import tempfile

from sv_test_display import configure_display

configure_display(default='headless')

ROOT = Path(__file__).resolve().parents[1]
CC = os.environ.get("CC", "clang")
SDL_FLAGS = subprocess.check_output(["pkg-config", "--cflags", "--libs", "sdl3"], text=True).split()
SCENE_FLAGS = subprocess.check_output(["pkg-config", "--cflags", "--libs",
                                      "sdl3", "sdl3-ttf", "sdl3-mixer", "freetype2", "libsecret-1", "libpng", "libcurl"], text=True).split()
COMMON = ["src/client/sv/login/servers/endpoint.c", "src/client/sv/input/text-field.c"]


def check(binary, sources, flags=(), env=None):
    subprocess.run([CC, "-std=c99", "-Wall", "-Wextra", "-Werror", "-fsanitize=undefined",
                    "-Isrc/client/sv", *flags, *sources, "-o", str(binary)], cwd=ROOT, check=True)
    subprocess.run([str(binary)], cwd=ROOT, env=env, check=True)


with tempfile.TemporaryDirectory(prefix="sv-endpoint-") as temp:
    directory = Path(temp)
    build = subprocess.check_output(
        ["make", "-s", "-f", "makefile.sv", "-j4", "tomenet-sv", "sv-endpoint-scene-check"],
        cwd=ROOT / "src", text=True)
    scene_binary = Path(next(line.split("=", 1)[1] for line in build.splitlines()
                             if line.startswith("SV_ENDPOINT_SCENE_CHECK=")))
    objects = scene_binary.parent.parent
    config_objects = [str(objects / name) for name in
                      ("ui/widget-settings-config.o", "files/files.o", "settings/config.o")]
    json_flags = subprocess.check_output(["pkg-config", "--libs", "jansson"], text=True).split()
    check(directory / "endpoint", ["tests/sv/endpoint.c", *COMMON,
                                   "src/client/sv/input/confirm.c"])
    for name, flags in (("native", ()), ("sticky", ("-DSDL3_STICKY_KEYS",))):
        check(directory / name, ["tests/sv/native-endpoint.c", *COMMON,
                                 "src/client/sv/login/ui/native-endpoint.c",
                                 "src/client/sv/input/key-encoding.c", *config_objects],
              (*flags, *SDL_FLAGS, *json_flags))
    check(directory / "credentials", ["tests/sv/credentials.c", *COMMON,
                                      "src/client/sv/login/account/credentials.c",
                                      "src/client/sv/login/ui/native-endpoint.c",
                                      "src/client/sv/input/key-encoding.c",
                                      "src/client/sv/credential/vault.c"], SCENE_FLAGS,
          dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
               DBUS_SESSION_BUS_ADDRESS="unix:path=/tmp/sv-vault-no-service"))
    check(directory / "birth-body-hotkeys", ["tests/sv/birth-body-hotkeys.c",
          "src/client/sv/login/creation/native-birth.c", "src/client/sv/login/creation/birth.c",
          "src/client/sv/input/key-encoding.c"], SDL_FLAGS)
    check(directory / "birth-stats-repeat", ["tests/sv/birth-stats-repeat.c",
          "src/client/sv/login/creation/native-birth.c", "src/client/sv/login/creation/birth.c",
          "src/client/sv/input/key-encoding.c", *config_objects], (*SDL_FLAGS, *json_flags))
    check(directory / "birth-mode-arrows", ["tests/sv/birth-mode-arrows.c",
          "src/client/sv/login/creation/native-birth.c", "src/client/sv/login/creation/birth.c",
          "src/client/sv/input/key-encoding.c", *config_objects], (*SDL_FLAGS, *json_flags))
    check(directory / "physical", ["tests/sv/physical.c",
                                   "src/client/sv/input/key-encoding.c"], SDL_FLAGS)
    check(directory / "metaserver", ["tests/sv/metaserver.c", *COMMON,
                                     "src/client/sv/login/servers/metaserver.c"], SDL_FLAGS)

    check(directory / "chronicle", ["tests/sv/chronicle.c",
                                     "src/client/sv/login/chronicle.c"], SCENE_FLAGS)

    binary = ROOT / "src/tomenet-sv"
    profile = directory / "profile"
    profile.mkdir()
    server_list = directory / "servers.txt"
    server_list.write_text("host.example 18349 Test server\nsecond.example 18350 Second server\n")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy", SDL_RENDER_DRIVER="software")
    command = [str(binary), "--endpoint", "--profile-root", str(profile),
               "--library", str(ROOT / "lib"), "--fixture-window", "1024x768", "--frames", "2"]
    selected = subprocess.run([*command, "--server", "host.example:18349"],
                              cwd=ROOT, env=env, text=True, capture_output=True, check=True)
    assert "SV endpoint selected host=host.example port=18349" in selected.stdout
    override = subprocess.run([*command, "--server", "host.example", "--port", "19000"],
                              cwd=ROOT, env=env, text=True, capture_output=True, check=True)
    assert "SV endpoint selected host=host.example port=19000" in override.stdout
    listing = subprocess.run([*command, "--server-list", str(server_list)],
                             cwd=ROOT, env=env, text=True, capture_output=True, check=True)
    assert "no contact attempted" in listing.stdout
    bad = subprocess.run([*command, "--server", "host.example:0"],
                         cwd=ROOT, env=env, text=True, capture_output=True)
    assert bad.returncode == 2 and "Invalid startup setting argument" in bad.stderr
    subprocess.run([str(scene_binary), str(profile), str(ROOT / "lib"), str(server_list)],
                   cwd=ROOT, env=env, check=True)
print("SV-B-001 endpoint, native input, physical keys, and SDL scene passed")
