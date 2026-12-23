"""Check immediate trial actions and displayed version on an isolated desktop."""
import argparse
import ctypes as C
from ctypes import wintypes as W
import json
from pathlib import Path
import struct
import time
from isolated_input import Mouse, allocate, protect, flush, put
from verify_isolated import ROOT, run, read, u32, post, checked, capture_surface
from verify_editor import PERSISTENT


def exercise(process, hwnd, folder):
    mouse=Mouse(process,hwnd)
    memory=checked(allocate(process,None,4096,0x3000,0x40))
    entry=memory+128
    original=read(process,0x40de80,10)
    assert original==bytes.fromhex('8b4424048b1574ba4b00')
    code=bytes.fromhex('9c608b44242883f8147307ff0485')+struct.pack('<I',memory)+bytes.fromhex('619d')+original
    code+=b'\xe9'+struct.pack('<i',0x40de8a-(entry+len(code)+5))
    put(process,entry,code)
    old=W.DWORD(); checked(protect(process,0x40de80,5,0x40,C.byref(old)))
    put(process,0x40de80,b'\xe9'+struct.pack('<i',entry-0x40de85))
    unused=W.DWORD(); checked(protect(process,0x40de80,5,old.value,C.byref(unused)))
    checked(flush(process,entry,len(code))); checked(flush(process,0x40de80,5))
    def sounds(): return struct.unpack('<20I',read(process,memory,80))
    def snapshot(): return [read(process,address,size) for address,size in PERSISTENT]
    def key(value=0x1b):
        checked(post(hwnd,0x100,value,1));time.sleep(.035);checked(post(hwnd,0x101,value,0xc0000001))
    def state(value,timeout=12):
        end=time.monotonic()+timeout
        while u32(process,0x421308)!=value and time.monotonic()<end: time.sleep(.005)
        assert u32(process,0x421308)==value
    assert read(process,0x41b2c8,4)==read(process,0x41b3e4,4)==b'1.30'
    capture_surface(process,folder/'title-remaster.png')
    mouse.click(320,304);time.sleep(.2);state(0x200)
    mouse.click(472,404);time.sleep(.4)  # NEW on the stage page
    mouse.click(532,48);mouse.click(32,24)
    saved=snapshot()
    key(0x74);state(2);state(1)
    key();time.sleep(.8)
    before=sounds();mouse.move(320,280)
    checked(post(hwnd,0x201,1,(280<<16)|320));start=time.monotonic();state(2,.3)
    retry_delay=time.monotonic()-start
    assert u32(process,0x4b8da8)==4, 'Retry did not hand closing panel to native pause'
    checked(post(hwnd,0x202,0,(280<<16)|320))
    after=sounds();assert after[14]==before[14]+1 and after[13]==before[13]
    capture_surface(process,folder/'retry-native-close.png')
    key();assert u32(process,0x421308)==2
    state(1);assert u32(process,0x4b8da8)==1
    capture_surface(process,folder/'trial-remaster.png')
    key();time.sleep(.8);before=sounds();mouse.move(320,312)
    checked(post(hwnd,0x201,1,(312<<16)|320));start=time.monotonic();state(0x200,.25)
    back_delay=time.monotonic()-start
    checked(post(hwnd,0x202,0,(312<<16)|320))
    after=sounds();assert after[14]==before[14]+1 and after[13]==before[13]
    assert snapshot()==saved
    key();time.sleep(.9);mouse.click(320,296);time.sleep(.6)  # DISCARD: the stage has unsaved edits
    key();state(0x40);time.sleep(.3)
    return {'retry_seconds':retry_delay,'back_seconds':back_delay,'change_sound_only':True,'persistent_restored':True,'version':'1.30 remaster'}

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,default=ROOT/'bin');parser.add_argument('--work-dir',type=Path,default=ROOT/'obj'/'verify'/'actions')
    args=parser.parse_args()
    report=run('gdi',0,False,args.source,args.work_dir,exercise)
    assert report['esc_exit'] and report['before']['screen']==report['after']['screen']
    print(json.dumps(report['scenario']))
