"""Exercise the OPTIONS panels: live changes, SAVE, DEFAULTS and the two prompts."""
import argparse
import configparser
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import time

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, run, u32
from verify_sound_packs import prepare

DISPLAY, SOUND, OTHER = (120, 144), (120, 176), (120, 208)
SAVE, DEFAULTS, CLOSE = (120, 304), (120, 336), (120, 368)


def row(index):
    return 408, 144 + index * 32


def settings(folder):
    parser = configparser.ConfigParser()
    parser.read(folder / 'block130-modern.ini', encoding='utf-8-sig')
    return parser


def client_width(hwnd):
    rect = wintypes.RECT()
    ctypes.windll.user32.GetClientRect(hwnd, ctypes.byref(rect))
    return rect.right


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)
    result = {}

    def click(point, settle=0.4, right=False):
        mouse.click(*point, right=right)
        time.sleep(settle)

    def shot(name):
        mouse.move(620, 460)
        time.sleep(0.2)
        capture_surface(process, folder / (name + '.png'))
        return (folder / (name + '.png')).read_bytes()

    click((320, 336), 1.2)
    assert u32(process, 0x4b8d38) == 2
    plain = shot('display')

    # A live setting changed and then discarded goes back and is not written.
    click(OTHER)
    click(row(0))
    changed = shot('other-limit-off')
    click(CLOSE, 1.2)
    assert u32(process, 0x4b8d38) == 2, 'OPTIONS closed over unsaved changes'
    shot('unsaved')
    click((320, 328), 1.2)  # CANCEL keeps the panel and the change
    assert shot('other-after-cancel') == changed
    post(hwnd, 0x100, 0x1B, 0); post(hwnd, 0x101, 0x1B, 0)
    time.sleep(1.2)
    click((320, 296), 1.5)  # DISCARD
    assert u32(process, 0x4b8d38) == 1
    assert not settings(folder).has_option('Input', 'LimitMouseMoves')
    result['discard'] = True

    # The window size follows at once and stays inside the work area.
    click((320, 336), 1.2)
    assert shot('display-again') == plain
    widths = [client_width(hwnd)]
    for _ in range(8):
        click(row(1), 0.6)
        widths.append(client_width(hwnd))
    assert len(set(widths)) > 1 and 640 in widths, widths
    assert all(width % 320 == 0 for width in widths), widths
    result['window_widths'] = widths

    # Debris is a plain switch on the game's own flag.
    assert u32(process, 0x4b8fd8) == 1
    click(row(4))
    assert u32(process, 0x4b8fd8) == 0 and u32(process, 0x4b8e18) == 1
    click(row(4))
    assert u32(process, 0x4b8fd8) == 1
    result['debris_switch'] = True

    # Scaling waits for a restart: SAVE says so and keeps the panel open.
    click(row(2))
    click(SAVE, 1.2)
    shot('restart-notice')
    saved = settings(folder)
    assert saved.get('Display', 'Scaling') == 'soft'
    assert saved.getint('Display', 'Width') == widths[-1]
    click((320, 296), 1.2)  # OK
    assert u32(process, 0x4b8d38) == 2
    click(CLOSE, 1.5)
    assert u32(process, 0x4b8d38) == 1, 'CLOSE asked although everything was saved'
    result['save_and_restart_notice'] = True

    # DEFAULTS only fills the panel; the file changes with SAVE.
    click((320, 336), 1.2)
    click(DEFAULTS)
    shot('defaults-pending')
    assert settings(folder).get('Display', 'Scaling') == 'soft'
    click(SAVE, 1.2)
    click((320, 296), 1.2)  # the restart notice again: scaling went back
    saved = settings(folder)
    assert saved.get('Display', 'Scaling') == 'smooth' and saved.getint('Display', 'Width') == 960
    click(row(2))
    click(SAVE, 1.2)
    click((320, 296), 1.2)
    click(DISPLAY, 0.4, True)  # the right button closes as well
    time.sleep(1.2)
    assert u32(process, 0x4b8d38) == 1
    result['defaults'] = True
    return result


def restarted(process, hwnd, folder):
    text = (folder / 'ddraw.ini').read_text(encoding='utf-8')
    assert '\nshader=Bilinear' in text, 'The saved scaling did not reach ddraw.ini'
    mouse = Mouse(process, hwnd)
    mouse.click(320, 336)
    time.sleep(1.2)
    mouse.move(620, 460)
    time.sleep(0.2)
    capture_surface(process, folder / 'display-restarted.png')
    mouse.click(*CLOSE)
    time.sleep(1.5)
    assert u32(process, 0x4b8d38) == 1
    return {'scaling_applied_at_start': True}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj/verify/options')
    args = parser.parse_args()
    source, work = args.source.resolve(), args.work_dir.resolve()
    prepare(source, work)
    first = run('gdi', 1, False, source, work, exercise)
    second = run('gdi', 1, False, source, work, restarted)
    report = {'first': first, 'second': second}
    (work / 'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps({'passed': True, 'evidence': str(work / 'result.json')}))
