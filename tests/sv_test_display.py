#!/usr/bin/env python3
"""Run SV checks without using the working desktop unless explicitly requested."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import re
import secrets
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time


MODES = ('headless', 'virtual', 'desktop')
_ACTIVE = '_SV_TEST_DISPLAY_ACTIVE'
_WM_ACTIVE = '_SV_TEST_WM_ACTIVE'


class DisplayError(RuntimeError):
    pass


class _Interrupted(BaseException):
    def __init__(self, signum):
        self.signum = signum


def _mode(default):
    mode = os.environ.get('SV_TEST_DISPLAY', default)
    if mode not in MODES:
        raise DisplayError(f'Unknown SV_TEST_DISPLAY={mode!r}; choose {", ".join(MODES)}')
    if not sys.platform.startswith('linux'):
        raise DisplayError('SV test display isolation currently supports Linux only')
    return mode


def _environment(mode):
    env = dict(os.environ, SV_TEST_DISPLAY=mode)
    env.pop(_ACTIVE, None)
    env.pop(_WM_ACTIVE, None)
    if mode != 'desktop':
        env['SDL_VIDEO_DRIVER'] = env['SDL_VIDEODRIVER'] = (
            'dummy' if mode == 'headless' else 'x11')
        env.setdefault('SDL_RENDER_DRIVER', 'software')
        env.pop('WAYLAND_DISPLAY', None)
        env.pop('DISPLAY', None)
        env.pop('XAUTHORITY', None)
    audio = env.get('SV_TEST_AUDIO_DRIVER', 'dummy')
    env['SDL_AUDIO_DRIVER'] = env['SDL_AUDIODRIVER'] = audio
    return env


def _report(env, screen=None):
    fields = ('SV_TEST_DISPLAY', 'DISPLAY', 'SDL_VIDEO_DRIVER', 'SDL_VIDEODRIVER',
              'SDL_RENDER_DRIVER', 'SDL_AUDIO_DRIVER', 'SDL_AUDIODRIVER')
    metadata = {key: env.get(key) for key in fields}
    if screen:
        metadata['virtualScreen'] = screen
    print('SV test display: ' + json.dumps(metadata, sort_keys=True),
          file=sys.stderr, flush=True)


def _stop(process):
    """Stop the whole session, including children left behind by a timed-out test."""
    if process is None:
        return
    try:
        os.killpg(process.pid, signal.SIGTERM)
    except ProcessLookupError:
        pass
    # The group may still contain children after its leader has exited.
    deadline = time.monotonic() + 2
    while time.monotonic() < deadline:
        try:
            os.killpg(process.pid, 0)
        except ProcessLookupError:
            break
        process.poll()
        time.sleep(0.05)
    try:
        os.killpg(process.pid, signal.SIGKILL)
    except ProcessLookupError:
        pass
    process.wait()


def _authority(path, cookie, number=b''):
    # FamilyWild allows local clients regardless of hostname. Xvfb reads the
    # cookie before its allocated display number is known; clients read it after.
    fields = (b'', number, b'MIT-MAGIC-COOKIE-1', cookie)
    path.write_bytes(struct.pack('!H', 65535) + b''.join(
        struct.pack('!H', len(value)) + value for value in fields))
    path.chmod(0o600)


@contextmanager
def _window_manager(env, requested, log):
    if not requested:
        yield
        return
    executable = next((shutil.which(name) for name in
                       (('openbox', 'xfwm4') if requested == 'auto' else (requested,))
                       if shutil.which(name)), None)
    xprop = shutil.which('xprop')
    if not executable or not xprop:
        raise DisplayError('This check needs an EWMH window manager inside Xvfb: '
                           'install openbox or xfwm4, and xprop. No desktop fallback was attempted.')
    command = [executable]
    if Path(executable).name == 'xfwm4':
        bus = shutil.which('dbus-run-session')
        if not bus:
            raise DisplayError('xfwm4 isolation requires dbus-run-session')
        command = [bus, '--', executable, '--compositor=off', '--vblank=off']
    wm_env = dict(env)
    wm_home = Path(log.name).parent / 'wm-home'
    for variable, folder in (('HOME', wm_home),
                             ('XDG_CONFIG_HOME', wm_home / 'config'),
                             ('XDG_CACHE_HOME', wm_home / 'cache'),
                             ('XDG_DATA_HOME', wm_home / 'data'),
                             ('XDG_STATE_HOME', wm_home / 'state')):
        folder.mkdir(parents=True, exist_ok=True)
        wm_env[variable] = str(folder)
    manager = None
    try:
        manager = subprocess.Popen(command, env=wm_env, stdout=log, stderr=log,
                                   start_new_session=True)
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline and manager.poll() is None:
            try:
                result = subprocess.run([xprop, '-root', '_NET_SUPPORTING_WM_CHECK'],
                                        env=wm_env, capture_output=True, text=True, timeout=2)
            except subprocess.TimeoutExpired:
                raise DisplayError('Virtual window manager readiness probe timed out') from None
            if result.returncode == 0 and re.search(r'window id # 0x[1-9a-fA-F][0-9a-fA-F]*', result.stdout):
                env[_WM_ACTIVE] = executable
                print('SV test display: window manager=' + executable,
                      file=sys.stderr, flush=True)
                yield
                return
            time.sleep(0.05)
        log.seek(0)
        raise DisplayError('Virtual window manager did not become ready: ' +
                           log.read().decode(errors='replace')[-2000:])
    finally:
        _stop(manager)


@contextmanager
def _display(mode, screen, wm=None):
    env = _environment(mode)
    if mode != 'virtual':
        _report(env)
        yield env
        return
    executable = shutil.which('Xvfb')
    if not executable:
        raise DisplayError('Xvfb is required for virtual checks. Install Xvfb or put it on PATH. '
                           'No desktop fallback was attempted.')
    if not re.fullmatch(r'[1-9][0-9]*x[1-9][0-9]*x(?:16|24|32)', screen):
        raise DisplayError('Virtual screen must be WIDTHxHEIGHTxDEPTH, e.g. 1920x1080x24')
    with tempfile.TemporaryDirectory(prefix='sv-test-display-') as temporary:
        authority = Path(temporary) / 'Xauthority'
        cookie = secrets.token_bytes(16)
        _authority(authority, cookie)
        read_fd, write_fd = os.pipe()
        server = None
        try:
            with (Path(temporary) / 'xvfb.log').open('w+b') as log:
                server = subprocess.Popen(
                    [executable, '-displayfd', str(write_fd), '-screen', '0', screen,
                     '-nolisten', 'tcp', '-noreset', '-auth', str(authority)],
                    pass_fds=(write_fd,), stdout=log, stderr=log,
                    start_new_session=True)
                os.close(write_fd)
                write_fd = None
                number = b''
                deadline = time.monotonic() + 10
                while b'\n' not in number and time.monotonic() < deadline:
                    if select.select([read_fd], [], [], 0.1)[0]:
                        chunk = os.read(read_fd, 64)
                        if not chunk:
                            break
                        number += chunk
                    if server.poll() is not None:
                        break
                number = number.strip()
                if not number.isdigit() or server.poll() is not None:
                    log.seek(0)
                    detail = log.read().decode(errors='replace')[-2000:]
                    raise DisplayError(f'Xvfb failed to start: {detail or "display allocation timed out"}')
                _authority(authority, cookie, number)
                env['DISPLAY'] = ':' + number.decode('ascii')
                env['XAUTHORITY'] = str(authority)
                _report(env, screen)
                with (Path(temporary) / 'wm.log').open('w+b') as wm_log:
                    with _window_manager(env, wm, wm_log):
                        yield env
        finally:
            os.close(read_fd)
            if write_fd is not None:
                os.close(write_fd)
            _stop(server)


def _execute(command, mode, screen='1920x1080x24', timeout=None, wm=None):
    previous = {}
    child = None

    def interrupted(signum, frame):
        raise _Interrupted(signum)

    try:
        for signum in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
            previous[signum] = signal.signal(signum, interrupted)
        with _display(mode, screen, wm) as env:
            env[_ACTIVE] = mode
            try:
                child = subprocess.Popen(command, env=env, start_new_session=True)
                code = child.wait(timeout=timeout)
                return code if code >= 0 else 128 - code
            finally:
                _stop(child)
    except subprocess.TimeoutExpired:
        print(f'SV test display: command exceeded timeout ({timeout}s)', file=sys.stderr)
        return 124
    except _Interrupted as error:
        return 128 + error.signum
    except (DisplayError, OSError) as error:
        print(f'SV test display: {error}', file=sys.stderr)
        return 2
    finally:
        for signum, handler in previous.items():
            signal.signal(signum, handler)


def configure_display(default='virtual', window_manager=False):
    """Call after argument parsing, before launching SDL subprocesses.

    Headless setup stays in-process, preserving runpy-based diagnostic callers.
    Virtual and desktop modes re-run the script once under lifetime supervision.
    Per-scenario environment overrides should be applied after this call.
    """
    try:
        mode = _mode(default)
        wm = os.environ.get('SV_TEST_WM') or ('auto' if window_manager else None)
        if os.environ.get(_ACTIVE) == mode and (
                mode != 'virtual' or not wm or os.environ.get(_WM_ACTIVE)):
            return
        if mode == 'headless':
            env = _environment(mode)
            # Replace rather than update: DISPLAY/Wayland must also be removed.
            os.environ.clear()
            os.environ.update(env)
            _report(env)
            return
        raise SystemExit(_execute([sys.executable, *sys.argv], mode, wm=wm))
    except DisplayError as error:
        print(f'SV test display: {error}', file=sys.stderr)
        raise SystemExit(2) from None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode', choices=MODES, default=os.environ.get('SV_TEST_DISPLAY', 'virtual'))
    parser.add_argument('--screen', default='1920x1080x24')
    parser.add_argument('--wm', default=os.environ.get('SV_TEST_WM'),
                        help='optional virtual-screen WM executable, or auto (openbox/xfwm4)')
    parser.add_argument('--timeout', type=float,
                        help='command timeout in seconds (display startup has separate bounds)')
    parser.add_argument('command', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ['--'] else args.command
    if not command:
        parser.error('a command is required after --')
    if args.timeout is not None and args.timeout <= 0:
        parser.error('--timeout must be positive')
    try:
        # Validate env-derived defaults as well as explicit --mode choices.
        if args.mode not in MODES or not sys.platform.startswith('linux'):
            raise DisplayError('Choose headless, virtual or desktop on Linux')
    except DisplayError as error:
        parser.error(str(error))
    return _execute(command, args.mode, args.screen, args.timeout, args.wm)


if __name__ == '__main__':
    raise SystemExit(main())
