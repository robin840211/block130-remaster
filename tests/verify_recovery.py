"""Compare the compiled recovered loader with the extracted stage atlas."""
import argparse
import csv
import json
from pathlib import Path


def checksum(values):
    result=2166136261
    for value in values:
        result=((result^value)*16777619)&0xffffffff
    return result


def expected_masks(cells):
    masks=[0]*390
    for y,row in enumerate(cells):
        for x,kind in enumerate(row):
            i=y*15+x
            if kind==-1 or kind in (12,13,14,15): continue
            if x==0: masks[i]|=1
            else:
                if cells[y][x-1]!=-1 and cells[y][x-1] not in (12,13,14,15):
                    masks[i]|=1; masks[i-1]|=4
                if x==14: masks[i]|=4
            if y==0: masks[i]|=2
            elif cells[y-1][x]!=-1 and cells[y-1][x] not in (12,13,14,15):
                masks[i]|=2; masks[i-15]|=8
    return masks


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('stages',type=Path); p.add_argument('compiled_output',type=Path)
    args=p.parse_args()
    stages=json.loads(args.stages.read_text(encoding='utf-8'))['stages']
    actual=list(csv.DictReader(args.compiled_output.read_text(encoding='utf-8').splitlines()))
    assert len(stages)==len(actual)==50
    for stage,row in zip(stages,actual):
        cells=stage['cells']
        assert int(row['stage'])==stage['number']
        assert int(row['occupied'])==stage['occupied']
        assert int(row['clear_target_count'])==stage['clear_target_count']
        assert int(row['type_checksum'])==checksum(255 if c==-1 else c for r in cells for c in r)
        assert int(row['mask_checksum'])==checksum(expected_masks(cells))
    print('PASS: 50 stages, 19,500 cell types, original collision masks, and clear counters')
