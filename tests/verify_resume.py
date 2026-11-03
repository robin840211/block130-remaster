"""Check saving and resuming an unfinished time-trial run on an unshown desktop."""
import argparse
import json
import shutil
from pathlib import Path
import struct
import time

from PIL import Image

from isolated_input import Mouse, put
from verify_isolated import ROOT, capture_surface, checked, post, run, u32
from verify_sound_packs import prepare

FORMAT = '<8sii8siiii50i50ii'
PANEL = (128, 120, 512, 392)


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)
    save = folder / 'block130-run.sav'

    def click(x, y, delay=.2):
        mouse.click(x, y)
        time.sleep(delay)

    def key(value=0x1b):
        checked(post(hwnd, 0x100, value, 1))
        time.sleep(.05)
        checked(post(hwnd, 0x101, value, 0xc0000001))
        time.sleep(.1)

    def wait(address, expected, timeout=12):
        end = time.monotonic() + timeout
        while u32(process, address) != expected and time.monotonic() < end:
            time.sleep(.03)
        assert u32(process, address) == expected, (hex(address), expected, u32(process, address))

    def record():
        fields = struct.unpack(FORMAT, save.read_bytes())
        return {'valid': fields[2], 'name': fields[3].split(b'\0')[0].decode(), 'stage': fields[5],
                'total': fields[6], 'stage_ms': fields[7]}

    def grab(name):
        mouse.move(0, 0)
        time.sleep(.2)
        capture_surface(process, folder / (name + '.png'))
        return Image.open(folder / (name + '.png')).convert('RGB')

    def mode_dialog():
        click(320, 240)
        wait(0x4b8e88, 2)
        time.sleep(.8)

    def time_trial():
        mode_dialog()
        click(u32(process, 0x4B8E78) * 8 + 30, (u32(process, 0x4B8E7C) + 4) * 16 + 8, 1.2)

    result = {}
    result['start'] = mouse.start_game(lambda name: capture_surface(process, folder / (name + '.png')))
    time.sleep(.5)
    first = record()
    assert first['valid'] == 1 and first['stage'] == 0 and first['total'] < 2000, first
    result['checkpoint_on_entry'] = True

    # Leave through END GAME after some time was spent.
    put(process, 0x41d47c, struct.pack('<i', 123456))
    put(process, 0x4251a0, struct.pack('<i', 4000))
    key()
    wait(0x4b8da8, 2)
    time.sleep(.8)
    click(320, 312)
    wait(0x421308, 0x40)
    left = record()
    assert left['stage'] == 0 and left['total'] == 123456 and left['stage_ms'] == 4000, left
    result['end_game_saves'] = True

    # CANCEL goes back to the mode dialog and keeps the save.
    phase = u32(process, 0x4baf20)
    time_trial()
    assert u32(process, 0x421308) == 0x40
    assert phase and u32(process, 0x4baf20) == phase, 'The title was set up again behind the prompt'
    prompt = grab('resume-prompt')
    time.sleep(.3)
    click(320, 368, 1.0)
    wait(0x4b8e88, 2)
    assert record()['valid'] == 1
    click(320, (u32(process, 0x4B8E7C) + 9) * 16 + 8)  # mode dialog CANCEL
    wait(0x4b8e88, 1)
    result['cancel_keeps_save'] = True

    # CONTINUE restarts the stage with the old clock.
    time_trial()
    click(320, 304, 1.0)
    wait(0x421308, 1, 15)
    total, stage_ms = u32(process, 0x41d47c), u32(process, 0x4251a0)
    assert 123456 <= total < 129000 and 4000 <= stage_ms < 10000 and u32(process, 0x425268) == 0, (total, stage_ms)
    result['continue_clock'] = True

    # Clearing a stage saves the next one.
    put(process, 0x425268, struct.pack('<i', 6))
    put(process, 0x421308, struct.pack('<i', 4))
    put(process, 0x4baf20, struct.pack('<i', 1))
    time.sleep(.3)
    click(300, 220)
    wait(0x421308, 2)
    time.sleep(.5)
    moved = record()
    assert moved['stage'] == 7 and moved['stage_ms'] == 0 and moved['total'] >= 123456, moved
    result['next_stage_checkpoint'] = True

    # RESTART drops the saved run and asks for the name.
    key()
    wait(0x4b8da8, 2)
    time.sleep(.8)
    click(320, 312)
    wait(0x421308, 0x40)
    time_trial()
    assert u32(process, 0x421308) == 0x40
    click(320, 336, 1.0)
    wait(0x421308, 0x80)
    assert record_valid(save) == 0
    result['restart_clears'] = True
    key()
    wait(0x421308, 0x40)
    time.sleep(.8)
    assert u32(process, 0x4b8e88) == 1
    return result


def record_valid(path):
    return struct.unpack(FORMAT, path.read_bytes())[2]


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'resume')
    args = parser.parse_args()
    source, folder = args.source.resolve(), args.work_dir.resolve()
    shutil.rmtree(folder, ignore_errors=True)
    prepare(source, folder)
    (folder / 'block130-run.sav').unlink(missing_ok=True)
    report = run('gdi', 1, False, source, folder, exercise)
    assert report['esc_exit'] and report['test_desktop_closed']
    print(json.dumps({'passed': True, 'scenario': report['scenario']}))
