"""Check that lost focus and stalls do not count as play time, on an unshown desktop."""
import argparse
import ctypes
import json
from pathlib import Path
import time

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, run, u32
from verify_sound_packs import prepare

ntdll = ctypes.WinDLL('ntdll')


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)

    def wait(address, expected, timeout=12):
        end = time.monotonic() + timeout
        while u32(process, address) != expected and time.monotonic() < end:
            time.sleep(.03)
        assert u32(process, address) == expected, (hex(address), expected, u32(process, address))

    def clock():
        return u32(process, 0x4251a0)

    result = {}
    mouse.start_game(lambda name: capture_surface(process, folder / (name + '.png')))
    time.sleep(.5)

    # A stall (as a window drag causes) is dropped; ordinary frames still count.
    before = clock()
    time.sleep(1)
    running = clock() - before
    assert 700 < running < 1500, running
    before = clock()
    assert ntdll.NtSuspendProcess(process) == 0
    time.sleep(2)
    assert ntdll.NtResumeProcess(process) == 0
    time.sleep(.3)
    stalled = clock() - before
    assert stalled < 700, stalled
    result['stall_not_counted'] = {'one_second_of_play': running, 'after_two_second_stall': stalled}

    # Losing focus pauses play and holds every frame until focus returns.
    checked(post(hwnd, 0x8, 0, 0))
    wait(0x4b8da8, 2)
    time.sleep(.3)
    frame, held = u32(process, 0x41ce50), clock()
    time.sleep(1.5)
    assert u32(process, 0x41ce50) == frame and clock() == held
    checked(post(hwnd, 0x7, 0, 0))
    time.sleep(1)
    assert u32(process, 0x41ce50) != frame
    assert u32(process, 0x421308) == 1 and u32(process, 0x4b8da8) != 1, 'the pause menu should still be open'
    assert clock() - held < 300, clock() - held
    result['focus_loss_pauses_and_holds'] = True
    mouse.click(320, 312)  # END GAME
    wait(0x421308, 0x40)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'focus')
    args = parser.parse_args()
    source, folder = args.source.resolve(), args.work_dir.resolve()
    prepare(source, folder)
    report = run('gdi', 1, False, source, folder, exercise)
    assert report['test_desktop_closed']
    print(json.dumps({'passed': True, 'scenario': report['scenario']}))
