"""Produce a separate windowed build from the exact Block 1.30 executable."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ORIGINAL_SHA256 = '1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea'
RENDERER_SHA256 = '85e0f7d530dfda134793a57cb3e76b0287dcc96892ee57162dd68f47283b03a9'
RELEASE = 'https://github.com/FunkyFr3sh/cnc-ddraw/releases/download/v7.1.0.0/cnc-ddraw.zip'
EDITS = (
    (0x1A05C, b'DDRAW.dll\0', b'B130D.dll\0', 'Bind directly to the bundled renderer'),
    (0x8ECA, bytes.fromhex('6800000890'), bytes.fromhex('680000cf00'),
     'Create a hidden overlapped window; renderer sizes and shows it'),
    (0x906C, bytes.fromhex('a130af4b00'), bytes.fromhex('a13caf4b00'),
     'Restore surfaces on activation only after the sprite surface exists'),
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def patch_executable(data):
    if digest(data) != ORIGINAL_SHA256:
        raise ValueError('Original block130.exe SHA-256 does not match Block 1.30')
    output = bytearray(data)
    for offset, before, after, _ in EDITS:
        if output[offset:offset + len(before)] != before or len(before) != len(after):
            raise ValueError('Patch byte mismatch at 0x%x' % offset)
        output[offset:offset + len(before)] = after
    return bytes(output)


def build(source, output):
    data = patch_executable((source / 'block130.exe').read_bytes())
    shim = ROOT / 'obj' / 'B130D.dll'
    if not shim.exists():
        raise FileNotFoundError('Run tools/build_compat.ps1 first')
    build_info = json.loads(shim.with_name('build-manifest.json').read_text(encoding='utf-8-sig'))
    for name, key in [('compat.c', 'source_sha256'), ('compat.def', 'exports_sha256')]:
        if digest((ROOT / 'src' / name).read_bytes()) != build_info[key]:
            raise ValueError('Compatibility sources changed; run build_compat.ps1')
    dependencies = ('src/compat.c', 'src/compat.def', 'src/editor.c',
                    'src/editor.h', 'src/audio_controls.h', 'src/level_file.c', 'src/level_file.h',
                    'src/original_layout.h')
    for name in dependencies:
        if digest((ROOT / name).read_bytes()) != build_info.get('inputs', {}).get(name):
            raise ValueError('Compatibility input changed: %s; run build_compat.ps1' % name)
    if digest(shim.read_bytes()) != build_info['binary_sha256']:
        raise ValueError('Compatibility binary differs from its build manifest')
    cache = ROOT / 'obj'
    cache.mkdir(exist_ok=True)
    archive = cache / 'cnc-ddraw.zip'
    if not archive.exists():
        with urllib.request.urlopen(RELEASE, timeout=60) as response:
            archive.write_bytes(response.read())
    with zipfile.ZipFile(archive) as package:
        renderer = package.read('ddraw.dll')
    if digest(renderer) != RENDERER_SHA256:
        raise ValueError('cnc-ddraw renderer SHA-256 mismatch')
    license_text = (ROOT / 'LICENSES' / 'cnc-ddraw-MIT.txt').read_text(encoding='utf-8')
    output.mkdir(parents=True, exist_ok=True)
    (output / 'block130.exe').write_bytes(data)
    (output / 'B130R.dll').write_bytes(renderer)
    shutil.copyfile(shim, output / 'B130D.dll')
    shutil.copyfile(ROOT / 'config' / 'ddraw.ini', output / 'ddraw.ini')
    (output / 'LICENSE.cnc-ddraw.txt').write_text(license_text, encoding='utf-8')
    shutil.copyfile(ROOT / 'LICENSES' / 'cnc-ddraw-bundled-notices.txt', output / 'LICENSE.cnc-ddraw-notices.txt')
    sound_packs = {}
    for name in ('original', 'arcade'):
        folder = ROOT / 'assets' / 'wave' / name
        target = output / 'wave' / name
        if target.exists():
            shutil.rmtree(target)
        target.mkdir(parents=True)
        sound_packs[name] = {}
        if folder.is_dir():
            for wave in sorted(folder.iterdir()):
                if wave.is_file() and wave.suffix.lower() == '.wav':
                    shutil.copyfile(wave, target / wave.name)
                    sound_packs[name][wave.name] = digest(wave.read_bytes())
    # The player's own sounds live here; it is created once and never replaced.
    (output / 'wave' / 'custom').mkdir(parents=True, exist_ok=True)
    for filename in ('block130.sys', 'block130.dat', 'block130-modern.ini'):
        if (source / filename).exists() and not (output / filename).exists():
            shutil.copyfile(source / filename, output / filename)
    manifest = {
        'source_sha256': ORIGINAL_SHA256,
        'patched_sha256': digest(data),
        'renderer_sha256': RENDERER_SHA256,
        'compat_sha256': digest(shim.read_bytes()),
        'compat_build': build_info,
        'renderer_release': RELEASE,
        'sound_packs': sound_packs,
        'edits': [{'offset': hex(o), 'before': b.hex(), 'after': a.hex(), 'purpose': p}
                  for o, b, a, p in EDITS],
    }
    (output / 'patch-manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    return manifest


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--source', type=Path, default=ROOT / 'original')
    parser.add_argument('--output', type=Path, default=ROOT / 'bin')
    args = parser.parse_args()
    print(json.dumps(build(args.source.resolve(), args.output.resolve()), indent=2))
