#!/usr/bin/env python3
"""SV-B-002 native TCP contact through the production endpoint process."""
from pathlib import Path
import os
import socket
import struct
import subprocess
import tempfile
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
subprocess.run(['make', '-f', 'makefile.sv', 'tomenet-sv', '-j4'],
               cwd=ROOT / 'src', check=True, capture_output=True)


def exact(peer, size):
    data = b''
    while len(data) < size:
        part = peer.recv(size - len(data))
        if not part:
            raise AssertionError('early EOF')
        data += part
    return data


def text_field(peer):
    data = b''
    while not data.endswith(b'\0'):
        data += exact(peer, 1)
        assert len(data) <= 80
    return data


def overview(peer, observed, version):
    observed['login_start'] = exact(peer, 8 if version >= (4, 9, 2, 1, 0, 2) else 2)
    packet = bytes([162]) + struct.pack('>IIII', 8, 0, 0, 0)
    modern = version > (4, 5, 7, 0, 0, 0)
    mode = version > (4, 4, 9, 2, 0, 0)
    def row(name):
        data = bytes([12])
        if mode:
            data += struct.pack('>h', 0)
        data += b'\xffW\0' if name else b'\0'
        data += name + b'\0' + struct.pack('>hhh', 42 if name else 0, 0, 0)
        if modern:
            data += (b'at home\0' if name else b'\0')
        return data
    peer.sendall(packet + row(b'Hero') + row(b''))
    observed['choice'] = exact(peer, 1) + text_field(peer)
    peer.sendall(b'\0')


def serve(listener, observed):
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            observed['magic'] = exact(peer, 4)
            observed['real'] = text_field(peer)
            observed['port'] = exact(peer, 2)
            observed['marker'] = exact(peer, 1)
            observed['account'] = text_field(peer)
            observed['host'] = text_field(peer)
            observed['version'] = exact(peer, 2)
            observed['extended'] = exact(peer, 24)
            response = bytes([255, 0]) + struct.pack('>II6I', 0, 2, 4, 9, 4, 0, 0, 0)
            for byte in response:
                peer.sendall(bytes([byte]))
                time.sleep(0.001)
            observed['verify'] = exact(peer, 1) + text_field(peer) + text_field(peer) + text_field(peer)
            setup = bytes([2, 1, 122, 6]) + struct.pack('>I', 12345)
            setup += struct.pack('>IhBBBI', 5, 20, 1, 1, 1, 13)
            setup += bytes([50, 51, 49, 52, 48, 50]) + b'Human\0' + struct.pack('>I', 0x01020304)
            setup += bytes([50] * 6) + b'1 Hidden\0' + bytes([1, 2, 3, 4, 5, 6])
            setup += b'Trait\0' + struct.pack('>I', 0x09080706) + b'Hello'
            for byte in setup:
                peer.sendall(bytes([byte]))
                time.sleep(0.001)
            overview(peer, observed, (4, 9, 4, 0, 0, 0))
            # Keep a successful peer alive until the client completes its
            # bounded frame run; rendering cost is not a disconnect trigger.
            peer.settimeout(12)
            while peer.recv(1024):
                pass
    except Exception as error:
        observed['error'] = error


def serve_old_setup(listener, observed):
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            observed['magic'] = exact(peer, 4)
            observed['real'] = text_field(peer)
            observed['port_marker'] = exact(peer, 3)
            observed['account'] = text_field(peer)
            observed['host'] = text_field(peer)
            observed['version_offer'] = exact(peer, 26)
            peer.sendall(bytes([255, 0]) + struct.pack('>II6I', 0, 2, 4, 4, 3, 1, 0, 0))
            observed['verify'] = exact(peer, 1) + text_field(peer) + text_field(peer) + text_field(peer)
            setup = bytes([2, 1, 122, 6]) + struct.pack('>I', 12345)
            setup += struct.pack('>IhBBI', 3, 20, 1, 1, 12)
            setup += bytes([50] * 6) + b'R\0' + struct.pack('>I', 1)
            setup += bytes([50] * 6) + b'C\0' + b'Old'
            for byte in setup:
                peer.sendall(bytes([byte]))
                time.sleep(0.001)
            overview(peer, observed, (4, 4, 3, 1, 0, 0))
            # Keep a successful peer alive until the client completes its
            # bounded frame run; rendering cost is not a disconnect trigger.
            peer.settimeout(12)
            while peer.recv(1024):
                pass
    except Exception as error:
        observed['error'] = error


def reject(listener, observed, status):
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            exact(peer, 4)
            text_field(peer)
            exact(peer, 3)
            text_field(peer)
            text_field(peer)
            exact(peer, 26)
            peer.sendall(bytes([255, status]) + struct.pack('>II', 0, 0))
            observed['closed'] = peer.recv(1) == b''
    except Exception as error:
        observed['error'] = error


def fail_after_contact(listener, observed, phase):
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            exact(peer, 4)
            text_field(peer)
            exact(peer, 3)
            text_field(peer)
            text_field(peer)
            exact(peer, 26)
            peer.sendall(bytes([255, 0]) + struct.pack('>II6I', 0, 2, 4, 9, 4, 0, 0, 0))
            exact(peer, 1)
            text_field(peer)
            text_field(peer)
            text_field(peer)
            if phase == 'verify':
                peer.sendall(bytes([2, 1, 0]))
            else:
                peer.sendall(bytes([2, 1, 122, 6]) + struct.pack('>I', 12345))
                peer.sendall(struct.pack('>IhBBBI', 999999, 20, 0, 0, 0, 13))
            time.sleep(0.1)
    except Exception as error:
        observed['error'] = error


def serve_without_reply(listener, observed):
    try:
        peer, _ = listener.accept()
        with peer:
            observed['accepted'] = True
            time.sleep(11)
    except Exception as error:
        observed['error'] = error


def serve_version_branch(listener, observed, version, extended, status):
    """Supply exact version-boundary setup bytes to the native SV executable."""
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            observed['offer'] = (exact(peer, 4) + text_field(peer) + exact(peer, 3) +
                                 text_field(peer) + text_field(peer) + exact(peer, 26))
            flags = 2 if extended else 0
            reply = bytes([255, status]) + struct.pack('>II', 0, flags)
            if extended:
                reply += struct.pack('>6I', *version)
            for part in (reply[:1], reply[1:9], reply[9:]):
                if part:
                    peer.sendall(part)
            observed['verify'] = exact(peer, 1) + text_field(peer) + text_field(peer) + text_field(peer)
            effective = version if extended else (4, 9, 4, 0, 0, 0)
            has_traits = effective > (4, 4, 5, 10, 0, 0)
            has_recommendations = effective > (4, 4, 3, 1, 0, 0)
            setup = bytes([2, 1, 122, 6]) + struct.pack('>I', 12345)
            setup += struct.pack('>IhBB', 3, 20, 1, 1)
            if has_traits:
                setup += b'\x01'
            setup += struct.pack('>I', 13 if has_traits else 12)
            setup += bytes([50] * 6) + b'R\0' + struct.pack('>I', 0x01020304)
            setup += bytes([50] * 6) + b'C\0'
            if has_recommendations:
                setup += bytes([1, 2, 3, 4, 5, 6])
            if has_traits:
                setup += b'T\0' + struct.pack('>I', 0x05060708)
            setup += b'Old'
            for offset in range(0, len(setup), 3):
                peer.sendall(setup[offset:offset + 3])
                time.sleep(0.001)
            overview(peer, observed, effective)
            peer.settimeout(12)
            while peer.recv(1024):
                pass
    except Exception as error:
        observed['error'] = error


def serve_phase_failure(listener, observed, phase, payload):
    try:
        peer, _ = listener.accept()
        with peer:
            peer.settimeout(5)
            exact(peer, 4)
            text_field(peer)
            exact(peer, 3)
            text_field(peer)
            text_field(peer)
            exact(peer, 26)
            if phase != 'contact':
                peer.sendall(bytes([255, 0]) + struct.pack('>II6I', 0, 2, 4, 9, 4, 0, 0, 0))
                observed['verify'] = exact(peer, 1) + text_field(peer) + text_field(peer) + text_field(peer)
            if phase == 'setup':
                peer.sendall(bytes([2, 1, 122, 6]) + struct.pack('>I', 12345))
            if payload:
                peer.sendall(payload)
            peer.shutdown(socket.SHUT_WR)
            observed['closed'] = peer.recv(1) == b''
    except Exception as error:
        observed['error'] = error


def native_command(port, profile):
    return [str(ROOT / 'src/tomenet-sv'), '--endpoint', '--server', '127.0.0.1',
            '--port', str(port), '--account', 'Test', '--password-stdin',
            '--character', 'Hero', '-m',
            '--profile-root', str(profile), '--library', str(ROOT / 'lib'),
            '--fixture-window', '1024x768', '--frames', '200']


with tempfile.TemporaryDirectory(prefix='sv-contact-live-') as temp:
    profile = Path(temp) / 'profile'
    profile.mkdir()
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        observed = {}
        thread = threading.Thread(target=serve, args=(listener, observed), daemon=True)
        thread.start()
        command = native_command(listener.getsockname()[1], profile)
        run = subprocess.run(command, input='pw\n', text=True, capture_output=True,
                             cwd=ROOT, timeout=15,
                             env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                      SDL_RENDER_DRIVER='software'))
        thread.join(timeout=5)
        assert 'error' not in observed, observed.get('error')
        assert run.returncode == 0, (run.stdout, run.stderr)
        assert 'SV contact ready host=127.0.0.1' in run.stdout
        assert 'races=1 classes=1 traits=1 motd=5' in run.stdout
        assert observed['magic'] == struct.pack('>I', 12345)
        assert observed['real'] == b'PLAYER\0'
        assert observed['port'] == b'\0\0' and observed['marker'] == b'\xff'
        assert observed['account'] == b'Test\0' and observed['host'] == b'localhost\0'
        assert observed['version'] == b'\xff\xff'
        assert observed['verify'] == b'\x01PLAYER\0Test\0Z]\0'
        assert observed['login_start'][:4] == b'\x0c\0\xf4\x43'
        assert observed['choice'] == b'\x0cHero\0'
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        observed = {}
        thread = threading.Thread(target=serve_old_setup, args=(listener, observed), daemon=True)
        thread.start()
        run = subprocess.run(native_command(listener.getsockname()[1], profile),
                             input='pw\n', text=True, capture_output=True,
                             cwd=ROOT, timeout=15,
                             env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                      SDL_RENDER_DRIVER='software'))
        thread.join(timeout=5)
        assert 'error' not in observed, observed.get('error')
        assert run.returncode == 0, (run.stdout, run.stderr)
        assert 'server=4.4.3.1.0.0 races=1 classes=1 traits=0 motd=3' in run.stdout
        assert observed['magic'] == struct.pack('>I', 12345)
        assert observed['real'] == b'PLAYER\0'
        assert observed['port_marker'] == b'\0\0\xff'
        assert observed['account'] == b'Test\0' and observed['host'] == b'localhost\0'
        assert observed['version_offer'] == b'\xff\xff' + struct.pack('>6I',
            4, 9, 4, 0, 0, 402000000)
        assert observed['verify'] == b'\x01PLAYER\0Test\0Z]\0'
        assert observed['login_start'] == b'\x0c\0'
        assert observed['choice'] == b'\x0cHero\0'
    for version, extended, status in [((4, 4, 3, 1, 0, 0), True, 0),
                                      ((4, 4, 3, 2, 0, 0), True, 0),
                                      ((4, 4, 5, 10, 0, 0), True, 0),
                                      ((4, 4, 5, 10, 0, 1), True, 0),
                                      ((4, 9, 4, 0, 0, 0), True, 3),
                                      ((0, 0, 0, 0, 0, 0), False, 0)]:
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            observed = {}
            thread = threading.Thread(target=serve_version_branch,
                                      args=(listener, observed, version, extended, status), daemon=True)
            thread.start()
            command = native_command(listener.getsockname()[1], profile)
            command[-1] = '50'
            run = subprocess.run(command, input='pw\n', text=True, capture_output=True,
                                 cwd=ROOT, timeout=10,
                                 env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                          SDL_RENDER_DRIVER='software'))
            thread.join(timeout=4)
            assert 'error' not in observed, (version, observed)
            assert run.returncode == 0, (version, run.stdout, run.stderr)
            effective = version if extended else (4, 9, 4, 0, 0, 0)
            expected_version = '.'.join(map(str, effective))
            expected_traits = int(effective > (4, 4, 5, 10, 0, 0))
            assert (f'server={expected_version} races=1 classes=1 '
                    f'traits={expected_traits} motd=3') in run.stdout, run.stdout
            assert observed['offer'] == (struct.pack('>I', 12345) + b'PLAYER\0\0\0\xff' +
                                         b'Test\0localhost\0\xff\xff' +
                                         struct.pack('>6I', 4, 9, 4, 0, 0, 402000000))
            assert observed['verify'] == b'\x01PLAYER\0Test\0Z]\0'
            if effective >= (4, 9, 2, 1, 0, 2):
                assert observed['login_start'][:4] == b'\x0c\0\xf4\x43'
            else:
                assert observed['login_start'] == b'\x0c\0'
            assert observed['choice'] == b'\x0cHero\0'
    for phase, payload, reason in [
            ('contact', b'\xff\0\0', 'Server closed the connection'),
            ('contact', b'\x00', 'Invalid contact or network packet'),
            ('contact', bytes([255, 0]) + struct.pack('>II6I',
                0, 2, 0x80000000, 9, 4, 0, 0, 0), 'Invalid contact or network packet'),
            ('verify', b'\x02\x01', 'Verification failed'),
            ('verify', b'\x02\x01\x00', 'Verification failed'),
            ('setup', b'\0\0\0', 'closed the connection before its configuration was received'),
            ('setup', struct.pack('>IhBBBI', 999999, 20, 0, 0, 0, 13),
             'sent configuration this client cannot read')]:
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            observed = {}
            thread = threading.Thread(target=serve_phase_failure,
                                      args=(listener, observed, phase, payload), daemon=True)
            thread.start()
            run = subprocess.run(native_command(listener.getsockname()[1], profile),
                                 input='pw\n', text=True, capture_output=True,
                                 cwd=ROOT, timeout=10,
                                 env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                          SDL_RENDER_DRIVER='software'))
            thread.join(timeout=4)
            assert 'error' not in observed and observed.get('closed'), (phase, observed)
            assert run.returncode == 1 and reason in run.stderr, (phase, run.stdout, run.stderr)
            assert 'SV contact ready' not in run.stdout, run.stdout
    for status_code, reason in [(1, 'client version too old'),
                                (2, 'game is full'),
                                (4, 'another character is online'),
                                (5, 'invalid password'),
                                (6, 'duplicate login'),
                                (7, 'invalid account name'),
                                (8, 'account in use from another address'),
                                (9, 'server socket error'),
                                (10, 'invalid identity'),
                                (11, 'members only'),
                                (12, 'temporarily banned'),
                                (13, 'incompatible version'),
                                (14, 'account name too short'),
                                (15, 'account in use on this PC'),
                                (16, 'server closing')]:
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            observed = {}
            thread = threading.Thread(target=reject,
                                      args=(listener, observed, status_code), daemon=True)
            thread.start()
            command = native_command(listener.getsockname()[1], profile)
            run = subprocess.run(command, input='pw\n', text=True, capture_output=True,
                                 cwd=ROOT, timeout=15,
                                 env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                          SDL_RENDER_DRIVER='software'))
            thread.join(timeout=5)
            assert 'error' not in observed and observed.get('closed'), observed
            assert run.returncode == 1, (run.stdout, run.stderr)
            assert reason in run.stderr, (status_code, run.stderr)
    for phase, status in [('verify', 'Verification failed'), ('setup', 'sent configuration this client cannot read')]:
        with socket.socket() as listener:
            listener.bind(('127.0.0.1', 0))
            listener.listen(1)
            observed = {}
            thread = threading.Thread(target=fail_after_contact,
                                      args=(listener, observed, phase), daemon=True)
            thread.start()
            run = subprocess.run(native_command(listener.getsockname()[1], profile),
                                 input='pw\n', text=True, capture_output=True,
                                 cwd=ROOT, timeout=15,
                                 env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                          SDL_RENDER_DRIVER='software'))
            thread.join(timeout=5)
            assert 'error' not in observed, observed.get('error')
            assert run.returncode == 1, (phase, run.stdout, run.stderr)
            assert status in run.stderr, (phase, run.stderr)
    with socket.socket() as reserved:
        reserved.bind(('127.0.0.1', 0))
        closed_port = reserved.getsockname()[1]
    run = subprocess.run(native_command(closed_port, profile), input='pw\n',
                         text=True, capture_output=True, cwd=ROOT, timeout=15,
                         env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                  SDL_RENDER_DRIVER='software'))
    assert run.returncode == 1 and 'Cannot open server socket' in run.stderr
    invalid_host = 'a' * 64 + '.invalid'
    dns_command = native_command(closed_port, profile)
    dns_command[dns_command.index('127.0.0.1')] = invalid_host
    run = subprocess.run(dns_command, input='pw\n', text=True, capture_output=True,
                         cwd=ROOT, timeout=15,
                         env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                  SDL_RENDER_DRIVER='software'))
    assert run.returncode == 1 and 'Cannot resolve server address' in run.stderr, run.stderr
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        observed = {}
        thread = threading.Thread(target=serve_without_reply,
                                  args=(listener, observed), daemon=True)
        thread.start()
        command = native_command(listener.getsockname()[1], profile)
        command[-1] = '800'
        run = subprocess.run(command, input='pw\n', text=True, capture_output=True,
                             cwd=ROOT, timeout=18,
                             env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_VIDEO_DRIVER="dummy", SDL_AUDIODRIVER="dummy", SDL_AUDIO_DRIVER="dummy",
                                      SDL_RENDER_DRIVER='software'))
        thread.join(timeout=12)
        assert observed.get('accepted') and 'error' not in observed, observed
        assert run.returncode == 1 and 'Server timed out' in run.stderr, run.stderr
print('SV native TCP contact passed')
