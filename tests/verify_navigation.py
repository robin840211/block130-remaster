"""Check title, original menus, and unified back actions on an unshown desktop."""
import argparse
import json
from pathlib import Path
import struct
import time

from isolated_input import Mouse, put
from verify_isolated import ROOT, capture_surface, checked, post, run, u32
from verify_sound_packs import buffers, prepare


def exercise(process, hwnd, folder):
    mouse = Mouse(process, hwnd)
    result = {'arcade_selected_from_settings': bool(buffers(process, 'arcade', 20))}

    def wait_value(address, expected, timeout=12):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if u32(process, address) == expected:
                return
            time.sleep(0.03)
        capture_surface(process, folder / 'failure.png')
        raise AssertionError((hex(address), expected, u32(process, address)))

    def key(value=0x1b, repeat=2):
        checked(post(hwnd, 0x100, value, 1))
        time.sleep(0.1)
        for _ in range(repeat):
            checked(post(hwnd, 0x100, value, 0x40000001))
            time.sleep(0.05)
        checked(post(hwnd, 0x101, value, 0xc0000001))
        time.sleep(0.1)

    def click(x, y, right=False):
        mouse.click(x, y, right)
        time.sleep(0.15)

    def opened(address):
        wait_value(address, 2)
        time.sleep(0.8)

    capture_surface(process, folder / 'title-five-items.png')
    from PIL import Image
    box = (208, 232, 432, 328)  # below the animated logo

    def panel():
        mouse.move(0, 0)
        time.sleep(0.1)
        capture_surface(process, folder / 'title-panel.png')
        return Image.open(folder / 'title-panel.png').convert('RGB').crop(box).tobytes()

    plain = panel()
    click(320, 368)  # EXIT GAME item
    time.sleep(0.9)
    assert panel() != plain, 'EXIT GAME item did not ask for confirmation'
    click(320, 288)  # CANCEL
    time.sleep(0.9)
    assert panel() == plain, 'CANCEL did not return to the title'
    key(repeat=0)  # a click-opened panel must not leave ESC swallowed
    time.sleep(0.9)
    assert panel() != plain, 'ESC was ignored after the EXIT GAME panel'
    click(320, 296, True)
    time.sleep(0.9)
    assert panel() == plain
    result['exit_game_item'] = True
    click(320, 336)
    opened(0x4b8d38)
    click(120, 176)  # SOUND
    capture_surface(process, folder / 'options-arcade.png')
    click(408, 240)
    buffers(process, 'custom', 2)
    click(408, 240)
    buffers(process, 'original', 18)
    click(408, 240)
    buffers(process, 'arcade', 20)
    assert 'SoundPack=arcade' in (folder / 'block130-modern.ini').read_text(encoding='utf-8-sig')
    for tab, row, address, right in ((208, 176, 0x4b8de0, True), (208, 176, 0x4b8de0, False)):
        click(120, tab)
        click(408, row)
        opened(address)
        if right:
            click(408, row, True)
        else:
            key()
        wait_value(address, 1)
        assert u32(process, 0x4b8d38) == 2
    click(320, 344, True)
    wait_value(0x4b8d38, 1)
    result['options_children_and_right_back'] = True

    click(320, 272)
    wait_value(0x421308, 0x100)
    time.sleep(0.5)
    click(320, 200, True)
    wait_value(0x421308, 0x40)
    click(320, 272)
    wait_value(0x421308, 0x100)
    time.sleep(0.5)
    key()
    wait_value(0x421308, 0x40)
    result['ranking_esc_and_right_back'] = True

    click(320, 240)
    opened(0x4b8e88)
    click(280, 216)
    wait_value(0x421308, 0x80)
    time.sleep(0.3)
    click(320, 200, True)
    wait_value(0x421308, 0x40)
    time.sleep(0.5)
    assert u32(process, 0x4b8e88) == 1, 'Right click in name entry reopened the mode dialog'
    click(320, 240)
    opened(0x4b8e88)
    click(280, 216)
    wait_value(0x421308, 0x80)
    time.sleep(0.3)
    key()
    wait_value(0x421308, 0x40)
    time.sleep(0.5)
    assert u32(process, 0x4b8e88) == 1, 'ESC in name entry reopened the mode dialog'
    click(320, 240)
    opened(0x4b8e88)
    click(280, 216)
    wait_value(0x421308, 0x80)
    time.sleep(0.5)
    click(320, 424)  # MAIN MENU item
    wait_value(0x421308, 0x40)
    assert u32(process, 0x4b8e88) == 1
    result['name_entry_main_menu'] = True
    click(320, 240)
    opened(0x4b8e88)
    put(process, 0x41ce54, struct.pack('<i', 0))
    click(280, 248)
    opened(0x4b8ec0)
    click(320, 250, True)
    wait_value(0x4b8ec0, 1)
    assert u32(process, 0x4b8e88) == 2
    key()
    wait_value(0x4b8e88, 1)
    result['name_back_to_mode_and_nested_message'] = True

    result['normal_game'] = mouse.start_game(
        lambda name: capture_surface(process, folder / (name + '.png')))
    key()
    opened(0x4b8da8)
    frozen = u32(process, 0x4251a0)
    time.sleep(0.25)
    assert u32(process, 0x4251a0) == frozen
    balls = u32(process, 0x498444)
    click(300, 220, True)
    wait_value(0x4b8da8, 1)
    assert u32(process, 0x498444) <= balls
    key(0x20, 0)
    opened(0x4b8da8)
    key()
    wait_value(0x4b8da8, 1)
    key()
    opened(0x4b8da8)
    click(320, 312)  # END GAME item.
    wait_value(0x421308, 0x40)
    result['gameplay_esc_pause_cancel_and_right_no_launch'] = True
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'bin')
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'obj' / 'verify' / 'navigation')
    args = parser.parse_args()
    source, folder = args.source.resolve(), args.work_dir.resolve()
    prepare(source, folder)
    (folder / 'block130-modern.ini').write_text('[Audio]\nSoundPack=arcade\n', encoding='utf-8')
    report = run('gdi', 1, False, source, folder, exercise)
    assert report['esc_exit'] and report['test_desktop_closed']
    assert report['before']['screen'] == report['after']['screen']
    print(json.dumps({'passed': True, 'scenario': report['scenario']}))
