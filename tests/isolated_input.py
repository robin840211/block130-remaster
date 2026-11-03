"""Test-only process-local mouse input; the real desktop cursor is untouched."""
import ctypes as C
from ctypes import wintypes as W
import struct
import time
from verify_isolated import K, bind, checked, post, u32

write = bind(K, 'WriteProcessMemory', W.BOOL, W.HANDLE, C.c_void_p, C.c_void_p, C.c_size_t, C.POINTER(C.c_size_t))
allocate = bind(K, 'VirtualAllocEx', C.c_void_p, W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD, W.DWORD)
protect = bind(K, 'VirtualProtectEx', W.BOOL, W.HANDLE, C.c_void_p, C.c_size_t, W.DWORD, C.POINTER(W.DWORD))
flush = bind(K, 'FlushInstructionCache', W.BOOL, W.HANDLE, C.c_void_p, C.c_size_t)


def put(process, address, data):
    count = C.c_size_t()
    checked(write(process, address, data, len(data), C.byref(count)))
    if count.value != len(data):
        raise RuntimeError('Short process write')


class Mouse:
    def __init__(self, process, hwnd):
        self.process, self.hwnd = process, hwnd
        self.memory = checked(allocate(process, None, 4096, 0x3000, 0x04))
        entry = self.memory + 32
        # BOOL WINAPI GetCursorPos(POINT *): copy the two private test coordinates.
        code = (bytes.fromhex('8b4424048b15') + struct.pack('<I', self.memory) +
                bytes.fromhex('89108b15') + struct.pack('<I', self.memory + 4) +
                bytes.fromhex('895004b801000000c20400'))
        put(process, entry, code)
        setter = self.memory + 80
        set_code = (bytes.fromhex('8b442404a3') + struct.pack('<I', self.memory) +
                    bytes.fromhex('8b442408a3') + struct.pack('<I', self.memory + 4) +
                    bytes.fromhex('b801000000c20800'))
        put(process, setter, set_code)
        previous = W.DWORD()
        checked(protect(process, self.memory, 4096, 0x40, C.byref(previous)))
        checked(flush(process, self.memory, 128))
        checked(protect(process, 0x419110, 8, 0x04, C.byref(previous)))
        put(process, 0x419110, struct.pack('<I', setter))
        put(process, 0x419114, struct.pack('<I', entry))
        unused = W.DWORD()
        checked(protect(process, 0x419110, 8, previous.value, C.byref(unused)))
        self.move(320, 295)

    def move(self, x, y):
        put(self.process, self.memory, struct.pack('<ii', x, y))

    def click(self, x, y, right=False):
        self.move(x, y)
        time.sleep(0.1)
        checked(post(self.hwnd, 0x204 if right else 0x201, 2 if right else 1, (y << 16) | x))
        time.sleep(0.1)
        checked(post(self.hwnd, 0x205 if right else 0x202, 0, (y << 16) | x))

    def start_game(self, capture):
        self.click(320, 240)
        time.sleep(1)
        capture('mode')
        x = u32(self.process, 0x4B8E78) * 8 + 30
        y = (u32(self.process, 0x4B8E7C) + 4) * 16 + 8
        self.click(x, y)
        time.sleep(1)
        capture('name')
        if u32(self.process, 0x421308) != 0x80:
            raise RuntimeError('Name entry was not reached')
        self.click(320, 456)
        self.move(250, 440)
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            if u32(self.process, 0x421308) == 1:
                break
            time.sleep(0.1)
        else:
            raise RuntimeError('Gameplay was not reached')
        blocks_before = u32(self.process, 0x41D478)
        self.click(250, 440, right=True)
        time.sleep(0.3)
        capture('playing')
        balls = u32(self.process, 0x498444)
        if balls == 0:
            raise RuntimeError('Right-click did not launch a ball')
        return {'state': u32(self.process, 0x421308), 'balls_after_launch': balls,
                'blocks_before_launch': blocks_before,
                'input': 'process-local GetCursorPos replacement plus window messages'}
