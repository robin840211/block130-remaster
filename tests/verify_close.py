"""Close button and Alt+F4 must save records like the in-game exit; stays on an unshown desktop."""
import argparse
import json
from pathlib import Path
import time

from isolated_input import Mouse
from verify_isolated import ROOT, checked, post, run, wait
from verify_sound_packs import prepare

SC_CLOSE = 0xF060


class Finished(Exception):
    pass


def attempt(source, folder, how, playing):
    result = {}

    def scenario(process, hwnd, work):
        records = work / 'block130.dat'
        before = records.stat().st_mtime_ns if records.exists() else None
        if playing:
            Mouse(process, hwnd).start_game(lambda name: None)
        time.sleep(0.5)
        if how == 'close button':
            checked(post(hwnd, 0x112, SC_CLOSE, 0))
        else:
            checked(post(hwnd, 0x104, 0x73, (1 << 29) | 1))
        result['exited'] = wait(process, 6000) == 0
        time.sleep(0.3)
        after = records.stat().st_mtime_ns if records.exists() else None
        result['saved'] = after is not None and after != before
        raise Finished()

    prepare(source, folder)
    try:
        run('gdi', 0, False, source, folder, scenario)
    except Finished:
        pass
    assert result.get('exited') and result.get('saved'), (how, playing, result)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'close')
    args = parser.parse_args()
    report = {}
    for how in ('close button', 'alt+f4'):
        for playing in (False, True):
            key = '%s %s' % (how, 'during play' if playing else 'on title')
            report[key] = attempt(args.source.resolve(), args.work_dir.resolve() / key.replace(' ', '-'),
                                  how, playing)
    print(json.dumps({'passed': True, 'cases': report}, indent=2))
