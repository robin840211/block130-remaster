"""Check native damage variants and title on an unshown desktop."""
import argparse
import json
from pathlib import Path
import struct
import time

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, read, run, u32


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)

    def click(x, y, delay=.12):
        mouse.click(x, y)
        time.sleep(delay)

    def key(value):
        checked(post(hwnd, 0x100, value, 1))
        time.sleep(.04)
        checked(post(hwnd, 0x101, value, 0xc0000001))

    def state(value, timeout=12):
        end = time.monotonic() + timeout
        while u32(process, 0x421308) != value and time.monotonic() < end:
            time.sleep(.01)
        assert u32(process, 0x421308) == value

    assert read(process, 0x41b2c8, 4) == read(process, 0x41b3e4, 4) == b'1.30'
    capture_surface(process, folder / 'title-remaster.png')
    click(320, 304)
    state(0x200)
    click(472, 404, .4)  # NEW on the stage page
    click(588, 48)
    grid = [-1] * 390
    column = 0
    for slot, variants in ((0, (0, 1, 0)), (2, (2, 3, 4, 2)),
                           (5, (7, 8, 7)), (7, (10, 11, 10)), (12, (16, 17, 16))):
        x, y = 532 + slot % 2 * 56, 48 + slot // 2 * 28
        for value in variants:
            click(x, y)
            cell = column
            click(32 + cell % 15 * 32, 24 + cell // 15 * 16)
            grid[cell] = value
            column += 1
    # Hold blue selection: one edge advances it to 3, holding must not cycle again.
    click(532, 76)
    mouse.move(532, 76)
    checked(post(hwnd, 0x201, 1, (76 << 16) | 532))
    time.sleep(.6)
    checked(post(hwnd, 0x202, 0, (76 << 16) | 532))
    time.sleep(.15)
    click(96, 40)
    grid[17] = 3
    # Switching away and back retains the selected damage stage.
    click(588, 48)
    click(532, 76)
    click(128, 40)
    grid[18] = 3
    capture_surface(process, folder / 'damage-palette.png')
    click(100, 448)
    for char in 'damage':
        checked(post(hwnd, 0x102, ord(char), 0))
    click(568, 328, .8)
    saved = folder / 'custom' / 'damage.txt'
    expected = 'BLOCK130 LEVEL 1\n' + ''.join(
        ' '.join(map(str, grid[row * 15:(row + 1) * 15])) + '\n' for row in range(26))
    assert saved.read_text(encoding='utf-8') == expected
    click(320, 296, .8)
    click(568, 392, .8)  # STAGES
    click(100, 80, .4)
    click(472, 348, .8)  # EDIT
    key(0x74)
    state(2)
    blocks = read(process, 0x4290d8, 390 * 0x490)
    for i, value in enumerate(grid):
        assert struct.unpack_from('<ii', blocks, i * 0x490) == (
            (1, 9999) if value < 0 else (2, value)), (i, value)
    capture_surface(process, folder / 'damage-trial.png')
    state(1)
    key(0x1b)
    time.sleep(.8)
    click(320, 312)
    state(0x200)
    key(0x1b)
    time.sleep(.9)
    key(0x1b)  # stage page, then the title
    state(0x40)
    time.sleep(.2)
    return {'all_damage_cycles': True, 'held_click_single_step': True,
            'selection_remembered': True, 'save_load_native_trial_types': True,
            'original_version': '1.30', 'title': '1.30 remaster'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'damage')
    args = parser.parse_args()
    report = run('gdi', 0, False, args.source, args.work_dir, exercise)
    assert report['esc_exit'] and report['before']['screen'] == report['after']['screen']
    print(json.dumps(report['scenario']))
