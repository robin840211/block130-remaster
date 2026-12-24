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
    from PIL import Image

    result = {}
    mouse = Mouse(process, hwnd)
    custom = folder / 'custom'
    assert custom.is_dir(), 'Startup did not create custom'

    def capture(name):
        time.sleep(0.15)
        path = folder / (name + '.png')
        capture_surface(process, path)
        return path

    def image_region(path, box):
        with Image.open(path) as image:
            return image.convert('RGB').crop(box).tobytes()

    def footer_pixels(path):
        return image_region(path, (0, 460, 640, 476))

    clean_capture = None

    def check_footer(path):
        assert clean_capture is not None
        assert footer_pixels(path) == footer_pixels(clean_capture), 'Editor controls footer changed'

    def key(value, repeats=0):
        checked(post(hwnd, 0x100, value, 0))
        time.sleep(0.1)
        for _ in range(repeats):
            checked(post(hwnd, 0x100, value, 0x40000001))
            time.sleep(0.05)
        checked(post(hwnd, 0x101, value, 0))
        time.sleep(0.7)

    def wait_state(expected, timeout=2):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            if u32(process, 0x421308) == expected:
                return
            time.sleep(0.02)
        capture('failure')
        raise AssertionError(('state', expected, u32(process, 0x421308)))

    def state(expected):
        wait_state(expected)

    def click(x, y, right=False):
        mouse.click(x, y, right=right)
        time.sleep(0.7)

    def name(value):
        click(120, 448)
        for char in value:
            checked(post(hwnd, 0x102, ord(char), 0))
        time.sleep(0.1)

    def snapshot():
        return [read(process, address, size) for address, size in PERSISTENT]

    def check_trial_persistent(before):
        current = snapshot()
        assert current[0] == before[0], 'Ranking table changed during trial'
        assert current[1] == before[1], 'Total ranking table changed during trial'
        assert current[2][4:] == before[2][4:], 'Nonzero stage times changed during trial'
        assert current[3][4:] == before[3][4:], 'Nonzero stage places changed during trial'
        assert current[5] == before[5], 'Rank changed during trial'
        assert current[6] == before[6], 'Unlock state changed during trial'

    def dismiss_notice(capture_name):
        path = capture(capture_name)
        check_footer(path)
        click(320, 296)
        state(0x200)
        return path

    def start_trial(capture_ready=False):
        key(0x74)
        state(2)
        if capture_ready:
            capture('trial-ready')
        wait_state(1, 12)
        assert u32(process, 0x421308) == 1

    def check_trial_objects():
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

    click(320, 304)  # LEVEL EDITOR on the title screen opens the stage page
    state(0x200)
    capture_empty = capture('stages-empty')
    # With no custom stage and one cleared stage, BUILT-IN lists more rows than CUSTOM has.
    put(process, 0x41D488 + 2 * 0x140, struct.pack('<i', 12345))
    click(248, 40)  # BUILT-IN
    click(100, 80)
    click(104, 40)  # back to CUSTOM, which is empty
    time.sleep(0.5)
    state(0x200)
    mouse.move(320, 304)
    time.sleep(0.2)
    whole = (0, 0, 640, 480)
    assert image_region(capture('stages-empty-again'), whole) == image_region(capture_empty, whole), \
        'The empty CUSTOM list changed after BUILT-IN'
    put(process, 0x41D488 + 2 * 0x140, struct.pack('<i', 5999999))
    result['empty_custom_after_builtin'] = True
    click(472, 404)  # NEW
    clean_capture = capture('editor-clean')

    click(568, 352)  # TEST an empty level
    dismiss_notice('empty-test-error')
    click(568, 320)  # SAVE an empty level
    dismiss_notice('empty-save-error')
    assert not list(custom.glob('*.txt'))
    result['empty_save_and_test_rejected'] = True

    click(588, 48)  # Select another slot before testing the complete first brick.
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
    click(568, 320)
    saved = custom / 'probe.txt'
    expected = 'BLOCK130 LEVEL 1\n' + ''.join(
        ' '.join(map(str, grid[row * 15:(row + 1) * 15])) + '\n' for row in range(26))
    saved_capture = dismiss_notice('editor-saved-popup')
    assert saved.read_text(encoding='utf-8') == expected
    result['all_types_save_and_erase'] = True

    # A fast drag fills the cells between two frames, and UNDO takes the whole stroke back.
    mouse.move(48, 200)
    time.sleep(0.1)
    checked(post(hwnd, 0x201, 1, (200 << 16) | 48))
    time.sleep(0.1)
    mouse.move(432, 200)
    time.sleep(0.1)
    checked(post(hwnd, 0x202, 0, (200 << 16) | 432))
    time.sleep(0.3)
    click(568, 320)
    dismiss_notice('stroke-saved-popup')
    stroke = list(grid)
    stroke[11 * 15 + 1:11 * 15 + 14] = [0] * 13
    assert saved.read_text(encoding='utf-8') == 'BLOCK130 LEVEL 1\n' + ''.join(
        ' '.join(map(str, stroke[row * 15:(row + 1) * 15])) + '\n' for row in range(26))
    click(568, 296)  # UNDO
    click(568, 320)
    dismiss_notice('undo-saved-popup')
    assert saved.read_text(encoding='utf-8') == expected
    result['stroke_fill_and_undo'] = True

    click(568, 392)  # STAGES: nothing unsaved, so no question
    stages_capture = capture('stages-list')
    assert image_region(stages_capture, (352, 64, 592, 272)) != image_region(
        capture_empty, (352, 64, 592, 272)), 'The saved stage has no preview'
    click(472, 404)  # NEW
    # A new stage with nothing on it leaves without a question, even after drawing and erasing.
    click(532, 48)
    click(480, 424)
    mouse.click(480, 424, right=True)
    time.sleep(0.5)
    key(0x1B)
    assert image_region(capture('empty-leave'), (0, 0, 640, 60)) == image_region(stages_capture, (0, 0, 640, 60))
    click(472, 404)  # NEW
    click(532, 48)
    click(480, 424)
    key(0x1B)
    time.sleep(0.9)
    capture('leave-prompt')
    click(320, 296)  # DISCARD the unsaved stage
    time.sleep(0.5)
    assert sorted(path.name for path in custom.glob('*.txt')) == ['probe.txt']
    click(100, 80)  # probe
    click(472, 348)  # EDIT
    loaded_capture = capture('editor-loaded')
    check_footer(loaded_capture)
    click(568, 328)
    dismiss_notice('post-load-saved-popup')
    assert saved.read_text(encoding='utf-8') == expected
    # A stage file that cannot be read shows an empty preview without a complaint,
    # refuses PLAY, and opens in the editor as an empty stage after saying so.
    (custom / 'bad.txt').write_text('BLOCK130 LEVEL 1\n0\n', encoding='utf-8')
    time.sleep(0.5)
    click(568, 392)  # STAGES
    click(100, 80)  # bad.txt sorts first
    mouse.move(0, 0)
    bad_selected = capture('bad-selected')
    assert image_region(bad_selected, (352, 64, 592, 272)) == image_region(capture_empty, (352, 64, 592, 272))
    click(472, 320)  # PLAY
    time.sleep(0.9)
    assert image_region(capture('bad-play-error'), (112, 152, 528, 328)) != image_region(
        bad_selected, (112, 152, 528, 328)), 'PLAY on a bad file showed no error'
    click(320, 296)
    time.sleep(0.9)
    state(0x200)
    click(472, 348)  # EDIT
    time.sleep(0.9)
    capture('bad-edit-error')
    click(320, 296)
    time.sleep(0.9)
    mouse.move(0, 0)
    bad_capture = capture('invalid-load-empty')
    box = (16, 16, 498, 290)
    assert image_region(bad_capture, box) == image_region(clean_capture, box), 'Invalid load did not give an empty stage'
    # The empty stage does not count as edited: leaving asks nothing.
    key(0x1B)
    time.sleep(0.9)
    click(100, 104)  # probe.txt
    click(472, 348)  # EDIT
    time.sleep(0.5)
    capture('probe-reloaded')
    # Invalid Windows device names fail without replacing the current file.
    name('CON')
    click(568, 320)
    dismiss_notice('name-error')
    assert not (custom / 'CON.txt').exists()
    name('probe')
    click(568, 320)
    dismiss_notice('post-name-saved-popup')
    assert saved.read_text(encoding='utf-8') == expected
    result['load_overwrite_and_invalid_loads_empty'] = True

    before = snapshot()
    start_trial(capture_ready=True)
    check_trial_objects()
    mouse.move(200, 440)
    time.sleep(0.2)
    paddle_before = u32(process, 0x49d288)
    key(0x1b)
    click(400, 360)  # CANCEL after moving the cursor away from the paddle.
    assert u32(process, 0x49d288) == paddle_before
    mouse.click(250, 440, right=True)
    time.sleep(0.3)
    assert u32(process, 0x498444) > 0
    capture('trial')

    original_state = u32(process, 0x421308)
    key(0x1B, repeats=3)  # Repeated keydown while held opens one pause.
    assert u32(process, 0x421308) == original_state
    pause_capture = capture('pause-open')
    key(0x1B, repeats=3)  # A held second press dismisses the pause once.
    assert u32(process, 0x421308) == original_state
    resumed_capture = capture('pause-esc-dismissed')
    assert image_region(pause_capture, (200, 128, 440, 180)) != image_region(
        resumed_capture, (200, 128, 440, 180)), 'Pause overlay did not dismiss'

    key(0x1B)
    assert u32(process, 0x421308) == original_state
    capture('pause-try-again')
    click(320, 280)
    state(2)
    wait_state(1, 12)
    check_trial_persistent(before)
    check_trial_objects()
    capture('trial-restarted')

    original_state = u32(process, 0x421308)
    key(0x1B)
    assert u32(process, 0x421308) == original_state
    capture('pause-back-to-editor')
    click(320, 312)
    state(0x200)
    assert snapshot() == before
    click(568, 320)
    dismiss_notice('post-trial-saved-popup')
    assert saved.read_text(encoding='utf-8') == expected
    result['trial_pause_retry_back_and_snapshot_restore'] = True

    start_trial()
    original_state = u32(process, 0x421308)
    key(0x1B)
    assert u32(process, 0x421308) == original_state
    capture('pause-right-dismiss')
    click(320, 240, right=True)
    assert u32(process, 0x421308) == original_state
    result['pause_right_dismiss_keeps_trial_state'] = True

    for trigger, address, value, result_state in (
        ('clear', 0x41D478, 0, 4), ('death', 0x4B8FC8, 0, 8)):
        if trigger == 'death':
            start_trial()
        put(process, address, struct.pack('<i', value))
        wait_state(result_state, 12)
        phase_deadline = time.monotonic() + 2
        while u32(process, 0x4BAF20) == 0 and time.monotonic() < phase_deadline:
            if u32(process, 0x421308) != result_state:
                raise AssertionError((trigger, 'left result state before animation phase'))
            time.sleep(0.02)
        assert u32(process, 0x4BAF20) > 0, (trigger, 'result phase did not advance')
        time.sleep(0.9)
        assert u32(process, 0x421308) == result_state, (trigger, 'returned before click')
        assert u32(process, 0x4BAF20) > 0, (trigger, 'result phase ended before capture')
        check_trial_persistent(before)
        capture(trigger + '-original-animation')
        click(320, 240)
        assert u32(process, 0x421308) == result_state, (trigger, 'click returned to the editor')
        capture(trigger + '-click-ignored')
        key(0x20)  # any key opens the menu over the result animation
        capture(trigger + '-pause-over-animation')
        click(320, 312)  # BACK TO EDITOR
        state(0x200)
        assert snapshot() == before, (trigger, 'persistent snapshot was not restored')
        assert saved.read_text(encoding='utf-8') == expected
        capture(trigger + '-editor-return')
    result['clear_death_click_return_and_persistent_restore'] = True

    # Pausing during READY keeps the READY animation behind the menu, like a normal game.
    key(0x74)
    state(2)
    deadline = time.monotonic() + 3
    while u32(process, 0x4BAF20) != 2 and time.monotonic() < deadline:
        time.sleep(0.02)
    capture('ready-before-pause')
    key(0x20)
    assert u32(process, 0x421308) == 2
    time.sleep(0.9)
    capture('ready-pause')
    click(320, 312)  # BACK TO EDITOR
    state(0x200)
    result['ready_pause_keeps_animation'] = True
    key(0x1B)  # back to the stage page, with probe selected
    time.sleep(0.9)
    capture('stages-return')
    click(472, 320)  # PLAY
    state(2)
    wait_state(1, 12)
    check_trial_objects()
    key(0x1B)
    capture('play-pause')
    click(320, 312)  # BACK TO STAGES
    state(0x200)
    assert snapshot() == before
    assert image_region(capture('stages-after-play'), (0, 0, 640, 60)) == image_region(stages_capture, (0, 0, 640, 60))
    result['play_from_stage_page'] = True

    click(100, 80)  # bad.txt
    click(472, 376)  # DELETE
    time.sleep(0.9)
    capture('delete-prompt')
    click(320, 288)  # CANCEL
    time.sleep(0.9)
    assert (custom / 'bad.txt').exists()
    click(472, 376)
    time.sleep(0.9)
    click(320, 256)  # YES
    time.sleep(0.5)
    assert sorted(path.name for path in custom.glob('*.txt')) == ['probe.txt']
    result['delete_asks_first'] = True

    click(248, 40)  # BUILT-IN with nothing cleared
    time.sleep(0.9)
    locked = capture('builtin-locked')
    click(320, 296)
    time.sleep(0.9)
    assert image_region(locked, (112, 152, 528, 328)) != image_region(capture('builtin-dismissed'), (112, 152, 528, 328))
    put(process, 0x41D488 + 2 * 0x140, struct.pack('<i', 12345))  # a record for stage 3 only
    click(248, 40)
    click(100, 80)
    mouse.move(0, 0)
    one = capture('builtin-one-cleared')
    click(100, 104)  # no second row
    mouse.move(0, 0)
    assert image_region(capture('builtin-one-row'), (32, 64, 320, 340)) == image_region(one, (32, 64, 320, 340))
    click(472, 348)  # USE AS TEMPLATE
    name('probe')  # another stage's file: SAVE asks first
    click(568, 320)
    time.sleep(0.5)
    capture('overwrite-prompt')
    click(320, 288)  # CANCEL
    time.sleep(0.5)
    assert saved.read_text(encoding='utf-8') == expected
    name('copy3')
    click(568, 320)
    dismiss_notice('template-saved-popup')
    stage3 = json.loads((ROOT / 'analysis' / 'generated' / 'stages.json').read_text(encoding='utf-8'))['stages'][2]['cells']
    flat = [value for row in stage3 for value in row] if isinstance(stage3[0], list) else stage3
    assert (custom / 'copy3.txt').read_text(encoding='utf-8') == 'BLOCK130 LEVEL 1\n' + ''.join(
        ' '.join(map(str, flat[row * 15:(row + 1) * 15])) + '\n' for row in range(26))
    name('probe')
    click(568, 320)
    time.sleep(0.5)
    click(320, 256)  # YES
    dismiss_notice('overwrite-saved-popup')
    assert saved.read_text(encoding='utf-8') == (custom / 'copy3.txt').read_text(encoding='utf-8')
    result['overwrite_asks_first'] = True
    put(process, 0x41D488 + 2 * 0x140, struct.pack('<i', 5999999))
    result['builtin_limited_and_template_copy'] = True
    key(0x1B)
    time.sleep(0.9)
    key(0x1B)
    time.sleep(0.9)
    state(0x40)
    result['editor_esc_returns_title'] = True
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
