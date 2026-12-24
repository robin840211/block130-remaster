"""Type a name on the name entry page with the keyboard and start with Enter."""
import argparse
import json
from pathlib import Path
import time

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, read, run, u32
from verify_sound_packs import prepare


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)

    def wait_state(expected, timeout=12):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if u32(process, 0x421308) == expected:
                return
            time.sleep(0.03)
        capture_surface(process, folder / 'failure.png')
        raise AssertionError((expected, u32(process, 0x421308)))

    def typed(text):
        for character in text:
            checked(post(hwnd, 0x102, ord(character), 0))  # WM_CHAR
            time.sleep(0.08)
        time.sleep(0.2)

    def name():
        return read(process, 0x428F68, 8).split(b'\0')[0].decode('ascii')

    mouse.click(320, 240)  # GAME START
    time.sleep(1.2)
    mouse.click(280, 216)  # TIME TRIAL MODE
    wait_state(0x80)
    time.sleep(0.5)
    typed('\b' * 9)  # more than the name holds: the extra ones only sound the error
    assert name() == '' and u32(process, 0x41D480) == 0
    typed('Ab 1!')
    assert name() == 'Ab 1!' and u32(process, 0x41D480) == 5
    typed('\x7f\x01\t')  # outside the page's own keys
    assert name() == 'Ab 1!'
    typed('xyz9')  # seven at most
    assert name() == 'Ab 1!xy' and u32(process, 0x41D480) == 7
    typed('\b\bQ')
    assert name() == 'Ab 1!Q'
    capture_surface(process, folder / 'typed.png')
    typed('\r')
    wait_state(2)
    assert name() == 'Ab 1!Q' and u32(process, 0x425268) == 0 and u32(process, 0x49D284) == 1
    wait_state(1)
    result = {'typed_name': name(), 'enter_starts': True}
    checked(post(hwnd, 0x100, 0x20, 0))  # any key pauses; END GAME goes back to the title
    checked(post(hwnd, 0x101, 0x20, 0))
    time.sleep(1)
    mouse.click(320, 312)
    wait_state(0x40)
    time.sleep(0.3)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj/verify/name-keys')
    args = parser.parse_args()
    source, work = args.source.resolve(), args.work_dir.resolve()
    prepare(source, work)
    report = run('gdi', 1, False, source, work, exercise)
    (work / 'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps({'passed': True, 'evidence': str(work / 'result.json')}))
