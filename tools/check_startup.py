"""Exercise startup and intro input with an isolated, hidden Windows game."""
import ctypes
from ctypes import wintypes as w
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory
import time

from game_inputs import ROOT

BUILD = ROOT / 'build'
user = ctypes.WinDLL('user32', use_last_error=True)
user.FindWindowExW.argtypes = (w.HWND, w.HWND, w.LPCWSTR, w.LPCWSTR)
user.FindWindowExW.restype = w.HWND
user.GetWindowThreadProcessId.argtypes = (w.HWND, ctypes.POINTER(w.DWORD))
user.PostMessageW.argtypes = (w.HWND, w.UINT, w.WPARAM, w.LPARAM)


def window_for(pid):
    hwnd = None
    owner = w.DWORD()
    while hwnd := user.FindWindowExW(None, hwnd, 'GangstarWCH', None):
        user.GetWindowThreadProcessId(hwnd, ctypes.byref(owner))
        if owner.value == pid:
            return hwnd


def check(mode):
    profiles = BUILD / 'tests'
    profiles.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=profiles) as tmp:
        profile = Path(tmp)
        config = '[PC]\nWidth=1280\n'
        if mode == 'bypass':
            # Retired provider ID 1 must not select a different upscaler or interpolator.
            config += 'SuperResolution=1\nFrameGeneration=1\n'
        (profile / 'pc-settings.ini').write_text(config, 'ascii')
        tag = 'check-startup-' + mode
        log = BUILD / (tag + '.log')
        log.write_bytes(b'')
        args = ['--hidden', '--mute', '--step', '--trace', '--frames', '5',
                '--tag', tag, '--profile', profile.name, '--intro-frames',
                '2' if mode == 'end' else '1200']
        if mode == 'bypass':
            args.append('--skip-intro')
        process = subprocess.Popen([BUILD / 'GangstarWCH.exe', *args])
        deadline = time.monotonic() + 40

        def wait_for(test):
            while process.poll() is None and time.monotonic() < deadline:
                if result := test():
                    return result
                time.sleep(.005)
            raise AssertionError(log.read_text('utf-8'))

        def post(message, key=0, data=0):
            if not user.PostMessageW(hwnd, message, key, data):
                raise ctypes.WinError(ctypes.get_last_error())

        try:
            if mode in ('click', 'key', 'close'):
                hwnd = wait_for(lambda: window_for(process.pid))
                post(0x201, 1)                 # left press before ready
                post(0x100, 32, 1)             # Space before ready
                if mode == 'close':
                    post(0x10)
                else:
                    wait_for(lambda: 'Intro skip enabled' in log.read_text('utf-8'))
                    post(0x200, 1)             # drag and auto-repeat are not presses
                    post(0x100, 32, 1 << 30 | 1)
                    post(0x202)
                    post(0x101, 32)
                    time.sleep(.25)
                    assert 'MP4 presented' not in log.read_text('utf-8')
                    if mode == 'click':
                        post(0x201, 1)
                        post(0x202)
                    else:
                        post(0x100, 32, 1)
                        post(0x101, 32)
            process.wait(timeout=15 if mode in ('click', 'key') else 40)
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

        text = log.read_text('utf-8')
        assert process.returncode == 0 and 'FATAL' not in text, text
        if mode == 'close':
            assert 'GameRenderer started' not in text and 'XAudio2 submissions 0' in text, text
        else:
            assert 'complete frames=5' in text and 'unsupported=0' in text, text
        if mode in ('click', 'key'):
            assert text.count('Intro input ignored') >= 2, text
            assert text.index('GameRenderer started') < text.index('Intro skip enabled'), text
            enabled = re.search(r'Intro skip enabled at frame (\d+)', text)
            skipped = re.search(r'MP4 presented (\d+) frames \(skipped\)', text)
            assert enabled and skipped and int(skipped[1]) > int(enabled[1]), text
        elif mode == 'end':
            assert 'MP4 presented 2 frames (ended)' in text, text
        elif mode == 'bypass':
            assert 'MP4 first frame' not in text and 'Intro skip enabled' not in text, text
            assert re.search(r'D3D12 resize .* SR=0 .* FG=0 ', text), text
        print('OK', mode, *(line for line in text.splitlines()
                            if any(s in line for s in ('MP4 first', 'Startup ready', 'MP4 presented'))))


if __name__ == '__main__':
    for case in ('click', 'key', 'end', 'close', 'bypass'):
        check(case)
