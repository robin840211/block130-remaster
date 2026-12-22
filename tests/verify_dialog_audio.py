"""Focused dialog/audio probe; all input stays on an unshown Win32 desktop."""
import argparse
import configparser
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import struct
import time

from isolated_input import Mouse, allocate, flush, put
from verify_isolated import (K, ROOT, bind, capture_surface, checked, close_handle,
                             post, read, run, u32, wait)
from verify_sound_packs import buffers, prepare

BGM = {5, 15, 16, 17, 18}
ATTENUATION = {0: -500, 2: -1200, 3: -1200, 7: -200, 8: -500, 9: -500}
create_thread = bind(K, 'CreateRemoteThread', W.HANDLE, W.HANDLE, C.c_void_p,
                     C.c_size_t, C.c_void_p, C.c_void_p, W.DWORD, C.POINTER(W.DWORD))
free_memory = bind(K, 'VirtualFreeEx', W.BOOL, W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD)


class BufferVolumes:
    """Call the real x86 IDirectSoundBuffer::GetVolume, vtable slot six."""
    def __init__(self, process):
        self.process = process
        self.memory = checked(allocate(process, None, 4096, 0x3000, 0x40))

    def query(self, buffer):
        output, hresult, entry = self.memory, self.memory + 4, self.memory + 32
        # GetVolume(this, LONG*); preserve stdcall thread-entry stack cleanup.
        code = (b'\x68' + struct.pack('<I', output) + b'\x68' + struct.pack('<I', buffer) +
                b'\xb8' + struct.pack('<I', buffer) + b'\x8b\x00\xff\x50\x18\xa3' +
                struct.pack('<I', hresult) + b'\x31\xc0\xc2\x04\x00')
        put(self.process, output, struct.pack('<ii', 123456, -1))
        put(self.process, entry, code)
        checked(flush(self.process, entry, len(code)))
        thread = checked(create_thread(self.process, None, 0, entry, None, 0, None))
        try:
            assert wait(thread, 3000) == 0, 'GetVolume remote call timed out'
        finally:
            close_handle(thread)
        value, status = struct.unpack('<ii', read(self.process, output, 8))
        assert status == 0, ('GetVolume HRESULT', hex(status & 0xffffffff))
        assert -10000 <= value <= 0, ('GetVolume', value)
        return value

    def all(self):
        table = u32(self.process, 0x4bba70)
        assert table and u32(self.process, 0x4bba74) >= 20
        return {slot: self.query(buffer) for slot in range(20)
                if (buffer := u32(self.process, table + slot * 44))}

    def close(self):
        checked(free_memory(self.process, self.memory, 0, 0x8000))


def surface_image(process):
    from PIL import Image
    surface = u32(process, 0x4baf34)
    fields = struct.unpack('<9I', read(process, surface, 36))
    assert fields[2:5] == (8, 640, 480), fields
    pixels, pitch = u32(process, surface + 1092), u32(process, surface + 1100)
    assert 640 <= pitch <= 4096
    image = Image.frombytes('P', (640, 480), read(process, pixels, pitch * 480),
                            'raw', 'P', pitch)
    palette = read(process, u32(process, surface + 60) + 8, 1024)
    image.putpalette(b''.join(palette[i:i + 3] for i in range(0, 1024, 4)))
    return image.convert('RGB')


def exercise(process, hwnd, folder):
    from PIL import Image, ImageChops, ImageDraw
    result = {'audio_fixture': 'silent PCM, original formats and lengths',
              'volume_observation': 'real secondary-buffer GetVolume calls', 'animations': {}}
    mouse, volumes = Mouse(process, hwnd), BufferVolumes(process)

    def capture(name):
        capture_surface(process, folder / (name + '.png'))

    def state(expected, timeout=12):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if u32(process, 0x421308) == expected:
                return
            time.sleep(0.025)
        capture('failure')
        raise AssertionError(('state', expected, u32(process, 0x421308)))

    def key(value=0x1b):
        checked(post(hwnd, 0x100, value, 1))
        time.sleep(0.035)
        checked(post(hwnd, 0x101, value, 0xc0000001))

    def click(x, y, settle=0.15):
        mouse.click(x, y)
        time.sleep(settle)

    def fast_click(x, y):
        mouse.move(x, y)
        checked(post(hwnd, 0x201, 1, (y << 16) | x))
        time.sleep(0.045)
        checked(post(hwnd, 0x202, 0, (y << 16) | x))
        mouse.move(0, 0)

    def physics():
        return (read(process, 0x4251a0, 4) + read(process, 0x498444, 20) +
                read(process, 0x49d288, 4))

    def animation(name, trigger, box, baseline=None, opening=True, frozen=False):
        frames, metrics, physics_samples = [], [], []
        start = time.monotonic()
        if not opening:
            frame = surface_image(process)
            frames.append((0.0, frame))
            if baseline is not None:
                bounds = ImageChops.difference(frame.crop(box), baseline.crop(box)).getbbox()
                metrics.append({'t': 0.0, 'bounds': bounds,
                                'width': bounds[2] - bounds[0] if bounds else 0,
                                'height': bounds[3] - bounds[1] if bounds else 0})
        trigger()
        while time.monotonic() - start < 0.95:
            elapsed = time.monotonic() - start
            frame = surface_image(process)
            frames.append((elapsed, frame))
            if baseline is not None:
                bounds = ImageChops.difference(frame.crop(box), baseline.crop(box)).getbbox()
                metrics.append({'t': round(elapsed, 3), 'bounds': bounds,
                                'width': bounds[2] - bounds[0] if bounds else 0,
                                'height': bounds[3] - bounds[1] if bounds else 0})
            if frozen and (opening or elapsed < 0.15):
                physics_samples.append(physics())
            time.sleep(0.025)
        selected = frames[::max(1, len(frames) // 12)]
        sheet = Image.new('RGB', (320 * 4, 260 * ((len(selected) + 3) // 4)), '#222222')
        draw = ImageDraw.Draw(sheet)
        for i, (elapsed, frame) in enumerate(selected):
            x, y = i % 4 * 320, i // 4 * 260
            sheet.paste(frame.resize((320, 240)), (x, y))
            draw.text((x + 4, y + 242), '%.3fs' % elapsed, fill='white')
        sheet.save(folder / (name + '-sequence.png'))
        frames[-1][1].save(folder / (name + '-end.png'))
        assert len(frames) >= 4, ('Too few animation samples', name)
        if frozen:
            assert len(set(physics_samples)) == 1, (name, 'Physics advanced during panel animation')
        if baseline is not None:
            width, height = box[2] - box[0], box[3] - box[1]
            visible = [m for m in metrics if m['width'] > 0]
            assert len({m['width'] for m in visible}) >= 3, (name, metrics)
            assert len({m['height'] for m in visible}) >= 3, (name, metrics)
            thin = [m for m in visible if m['height'] <= 20 and m['width'] >= width * 0.45]
            tall = [m for m in visible if m['height'] >= height * 0.65]
            assert thin and tall, (name, 'Missing horizontal/vertical phases', metrics)
            assert (thin[0]['t'] < tall[-1]['t']) if opening else (tall[0]['t'] < thin[-1]['t']), (name, metrics)
            if opening:
                assert metrics[-1]['width'] >= width - 2 and metrics[-1]['height'] >= height - 2
            else:
                assert metrics[-1]['width'] == 0, (name, 'Panel remained visible', metrics[-1])
        result['animations'][name] = {'samples': len(frames), 'bounds': metrics,
                                      'physics_frozen': frozen}

    def master():
        return struct.unpack('<d', read(process, 0x4290b8, 8))[0]

    def mute(category, enabled, expected):
        click(320, 200 if category == 'BGM' else 232)
        actual = volumes.all()
        for slot, value in expected.items():
            selected = (slot in BGM) == (category == 'BGM')
            assert actual[slot] == (-10000 if selected and not enabled else value), (
                category, enabled, slot, value, actual[slot])
        return actual

    buffers(process, 'original', 18)
    initial = volumes.all()
    assert all(value == ATTENUATION.get(slot, 0) for slot, value in initial.items()), initial
    result['initial_attenuation'] = initial
    click(320, 336, 0.9)
    assert u32(process, 0x4b8d38) == 2
    capture('options-compact')
    click(320, 152, 0.9)
    assert u32(process, 0x4b8d70) == 2
    click(248, 168)
    assert master() == 0, master()
    click(380, 168)
    assert master() == 128, master()
    result['master_min_max'] = [0, 128]
    bgm_off = mute('BGM', False, initial)
    assert mute('BGM', True, initial) == initial
    both_off = mute('SE', False, initial)
    assert mute('SE', True, initial) == initial
    mute('BGM', False, initial)
    capture('volume-bgm-off')
    click(320, 312, 0.9)
    assert u32(process, 0x4b8d70) == 1
    click(320, 248)
    buffers(process, 'arcade', 20)
    arcade = volumes.all()
    assert all(value == (-10000 if slot in BGM else ATTENUATION.get(slot, 0))
               for slot, value in arcade.items()), arcade
    click(320, 152, 0.9)
    arcade_on = {slot: ATTENUATION.get(slot, 0) for slot in arcade}
    assert mute('BGM', True, arcade_on) == arcade_on
    click(320, 312, 0.9)
    click(320, 248)
    buffers(process, 'custom', 2)
    click(320, 248)
    buffers(process, 'original', 18)
    assert volumes.all() == initial, 'Pack switch damaged per-slot attenuation'
    click(320, 296, 0.9)
    assert u32(process, 0x4b8d38) == 1
    result['category_controls_and_pack_reload'] = {'bgm_off': bgm_off, 'se_off': both_off}

    click(320, 304)
    state(0x200)
    mouse.move(0, 0)
    time.sleep(0.1)
    editor_base = surface_image(process)
    notice_box = (112, 152, 528, 328)
    animation('error-open', lambda: fast_click(568, 352), notice_box, editor_base)
    animation('error-close', lambda: fast_click(320, 288), notice_box, editor_base, False)
    state(0x200)
    click(532, 48)
    click(32, 24)
    click(100, 448)
    for character in 'dialogprobe':
        checked(post(hwnd, 0x102, ord(character), 0))
    mouse.move(0, 0)
    time.sleep(0.1)
    saved_base = surface_image(process)
    animation('saved-open', lambda: fast_click(568, 320), notice_box, saved_base)
    assert (folder / 'custom/dialogprobe.txt').is_file()
    animation('saved-close', lambda: fast_click(320, 288), notice_box, saved_base, False)
    browser_box = (32, 56, 480, 424)
    animation('browser-open', lambda: fast_click(568, 288), browser_box, saved_base)
    animation('browser-close', lambda: fast_click(344, 392), browser_box, saved_base, False)

    key(0x74)
    state(2)
    capture('trial-ready')
    state(1)
    mouse.move(200, 440)
    time.sleep(0.15)
    paddle = u32(process, 0x49d288)
    pause_box = (136, 152, 504, 392)
    animation('trial-pause-open', lambda: key(), pause_box, frozen=True)
    before = volumes.all()
    click(320, 232, 0.9)  # ADJUST VOLUME opens the volume window
    assert u32(process, 0x4b8d70) == 2
    mute('BGM', False, before)
    trial_muted = volumes.all()
    click(380, 168)
    assert master() == 128
    click(320, 312, 0.9)  # CLOSE
    assert u32(process, 0x4b8d70) == 1
    animation('trial-pause-close', lambda: fast_click(320, 352), pause_box, opening=False, frozen=True)
    assert u32(process, 0x49d288) == paddle, 'Trial CANCEL moved paddle'
    key()
    time.sleep(0.9)
    assert volumes.all() == trial_muted, 'Trial pause lost BGM switch'
    click(320, 272, 0.9)
    state(2)
    state(1)
    key()
    time.sleep(0.9)
    click(320, 312, 0.9)
    state(0x200)
    key()
    time.sleep(0.9)
    click(320, 232, 0.9)  # YES on the leave prompt
    state(0x40)
    time.sleep(0.3)
    result['trial_retry_back_and_cursor'] = True

    # The normal menu uses mode 1; native FREE uses every other value.
    result['normal_launch'] = mouse.start_game(lambda name: capture('normal-' + name))
    put(process, 0x49d284, struct.pack('<I', 1))
    key()
    time.sleep(0.9)
    assert u32(process, 0x4b8da8) == 2
    assert all(value == -10000 for slot, value in volumes.all().items() if slot in BGM)
    normal_before = volumes.all()
    click(320, 232, 0.9)  # ADJUST VOLUME
    assert u32(process, 0x4b8d70) == 2
    mute('BGM', True, {slot: ATTENUATION.get(slot, 0) for slot in normal_before})
    capture('normal-pause-audio')
    click(320, 312, 0.9)  # CLOSE
    assert u32(process, 0x4b8d70) == 1
    click(320, 360, 0.9)
    assert u32(process, 0x4b8da8) == 1
    put(process, 0x49d284, struct.pack('<I', 2))
    key()
    time.sleep(0.9)
    assert u32(process, 0x4b8e50) == 2, 'Native FREE pause did not open'
    capture('free-pause-preview-audio')
    free_before = volumes.all()
    click(256, 392, 0.9)  # ADJUST VOLUME
    assert u32(process, 0x4b8d70) == 2
    capture('free-pause-volume')
    click(320, 232)
    free_off = volumes.all()
    for slot in free_before:
        assert free_off[slot] == (free_before[slot] if slot in BGM else -10000)
    click(320, 232)
    assert volumes.all() == free_before
    click(248, 168)
    assert master() == 0
    click(376, 168)
    assert master() == 128
    click(256, 424)  # stage rows stay inactive behind the volume window
    assert u32(process, 0x4b8e50) == 2 and u32(process, 0x4b8d70) == 2
    key()
    time.sleep(0.9)
    assert u32(process, 0x4b8d70) == 1 and u32(process, 0x4b8e50) == 2, 'ESC should close only the volume window'
    click(256, 424, 0.9)
    assert u32(process, 0x4b8e50) == 1 and u32(process, 0x421308) == 1
    put(process, 0x49d284, struct.pack('<I', 1))
    key()
    time.sleep(0.9)
    click(320, 312, 0.9)
    state(0x40)
    time.sleep(0.3)
    result['normal_and_free_shared_controls'] = True

    # Leave one category muted so a second process can verify persisted state.
    click(320, 336, 0.9)
    click(320, 152, 0.9)
    before = volumes.all()
    mute('SE', False, before)
    click(320, 312, 0.9)
    click(320, 296, 0.9)
    settings = configparser.ConfigParser()
    settings.read(folder / 'block130-modern.ini', encoding='utf-8-sig')
    assert settings.getint('Audio', 'BGM') == 1 and settings.getint('Audio', 'SE') == 0
    result['saved_bgm_on_se_off'] = True
    volumes.close()
    return result


def exit_dialog(process, hwnd, folder):
    mouse=Mouse(process,hwnd)
    def key(repeats=0):
        checked(post(hwnd,0x100,0x1b,1))
        for _ in range(repeats):
            time.sleep(0.06)
            checked(post(hwnd,0x100,0x1b,0x40000001))
        checked(post(hwnd,0x101,0x1b,0xc0000001))
    mouse.move(0,0)
    time.sleep(0.2)
    box=(208,216,432,328)
    base_image=surface_image(process)
    base=base_image.crop(box).tobytes()
    result={}
    for action in ('escape','right','cancel'):
        key(3)
        time.sleep(0.8)
        assert u32(process,0x421308)==0x40
        assert surface_image(process).crop(box).tobytes()!=base, 'Missing exit confirmation'
        for y in (336,368):
            mouse.move(180,y)
            time.sleep(0.08)
            label=(230,y-8,410,y+8)
            assert surface_image(process).crop(label).tobytes()==base_image.crop(label).tobytes(), 'Background menu highlighted through confirmation'
        mouse.move(0,0)
        capture_surface(process,folder/('exit-'+action+'-open.png'))
        if action=='escape': key(3)
        elif action=='right': mouse.click(320,288,right=True)
        else: mouse.click(320,296)
        mouse.move(0,0)
        time.sleep(0.8)
        assert surface_image(process).crop(box).tobytes()==base, 'Exit cancel did not restore title'
        result[action]=True
    return result


def persisted(process, hwnd, folder):
    query = BufferVolumes(process)
    actual = query.all()
    assert actual and all(value == (ATTENUATION.get(slot, 0) if slot in BGM else -10000)
                          for slot, value in actual.items()), actual
    query.close()
    capture_surface(process, folder / 'persisted-title.png')
    return {'persisted_bgm_on_se_off': True, 'buffer_volumes': actual}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'dialog-audio')
    args = parser.parse_args()
    source, folder = args.source.resolve(), args.work_dir.resolve()
    prepare(source, folder / 'dialogs')
    first = run('gdi', 0, False, source, folder / 'dialogs', exercise)
    prepare(source, folder / 'restart', folder / 'dialogs/block130-modern.ini')
    second = run('gdi', 0, False, source, folder / 'restart', persisted)
    for report in (first, second):
        assert report['esc_exit'] and report['test_thread_desktop_restored'] and report['test_desktop_closed']
        assert report['before']['screen'] == report['after']['screen']
    result = {'dialogs': first, 'restart': second,
              'probe_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
    (folder / 'result.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(json.dumps({'passed': True, 'evidence': str(folder / 'result.json')}))
