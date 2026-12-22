"""Run only the verified windowed patch on an unshown Win32 desktop."""
import re
import argparse
import ctypes as C
from ctypes import wintypes as W
import hashlib
import json
from pathlib import Path
import shutil
import struct
import time
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from build_patch import ROOT, RENDERER_SHA256, patch_executable

K = C.WinDLL('kernel32', use_last_error=True)
U = C.WinDLL('user32', use_last_error=True)


class STARTUPINFO(C.Structure):
    _fields_ = [('cb', W.DWORD), ('reserved', W.LPWSTR), ('desktop', W.LPWSTR),
                ('title', W.LPWSTR), ('x', W.DWORD), ('y', W.DWORD),
                ('cx', W.DWORD), ('cy', W.DWORD), ('charsx', W.DWORD),
                ('charsy', W.DWORD), ('fill', W.DWORD), ('flags', W.DWORD),
                ('show', W.WORD), ('reserved2size', W.WORD), ('reserved2', C.c_void_p),
                ('stdin', W.HANDLE), ('stdout', W.HANDLE), ('stderr', W.HANDLE)]


class PROCESSINFO(C.Structure):
    _fields_ = [('process', W.HANDLE), ('thread', W.HANDLE), ('pid', W.DWORD), ('tid', W.DWORD)]


def bind(dll, name, result, *args):
    func = getattr(dll, name)
    func.restype, func.argtypes = result, list(args)
    return func


create_desktop = bind(U, 'CreateDesktopW', W.HANDLE, W.LPCWSTR, W.LPCWSTR, C.c_void_p, W.DWORD, W.DWORD, C.c_void_p)
close_desktop = bind(U, 'CloseDesktop', W.BOOL, W.HANDLE)
create_process = bind(K, 'CreateProcessW', W.BOOL, W.LPCWSTR, W.LPWSTR, C.c_void_p, C.c_void_p, W.BOOL, W.DWORD, C.c_void_p, W.LPCWSTR, C.POINTER(STARTUPINFO), C.POINTER(PROCESSINFO))
read_memory = bind(K, 'ReadProcessMemory', W.BOOL, W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t))
wait = bind(K, 'WaitForSingleObject', W.DWORD, W.HANDLE, W.DWORD)
close_handle = bind(K, 'CloseHandle', W.BOOL, W.HANDLE)
terminate = bind(K, 'TerminateProcess', W.BOOL, W.HANDLE, W.UINT)
get_exit = bind(K, 'GetExitCodeProcess', W.BOOL, W.HANDLE, C.POINTER(W.DWORD))
post = bind(U, 'PostMessageW', W.BOOL, W.HWND, W.UINT, W.WPARAM, W.LPARAM)
foreground = bind(U, 'GetForegroundWindow', W.HWND)
get_rect = bind(U, 'GetClientRect', W.BOOL, W.HWND, C.POINTER(W.RECT))
thread_desktop = bind(U, 'GetThreadDesktop', W.HANDLE, W.DWORD)
set_thread_desktop = bind(U, 'SetThreadDesktop', W.BOOL, W.HANDLE)


def checked(result):
    if not result:
        raise C.WinError(C.get_last_error())
    return result


def read(process, address, size):
    buf = C.create_string_buffer(size)
    actual = C.c_size_t()
    checked(read_memory(process, address, buf, size, C.byref(actual)))
    if actual.value != size:
        raise RuntimeError('Short process read')
    return buf.raw


def u32(process, address):
    return struct.unpack('<I', read(process, address, 4))[0]


def capture_surface(process, output, pointer=0x4BAF34):
    from PIL import Image
    surface = u32(process, pointer)
    fields = struct.unpack('<9I', read(process, surface, 36))
    bpp, width, height = fields[2:5]
    if bpp != 8 or width != 640 or height not in (272, 480):
        raise RuntimeError('Unexpected primary surface: %s' % (fields,))
    palette = u32(process, u32(process, 0x4BAF34) + 60)
    pixels = u32(process, surface + 1092)
    pitch = u32(process, surface + 1100)
    if not 640 <= pitch <= 4096:
        raise RuntimeError('Unexpected pitch')
    image = Image.frombytes('P', (width, height), read(process, pixels, pitch * height), 'raw', 'P', pitch)
    colors = read(process, palette + 8, 1024)
    image.putpalette(b''.join(colors[i:i + 3] for i in range(0, 1024, 4)))
    image.convert('RGB').save(output)
    return {'width': width, 'height': height, 'colors_used': len(image.getcolors() or []),
            'transparent_index_count': image.histogram()[71],
            'palette_key_rgb': list(colors[284:287]),
            'palette_color_count': len(set(colors[i:i + 3] for i in range(0, 1024, 4)))}


def run(renderer, seconds, play=False, source=None, work_dir=None, scenario=None):
    source = (source or ROOT / 'bin').resolve()
    expected = patch_executable((ROOT / 'original' / 'block130.exe').read_bytes())
    if (source / 'block130.exe').read_bytes() != expected:
        raise RuntimeError('Patched executable mismatch')
    if hashlib.sha256((source / 'B130R.dll').read_bytes()).hexdigest() != RENDERER_SHA256:
        raise RuntimeError('Renderer mismatch')
    hashes = {name: hashlib.sha256((source / name).read_bytes()).hexdigest()
              for name in ('block130.exe', 'B130D.dll', 'B130R.dll', 'ddraw.ini')}
    builds = (ROOT / 'obj/native/B130D.dll', ROOT / 'obj/B130D.dll')
    if not any(dll.is_file() and hashlib.sha256(dll.read_bytes()).hexdigest() == hashes['B130D.dll']
               for dll in builds):
        raise RuntimeError('Compatibility DLL differs from local builds')
    folder = (work_dir or ROOT / 'obj' / 'verify' / (renderer + '-v3')).resolve()
    if folder == source or folder == (ROOT / 'original').resolve():
        raise ValueError('Select a separate test working directory')
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('block130.exe', 'B130D.dll', 'B130R.dll'):
        destination = folder / name
        if not destination.exists():
            shutil.copyfile(source / name, destination)
        elif destination.read_bytes() != (source / name).read_bytes():
            raise RuntimeError('Existing test binary differs')
    config = (source / 'ddraw.ini').read_text(encoding='utf-8')
    config = re.sub(r'(?m)^renderer=.*$', 'renderer=' + renderer, config)
    config = config.replace('devmode=false', 'devmode=true')
    (folder / 'ddraw.ini').write_text(config, encoding='utf-8')
    name = 'Block130Test_%d' % time.time_ns()
    desktop = checked(create_desktop(name, None, None, 0, 0x01FF, None))
    before = {'screen': [U.GetSystemMetrics(i) for i in (0, 1, 76, 77, 78, 79)],
              'foreground': foreground()}
    info = PROCESSINFO()
    original_desktop = thread_desktop(K.GetCurrentThreadId())
    hwnd = 0
    report = {'renderer_requested': renderer, 'desktop': name, 'audio_assets': (folder / 'wave').is_dir(),
              'before': before, 'samples': [], 'source': str(source), 'hashes': hashes,
              'test_config_sha256': hashlib.sha256(config.encode('utf-8')).hexdigest(),
              'probe_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              'input_probe_sha256': hashlib.sha256(Path(__file__).with_name('isolated_input.py').read_bytes()).hexdigest()}
    try:
        startup = STARTUPINFO()
        startup.cb = C.sizeof(startup)
        startup.desktop = name
        checked(create_process(str(folder / 'block130.exe'), None, None, None, False,
                               0, None, str(folder), C.byref(startup), C.byref(info)))
        report['pid'] = info.pid
        print('Created test process %d on %s' % (info.pid, name), flush=True)
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            if wait(info.process, 0) == 0:
                code = W.DWORD()
                checked(get_exit(info.process, C.byref(code)))
                report['exit_code'] = hex(code.value)
                raise RuntimeError('Game exited during startup: ' + report['exit_code'])
            hwnd = u32(info.process, 0x49D29C)
            if u32(info.process, 0x4BAF34) and u32(info.process, 0x41CE50) > 5:
                break
            time.sleep(0.1)
        else:
            raise RuntimeError('Frame loop did not start')
        time.sleep(2)
        hwnd = u32(info.process, 0x49D29C)
        report['hwnd'] = hex(hwnd)
        checked(set_thread_desktop(desktop))
        rect = W.RECT()
        checked(get_rect(hwnd, C.byref(rect)))
        report['client_size'] = [rect.right, rect.bottom]
        report['surface'] = capture_surface(info.process, folder / 'title.png')
        report['atlas'] = capture_surface(info.process, folder / 'atlas.png', 0x4BAF3C)
        if scenario:
            report['scenario'] = scenario(info.process, hwnd, folder)
        if play:
            from isolated_input import Mouse
            mouse = Mouse(info.process, hwnd)
            report['play'] = mouse.start_game(
                lambda name: capture_surface(info.process, folder / (name + '.png')))
        last_index = u32(info.process, 0x41CE50)
        start = last_time = time.monotonic()
        while time.monotonic() - start < seconds:
            if play:
                while time.monotonic() - last_time < 1:
                    if u32(info.process, 0x498444):
                        ball_x = struct.unpack('<d', read(info.process, 0x498448, 8))[0]
                        mouse.move(max(48, min(460, int(ball_x))), 440)
                    elif u32(info.process, 0x4B8FC8) > 0:
                        mouse.click(250, 440, right=True)
                    time.sleep(0.02)
            else:
                time.sleep(1)
            now = time.monotonic()
            current = u32(info.process, 0x41CE50)
            fps = (current - last_index) % 2000 / (now - last_time)
            report['samples'].append({'elapsed': now - start, 'game_loop_fps': fps,
                                      'reported_fps': struct.unpack('<d', read(info.process, 0x421310, 8))[0],
                                      'state': u32(info.process, 0x421308)})
            if play:
                report['samples'][-1]['balls'] = u32(info.process, 0x498444)
                report['samples'][-1]['blocks_left'] = u32(info.process, 0x41D478)
            last_index, last_time = current, now
        report['surface_end'] = capture_surface(info.process, folder / 'title-end.png')
        if play:
            checked(post(hwnd, 0x100, 0x20, 0))
            checked(post(hwnd, 0x101, 0x20, 0))
            time.sleep(1)
            mouse.click(320, 312)
            deadline = time.monotonic() + 3
            while u32(info.process, 0x421308) != 0x40 and time.monotonic() < deadline:
                time.sleep(0.05)
            assert u32(info.process, 0x421308) == 0x40, 'END GAME did not return to title'
            time.sleep(0.3)
        checked(post(hwnd, 0x100, 0x1B, 0))
        checked(post(hwnd, 0x101, 0x1B, 0))
        time.sleep(0.8)
        assert wait(info.process, 0) == 258, 'Title ESC skipped exit confirmation'
        from isolated_input import Mouse
        exit_mouse = Mouse(info.process, hwnd)
        exit_mouse.move(320, 232)
        checked(post(hwnd, 0x201, 1, (232 << 16) | 320))
        report['exit_confirmation'] = True
        report['esc_exit'] = wait(info.process, 5000) == 0
        if not report['esc_exit']:
            raise RuntimeError('ESC did not exit within five seconds')
    finally:
        if info.process:
            if wait(info.process, 0) != 0:
                terminate(info.process, 1)
                wait(info.process, 3000)
            close_handle(info.thread)
            close_handle(info.process)
        restored = bool(set_thread_desktop(original_desktop))
        report['test_thread_desktop_restored'] = restored
        report['test_desktop_closed'] = bool(close_desktop(desktop))
        report['after'] = {'screen': [U.GetSystemMetrics(i) for i in (0, 1, 76, 77, 78, 79)],
                           'foreground': foreground()}
        (folder / 'result.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
        if not restored:
            raise RuntimeError('Could not restore the probe thread desktop')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--renderer', choices=['auto', 'gdi', 'direct3d9'], default='gdi')
    parser.add_argument('--seconds', type=int, default=8)
    parser.add_argument('--play', action='store_true')
    parser.add_argument('--source', type=Path)
    parser.add_argument('--work-dir', type=Path)
    args = parser.parse_args()
    print(json.dumps(run(args.renderer, args.seconds, args.play, args.source, args.work_dir), indent=2))
