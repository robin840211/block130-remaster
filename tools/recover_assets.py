"""Extract the original PE resources and the 50 exact stage grids (Python 3.8+)."""
import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path

# COLORREF constants and type values from 0x401487..0x4016c7.
COLOR_TO_TYPE = {0x008080: 0, 0x00ffff: 1, 0xff0000: 2, 0x808080: 5,
                 0x0000ff: 6, 0xff00ff: 7, 0xffff00: 9, 0: 10,
                 0x000080: 12, 0x800000: 13, 0x008000: 14,
                 0x00ff00: 15, 0xc0c0c0: 16, 0xffffff: -1}
ROOT = Path(__file__).resolve().parents[1]


def read_dib(dib):
    size, width, height, planes, depth, compression = struct.unpack_from('<IiiHHI', dib)
    if size != 40 or planes != 1 or depth not in (4, 8) or compression:
        raise ValueError('Expected an uncompressed 4-bit or 8-bit Windows DIB')
    used = struct.unpack_from('<I', dib, 32)[0] or 1 << depth
    palette = [tuple(dib[size+i*4:size+i*4+3]) for i in range(used)]
    offset = size + 4*used
    stride = ((width*depth + 31)//32)*4
    rows = []
    for y in range(abs(height)):
        raw_y = abs(height)-y-1 if height > 0 else y
        row = dib[offset+raw_y*stride:offset+(raw_y+1)*stride]
        rows.append([row[x] if depth == 8 else (row[x//2] >> (4 if x%2 == 0 else 0)) & 15
                     for x in range(width)])
    return width, height, depth, palette, rows, offset, stride


def bmp_from_dib(dib):
    *_, offset, stride = read_dib(dib)
    return struct.pack('<2sIHHI', b'BM', len(dib)+14, 0, 0, offset+14) + dib


def png_bytes(width,height,color_type,rows):
    def chunk(kind,payload):
        data=kind+payload
        return struct.pack('>I',len(payload))+data+struct.pack('>I',zlib.crc32(data)&0xffffffff)
    return (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',width,height,8,color_type,0,0,0))+
            chunk(b'IDAT',zlib.compress(b''.join(b'\x00'+row for row in rows),9))+chunk(b'IEND',b''))


def transparent_atlas(dib):
    width,height,depth,palette,rows,_,_=read_dib(dib)
    assert depth==8
    rgba=[]; alpha=[]
    for row in rows:
        rgba_row=bytearray();alpha_row=bytearray()
        for index in row:
            b,g,r=palette[index]
            a=0 if index==71 else 255
            rgba_row.extend((r,g,b,a));alpha_row.append(a)
        rgba.append(bytes(rgba_row));alpha.append(bytes(alpha_row))
    return png_bytes(width,height,6,rgba),png_bytes(width,height,0,alpha)


def stages_from_dib(dib):
    width, height, depth, palette, rows, _, _ = read_dib(dib)
    assert (width, height, depth) == (161, 136, 4)
    stages = []
    for stage in range(50):
        cells = []
        for y in range(26):
            row = []
            for x in range(15):
                b, g, r = palette[rows[(stage//10)*27+y+1][(stage%10)*16+x+1]]
                row.append(COLOR_TO_TYPE[r | g << 8 | b << 16])
            cells.append(row)
        stages.append({'number': stage+1, 'cells': cells,
                       'occupied': sum(c != -1 for row in cells for c in row),
                       'clear_target_count': sum(c != -1 and c not in (5,12,13,14,15)
                                                 for row in cells for c in row)})
    return {'format': 'block130-stages-v1', 'columns': 15, 'rows': 26,
            'empty': -1, 'stages': stages}


def extract(exe, output):
    import pefile
    raw = exe.read_bytes()
    pe = pefile.PE(data=raw)
    if not hasattr(pe, 'DIRECTORY_ENTRY_RESOURCE') or not any(
        group.id == 2 and any(str(entry.name) == 'DATA' for entry in group.directory.entries)
        for group in pe.DIRECTORY_ENTRY_RESOURCE.entries
    ):
        raise ValueError('Expected a DATA bitmap resource')
    # Preserve an edited stage document when regenerating extracted assets.
    stages_path = output / 'stages.json'
    if stages_path.exists():
        for group in pe.DIRECTORY_ENTRY_RESOURCE.entries:
            if group.id != 2:
                continue
            for entry in group.directory.entries:
                if str(entry.name) == 'DATA':
                    info = entry.directory.entries[0].data.struct
                    expected = stages_from_dib(pe.get_data(info.OffsetToData, info.Size))
                    if json.loads(stages_path.read_text(encoding='utf-8')) != expected:
                        raise FileExistsError('Edited stages.json exists; select another output directory')
    output.mkdir(parents=True, exist_ok=True)
    manifest = {'input_sha256': hashlib.sha256(raw).hexdigest(), 'input_size':len(raw),
                'image_base':hex(pe.OPTIONAL_HEADER.ImageBase), 'resources':[]}
    for group in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        for entry in group.directory.entries:
            name = str(entry.name) if entry.name else str(entry.id)
            for lang in entry.directory.entries:
                info = lang.data.struct
                data = pe.get_data(info.OffsetToData, info.Size)
                filename = 'resource_{}_{}_{}.bin'.format(group.id,name,lang.id)
                (output/filename).write_bytes(data)
                record = {'type':group.id,'name':name,'language':lang.id,
                          'rva':hex(info.OffsetToData),'file_offset':pe.get_offset_from_rva(info.OffsetToData),
                          'size':len(data),'sha256':hashlib.sha256(data).hexdigest(),'file':filename}
                if group.id == 2:
                    (output/(name+'.bmp')).write_bytes(bmp_from_dib(data))
                    width,height,depth,*_ = read_dib(data)
                    record.update(width=width,height=height,depth=depth)
                    if name == 'BITMAP':
                        rgba,alpha=transparent_atlas(data)
                        (output/'BITMAP.rgba.png').write_bytes(rgba)
                        (output/'BITMAP.alpha.png').write_bytes(alpha)
                        _,_,_,palette,rows,_,_=read_dib(data)
                        record.update(transparent_palette_index=71,
                                      transparent_rgb=list(palette[71][::-1]),
                                      transparent_pixel_count=sum(c==71 for row in rows for c in row),
                                      rgba_png_sha256=hashlib.sha256(rgba).hexdigest())
                    if name == 'DATA':
                        stages = stages_from_dib(data)
                        (output/'stages.json').write_text(json.dumps(stages,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
                manifest['resources'].append(record)
    (output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print(json.dumps({'resources':len(manifest['resources']),'stages':len(stages['stages']),
                      'occupied_cells':sum(s['occupied'] for s in stages['stages'])}))


def encode_stages(document, raw):
    dib = bytearray(raw[14:] if raw[:2] == b'BM' else raw)
    width,height,depth,palette,rows,offset,stride = read_dib(dib)
    assert (width,height,depth) == (161,136,4)
    indices = {COLOR_TO_TYPE[r|g<<8|b<<16]:i for i,(b,g,r) in enumerate(palette)
               if (r|g<<8|b<<16) in COLOR_TO_TYPE}
    if len(document['stages']) != 50:
        raise ValueError('Expected exactly 50 stages')
    for stage, entry in enumerate(document['stages']):
        if len(entry['cells']) != 26 or any(len(row)!=15 for row in entry['cells']):
            raise ValueError('Every stage must contain 26 rows of 15 cells')
        for y,row in enumerate(entry['cells']):
            for x,kind in enumerate(row):
                if kind not in indices:
                    raise ValueError('Unsupported original type: '+str(kind))
                px=(stage%10)*16+x+1
                py=(stage//10)*27+y+1
                pos=offset+(height-py-1)*stride+px//2
                shift=4 if px%2==0 else 0
                dib[pos]=(dib[pos] & ~(15<<shift)) | indices[kind]<<shift
    if stages_from_dib(dib)['stages'] != [dict(s, occupied=sum(c!=-1 for r in s['cells'] for c in r),
                  clear_target_count=sum(c!=-1 and c not in (5,12,13,14,15) for r in s['cells'] for c in r))
                  for s in document['stages']]:
        raise ValueError('Repacked stages differ')
    return dib


def pack(stages_path, template, output):
    document = json.loads(stages_path.read_text(encoding='utf-8'))
    dib = encode_stages(document, template.read_bytes())
    output.write_bytes(bmp_from_dib(dib) if output.suffix.lower()=='.bmp' else dib)
    print('Packed 50 stages')


def inject(stages_path, exe, output):
    import pefile
    if exe.resolve()==output.resolve():
        raise ValueError('Select a separate output executable path')
    if output.exists():
        raise FileExistsError('Output executable already exists: %s' % output)
    raw=exe.read_bytes()
    pe=pefile.PE(data=raw)
    matches=[lang.data.struct for group in pe.DIRECTORY_ENTRY_RESOURCE.entries if group.id==2
             for entry in group.directory.entries if str(entry.name)=='DATA'
             for lang in entry.directory.entries]
    if len(matches)!=1:
        raise ValueError('Expected one original DATA bitmap resource')
    info=matches[0]
    offset=pe.get_offset_from_rva(info.OffsetToData)
    document=json.loads(stages_path.read_text(encoding='utf-8'))
    dib=encode_stages(document,pe.get_data(info.OffsetToData,info.Size))
    if len(dib)!=info.Size:
        raise ValueError('The resource size must remain fixed')
    patched=raw[:offset]+dib+raw[offset+info.Size:]
    output.write_bytes(patched)
    print(json.dumps({'output':str(output),'input_sha256':hashlib.sha256(raw).hexdigest(),
                      'output_sha256':hashlib.sha256(patched).hexdigest(),
                      'resource_offset':offset,'resource_size':len(dib),
                      'changed_bytes':sum(a!=b for a,b in zip(raw,patched))}))


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    sub=parser.add_subparsers(dest='command',required=True)
    p=sub.add_parser('extract'); p.add_argument('--exe',type=Path,default=ROOT/'block130'/'block130.exe'); p.add_argument('--output',type=Path,default=ROOT/'analysis'/'generated')
    p=sub.add_parser('pack'); p.add_argument('stages',type=Path); p.add_argument('template',type=Path); p.add_argument('output',type=Path)
    p=sub.add_parser('inject'); p.add_argument('stages',type=Path); p.add_argument('--exe',type=Path,default=ROOT/'block130'/'block130.exe'); p.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.command=='extract': extract(args.exe,args.output)
    elif args.command=='pack': pack(args.stages,args.template,args.output)
    else: inject(args.stages,args.exe,args.output)
