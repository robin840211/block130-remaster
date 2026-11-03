"""Check the level editor's leave prompts and state reset on an unshown desktop."""
import argparse
import json
from pathlib import Path
import shutil
import time

from PIL import Image

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, run, u32

LEAVE_BOX = (208, 152, 432, 328)
UNSAVED_BOX = (176, 136, 464, 360)


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)
    custom = folder / 'custom'

    def click(x, y, delay=.15):
        mouse.click(x, y)
        time.sleep(delay)

    def key(value=0x1b):
        checked(post(hwnd, 0x100, value, 1))
        time.sleep(.04)
        checked(post(hwnd, 0x101, value, 0xc0000001))

    def state(value, timeout=12):
        end = time.monotonic() + timeout
        while u32(process, 0x421308) != value and time.monotonic() < end:
            time.sleep(.01)
        assert u32(process, 0x421308) == value, (hex(value), hex(u32(process, 0x421308)))

    def grab(name):
        mouse.move(0, 0)
        time.sleep(.15)
        capture_surface(process, folder / (name + '.png'))
        return Image.open(folder / (name + '.png')).convert('RGB')

    def same(a, b, box=None):
        return (a.crop(box) if box else a).tobytes() == (b.crop(box) if box else b).tobytes()

    def type_name(text):
        click(100, 448)
        for char in text:
            checked(post(hwnd, 0x102, ord(char), 0))

    def enter_editor():
        click(320, 344)
        state(0x200)
        time.sleep(.3)

    def leave_with(button_y):
        key()
        time.sleep(.9)
        click(320, button_y, .6)

    enter_editor()
    clean = grab('editor-clean')

    # An unmodified editor still asks before leaving.
    key()
    time.sleep(.9)
    leave_prompt = grab('leave-prompt')
    assert not same(leave_prompt, clean, LEAVE_BOX), 'Missing leave confirmation'
    state(0x200)
    click(320, 296, .9)
    assert same(grab('after-cancel'), clean), 'CANCEL did not return to the untouched editor'
    leave_with(232)  # YES
    state(0x40)
    enter_editor()
    assert same(grab('reentered-clean'), clean)

    # Edited and unsaved: SAVE / DISCARD / CANCEL.
    click(588, 76)  # another brick
    click(32, 24)
    type_name('scratch')
    edited = grab('edited')
    assert not same(edited, clean)
    key()
    time.sleep(.9)
    unsaved_prompt = grab('unsaved-prompt')
    assert not same(unsaved_prompt, edited, UNSAVED_BOX) and not same(unsaved_prompt, leave_prompt, UNSAVED_BOX)
    state(0x200)
    click(320, 304, .9)  # CANCEL
    assert same(grab('unsaved-cancel'), edited), 'CANCEL lost the edit'
    leave_with(272)  # DISCARD
    state(0x40)
    assert not list(custom.glob('*.txt')), 'DISCARD wrote a file'
    enter_editor()
    assert same(grab('after-discard'), clean), 'Editor state survived leaving'

    # SAVE writes the stage and then leaves with a clean editor next time.
    click(588, 48)
    click(32, 24)
    type_name('kept')
    leave_with(240)  # SAVE
    state(0x40)
    assert (custom / 'kept.txt').is_file(), 'SAVE did not write the stage'
    enter_editor()
    assert same(grab('after-save'), clean), 'Editor state survived a saved leave'

    # SAVE that fails keeps the editor and the work.
    click(32, 24)
    click(100, 448)
    checked(post(hwnd, 0x102, 8, 0))  # empty name
    failing = grab('failing')
    leave_with(240)  # SAVE with an invalid name
    time.sleep(.6)
    state(0x200)
    error = grab('save-error')
    assert not same(error, failing)
    click(320, 296, .9)  # OK
    assert same(grab('after-error'), failing, (0, 0, 640, 436)), 'Failed SAVE changed the editor'
    leave_with(272)  # DISCARD
    state(0x40)
    assert sorted(p.name for p in custom.glob('*.txt')) == ['kept.txt']
    return {'leave_prompt': True, 'unsaved_prompt': True, 'state_reset': True,
            'save_then_leave': True, 'failed_save_stays': True}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'leave')
    args = parser.parse_args()
    shutil.rmtree(args.work_dir, ignore_errors=True)
    report = run('gdi', 0, False, args.source, args.work_dir, exercise)
    assert report['esc_exit'] and report['before']['screen'] == report['after']['screen']
    print(json.dumps(report['scenario']))
