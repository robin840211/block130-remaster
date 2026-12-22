"""Exercise the native installer without launching either game executable."""
from pathlib import Path
import hashlib
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def run(work):
    exe = work / 'Block130Patcher.exe'
    shutil.copyfile(ROOT / 'release' / exe.name, exe)
    src = work / 'Game Files'
    src.mkdir()
    (src / 'block130.exe').write_bytes(b'wrong version')
    (src / 'other.dll').write_bytes(b'unrelated')
    out = work / 'Remaster'

    def patch(*args, ok=True, dest=out):
        result = subprocess.run([exe, '--source', src, '--output', dest, *args],
                                capture_output=True, timeout=60)
        assert result.returncode == (0 if ok else 1), result
        return result.stdout

    patch(ok=False)
    assert not out.exists()
    shutil.copyfile(ROOT / 'original/block130.exe', src / 'block130.exe')
    patch(dest=src, ok=False)
    patch()
    assert not (out / 'other.dll').exists()
    assert not list((out / 'wave').rglob('*.wav'))
    assert hashlib.sha256((out / 'block130.exe').read_bytes()).hexdigest() == (
        'c3c4dc5118a39f513c2660f09607f831b78d25d96ef2ab7b2d58388244f07184')
    for file, license_file in [('LICENSE.remaster.txt', 'LICENSE'),
                               ('LICENSE.block130.txt', 'LICENSES/BLOCK130.txt'),
                               ('LICENSE.cnc-ddraw.txt', 'LICENSES/cnc-ddraw-MIT.txt'),
                               ('LICENSE.cnc-ddraw-notices.txt', 'LICENSES/cnc-ddraw-bundled-notices.txt')]:
        assert not (out / file).exists()
        assert (out / 'LICENSES' / file).read_bytes() == (ROOT / license_file).read_bytes()
    saved = ['block130-run.sav', 'block130.sys', 'block130.dat', 'block130-modern.ini',
             'wave/custom/title.wav', 'custom/level.txt']
    for name in saved:
        (out / name).parent.mkdir(exist_ok=True)
        (out / name).write_bytes(b'keep')
    wave = b'RIFF\x04\0\0\0WAVE'
    with zipfile.ZipFile(work / 'block_wave.zip', 'w', zipfile.ZIP_DEFLATED) as archive:
        archive.writestr('sounds/BALL.WAV', wave)
        archive.writestr('../attack.dll', b'unrelated')
    (work / 'block_wave_arcade.zip').write_bytes(b'bad zip')
    assert b'Arcade skipped' in patch()
    assert not list(work.rglob('attack.dll'))
    assert (out / 'wave/original/ball.wav').read_bytes() == wave
    (src / 'README.TXT').write_text('Unrelated package notes', encoding='utf-8')
    patch('--arcade', out / 'wave/original')
    notice = (out / 'LICENSES/LICENSE.block130.txt').read_text(encoding='utf-8')
    assert '著作権について' in notice and 'KENTA(22)' in notice and 'EZSound System' in notice
    assert (out / 'wave/arcade/ball.wav').read_bytes() == wave
    assert not (out / 'patch-manifest.json').exists()
    assert all((out / name).read_bytes() == b'keep' for name in saved)
    # A collision partway through the update should restore the previous files.
    (out / 'B130D.dll').write_bytes(b'old')
    (out / 'ddraw.ini').rename(out / 'saved.ini')
    (out / 'ddraw.ini').mkdir()
    patch(ok=False)
    assert (out / 'B130D.dll').read_bytes() == b'old'
    assert not list(out.glob('.patch-*'))
    print('Patcher CLI checks passed')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(dir=ROOT / 'obj') as folder:
        run(Path(folder))
