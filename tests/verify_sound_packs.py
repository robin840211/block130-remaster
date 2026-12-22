"""Exercise OPTIONS on an unshown desktop with silent copies of the WAV files."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import time
import wave

from isolated_input import Mouse
from verify_isolated import ROOT, capture_surface, checked, post, read, run, u32


def prepare(source, folder, settings=None):
    folder.mkdir(parents=True, exist_ok=False)
    for pack in ('original', 'arcade'):
        output = folder / 'wave' / pack
        output.mkdir(parents=True)
        for source_wave in (source / 'wave' / pack).glob('*.wav'):
            with wave.open(str(source_wave), 'rb') as audio:
                params = audio.getparams()
            with wave.open(str(output / source_wave.name), 'wb') as audio:
                audio.setparams(params)
                sample = b'\x80' if params.sampwidth == 1 else b'\0' * params.sampwidth
                audio.writeframes(sample * params.nchannels * params.nframes)
    custom = folder / 'wave' / 'custom'
    custom.mkdir()
    for name in ('title.wav', 'ball.wav'):
        if (folder / 'wave' / 'arcade' / name).exists():
            shutil.copyfile(folder / 'wave' / 'arcade' / name, custom / name)
    if settings:
        shutil.copyfile(settings, folder / 'block130-modern.ini')


def buffers(process, pack, count):
    table = u32(process, 0x4BBA70)
    assert table and u32(process, 0x4BBA74) >= 20, 'Sound library was not initialized'
    loaded = {}
    for slot in range(20):
        buffer = u32(process, table + slot * 44)
        if not buffer:
            continue
        pointer = u32(process, table + slot * 44 + 4)
        assert pointer, 'Loaded sound has no filename'
        path_bytes = bytearray()
        for i in range(260):
            value = read(process, pointer + i, 1)
            if value == b'\0':
                break
            path_bytes.extend(value)
        path = path_bytes.decode('mbcs')
        assert ('/wave/%s/' % pack) in path.replace('\\', '/').lower(), path
        loaded[str(slot)] = path
    assert len(loaded) == count, (pack, count, loaded)
    return loaded


def open_options(process, mouse):
    mouse.click(320, 336)
    time.sleep(1.5)
    assert u32(process, 0x4B8D38) == 2, 'OPTIONS did not open'


def exercise(process, hwnd, folder):
    result = {'audio': 'silent PCM fixtures with original WAV formats and lengths'}
    result['initial_original'] = buffers(process, 'original', 18)
    mouse = Mouse(process, hwnd)
    open_options(process, mouse)
    capture_surface(process, folder / 'options-original.png')
    mouse.move(320, 248)
    checked(post(hwnd, 0x201, 1, (248 << 16) | 320))
    time.sleep(0.4)
    result['arcade'] = buffers(process, 'arcade', 20)
    time.sleep(0.6)
    assert buffers(process, 'arcade', 20) == result['arcade']
    checked(post(hwnd, 0x202, 0, (248 << 16) | 320))
    time.sleep(0.1)
    result['held_click_single_switch'] = True
    capture_surface(process, folder / 'options-arcade.png')
    mouse.click(320, 248)
    time.sleep(0.2)
    result['custom'] = buffers(process, 'custom', 2)
    capture_surface(process, folder / 'options-custom.png')
    mouse.click(320, 248)
    time.sleep(0.2)
    result['switched_back'] = buffers(process, 'original', 18)
    mouse.click(320, 248)
    time.sleep(0.2)
    buffers(process, 'arcade', 20)
    settings = (folder / 'block130-modern.ini').read_text(encoding='utf-8-sig')
    assert 'SoundPack=arcade' in settings
    result['saved_arcade'] = True

    mouse.click(320, 152)
    time.sleep(1.5)
    assert u32(process, 0x4B8D70) == 2, 'Original volume dialog did not open'
    capture_surface(process, folder / 'options-volume.png')
    # This point overlaps the parent pack row while the child owns input.
    mouse.click(320, 248)
    buffers(process, 'arcade', 20)
    mouse.click(400, 312)
    time.sleep(1.5)
    assert u32(process, 0x4B8D70) == 1, 'Volume dialog did not close'
    result['volume_and_modal_input'] = True
    mouse.click(320, 296)
    time.sleep(1.5)
    assert u32(process, 0x4B8D38) == 1, 'OPTIONS did not close'
    result['close'] = True
    return result


def persisted(process, hwnd, folder):
    result = {'loaded_arcade_after_restart': buffers(process, 'arcade', 20)}
    mouse = Mouse(process, hwnd)
    open_options(process, mouse)
    capture_surface(process, folder / 'options-persisted.png')
    mouse.click(320, 296)
    time.sleep(1.5)
    assert u32(process, 0x4B8D38) == 1
    return result


def missing(process, hwnd, folder):
    buffers(process, 'original', 0)
    mouse = Mouse(process, hwnd)
    open_options(process, mouse)
    mouse.click(320, 248)
    time.sleep(0.2)
    buffers(process, 'arcade', 0)
    mouse.click(320, 248)
    time.sleep(0.2)
    buffers(process, 'custom', 0)
    capture_surface(process, folder / 'options-without-audio.png')
    mouse.click(320, 296)
    time.sleep(1.5)
    assert u32(process, 0x4B8D38) == 1
    return {'all_packs_absent': True, 'options_remains_usable': True}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj/verify/sound-packs')
    args = parser.parse_args()
    source, work = args.source.resolve(), args.work_dir.resolve()
    prepare(source, work / 'switch')
    first = run('gdi', 2, False, source, work / 'switch', exercise)
    prepare(source, work / 'restart', work / 'switch/block130-modern.ini')
    second = run('gdi', 1, False, source, work / 'restart', persisted)
    third = run('gdi', 1, False, source, work / 'missing', missing)
    assert all(result['esc_exit'] and result['test_desktop_closed'] and
               result['before']['screen'] == result['after']['screen']
               for result in (first, second, third))
    report = {'switch': first, 'restart': second, 'missing': third,
              'probe_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
    (work / 'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    print(json.dumps({'passed': True, 'evidence': str(work / 'result.json')}))
