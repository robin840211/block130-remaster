"""Exercise the editor through window messages on an unshown desktop."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import time

from isolated_input import Mouse, put
from verify_isolated import ROOT, capture_surface, checked, post, read, run, u32

TYPES = (0, 1, 2, 5, 6, 7, 9, 10, 12, 13, 14, 15, 16)
PERSISTENT = ((0x41D488, 0x3E80), (0x428F78, 0x140), (0x4251A0, 200),
              (0x4B8EF4, 200), (0x41D47C, 4), (0x49D298, 4),
              (0x41CE54, 4), (0x425268, 4), (0x49D284, 4))


def exercise(process, hwnd, folder):
    result = {}
    mouse = Mouse(process, hwnd)
    custom = folder / 'custom'
    assert custom.is_dir(), 'Startup did not create custom'

    def capture(name):
        time.sleep(0.15)
        return capture_surface(process, folder / (name + '.png'))

    def key(value, repeats=0):
        checked(post(hwnd, 0x100, value, 0))
        time.sleep(0.1)
        for _ in range(repeats):
            checked(post(hwnd, 0x100, value, 0x40000001))
            time.sleep(0.05)
        checked(post(hwnd, 0x101, value, 0))
        time.sleep(0.2)

    def state(expected):
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            if u32(process, 0x421308) == expected:
                return
            time.sleep(0.02)
        capture('failure')
        raise AssertionError(('state', expected, u32(process, 0x421308)))

    def click(x, y):
        mouse.click(x, y)
        time.sleep(0.1)

    def name(value):
        click(120, 448)
        for char in value:
            checked(post(hwnd, 0x102, ord(char), 0))
        time.sleep(0.1)

    def snapshot():
        return [read(process, address, size) for address, size in PERSISTENT]

    def editor():
        click(320, 359)
        time.sleep(1)
        assert u32(process, 0x4B8D38) == 2
        capture('options')
        click(320, 280)
        state(0x200)

    editor()
    click(568, 360)
    state(0x200)
    capture('empty-fail')
    click(568, 328)
    assert not list(custom.glob('*.txt'))
    result['empty_save_and_test_rejected'] = True
    grid = [-1] * 390
    for i, value in enumerate(TYPES):
        click(532 + (i % 2) * 56, 48 + (i // 2) * 28)
        click(32 + i * 32, 24)
        grid[i] = value
    # Exercise bottom/right limits and right-button erasure.
    click(480, 424)
    mouse.click(480, 424, right=True)
    click(532, 48)
    click(32, 40)
    grid[15] = 0
    name('probe')
    click(568, 328)
    saved = custom / 'probe.txt'
    expected = 'BLOCK130 LEVEL 1\n' + ''.join(
        ' '.join(map(str, grid[row * 15:(row + 1) * 15])) + '\n' for row in range(26))
    assert saved.read_text(encoding='utf-8') == expected
    capture('editor-saved')
    result['all_types_save_and_erase'] = True

    click(568, 264)  # NEW
    click(568, 296)  # LOAD
    capture('browser')
    click(100, 104)
    click(568, 328)
    assert saved.read_text(encoding='utf-8') == expected
    # Invalid load must preserve the existing draft and filename.
    (custom / 'bad.txt').write_text('BLOCK130 LEVEL 1\n0\n', encoding='utf-8')
    click(568, 296)
    click(100, 104)
    capture('invalid-fail')
    click(568, 328)
    assert saved.read_text(encoding='utf-8') == expected
    # Invalid Windows device names fail without replacing the current file.
    name('CON')
    click(568, 328)
    capture('name-fail')
    assert not (custom / 'CON.txt').exists()
    name('probe')
    click(568, 328)
    assert saved.read_text(encoding='utf-8') == expected
    result['load_overwrite_and_invalid_preserves_draft'] = True

    before = snapshot()
    key(0x74, repeats=3)  # F5
    state(1)
    blocks = read(process, 0x4290D8, 390 * 0x490)
    for i, value in enumerate(grid):
        offset = i * 0x490
        active, kind, mask = struct.unpack_from('<iii', blocks, offset)
        assert (active, kind) == ((1, 9999) if value < 0 else (2, value))
        if value >= 0:
            assert struct.unpack_from('<32i', blocks, offset + 12) == (1,) * 32
            assert struct.unpack_from('<d', blocks, offset + 0x90)[0] == 18 + (i % 15) * 32
            assert struct.unpack_from('<d', blocks, offset + 0x190)[0] == 18 + (i // 15) * 16
    assert struct.unpack_from('<i', blocks, 8)[0] == 15
    assert u32(process, 0x41D478) == 9
    mouse.click(250, 440, right=True)
    time.sleep(0.3)
    assert u32(process, 0x498444) > 0
    capture('trial')
    key(0x1B, repeats=3)
    state(0x200)
    assert snapshot() == before
    click(568, 328)
    assert saved.read_text(encoding='utf-8') == expected
    result['trial_original_objects_ball_and_esc_return'] = True

    for trigger, address, value in [('clear', 0x41D478, 0), ('death', 0x4B8FC8, 0)]:
        key(0x74)
        state(1)
        put(process, address, struct.pack('<i', value))
        state(0x200)
        assert snapshot() == before
        capture(trigger + '-return')
    result['clear_death_return_and_persistent_restore'] = True
    key(0x1B, repeats=3)
    state(0x40)
    result['editor_esc_returns_menu'] = True
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'editor')
    args = parser.parse_args()
    report = run('gdi', 1, False, args.source.resolve(), args.work_dir.resolve(), exercise)
    assert report['esc_exit'] and report['test_desktop_closed']
    assert report['before']['screen'] == report['after']['screen']
    report['editor_probe_sha256'] = hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
    (args.work_dir / 'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps({'passed': True, 'scenario': report['scenario']}))
