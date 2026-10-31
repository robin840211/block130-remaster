"""Create a machine-readable function map from the Ghidra export."""
import argparse
import csv
import hashlib
import json
import re
from pathlib import Path

ALIASES={
    0x401000:'initialize_frame_history',0x401040:'load_game_assets_and_sounds',
    0x4012d0:'initialize_stage',0x401900:'update_blocks_fragments_and_items',
    0x402290:'initialize_directdraw',0x4023e0:'release_directdraw',
    0x402420:'load_bitmap_to_surface',0x4025a0:'restore_directdraw_surfaces',
    0x4025f0:'draw_small_bitmap_text',0x4026c0:'draw_large_bitmap_text',
    0x4028e0:'measure_large_bitmap_text',0x4029f0:'update_paddle_and_ball_physics',
    0x4046a0:'build_text_particles',0x406c00:'draw_gameplay',
    0x407fa0:'render_frame_and_dispatch_state',0x4085d0:'stage_selection_dialog',
    0x408e40:'register_main_window_class',0x408f00:'initialize_main_window',
    0x409030:'main_window_proc',0x40cbd0:'save_settings_and_records',
    0x40cef0:'load_settings_and_records',0x40d880:'ezsound_initialize',
    0x40da80:'ezsound_shutdown',0x40db50:'ezsound_load_wave',
    0x40de80:'ezsound_play',0x40df10:'ezsound_stop'}
GLOBALS={0x421308:'game_state',0x425268:'stage_index',0x41d478:'remaining_clear_targets',
         0x498444:'active_ball_count',0x4b8fc8:'remaining_ball_stock',0x41ce58:'ball_radius',
         0x49d288:'paddle_x',0x49d290:'paddle_y',0x4290d0:'left_mouse_down',
         0x4a15ec:'paddle_width_units',0x498438:'gravity',0x49d278:'physics_fps',
         0x428f60:'previous_frame_tick',0x41ce50:'frame_history_index',
         0x49f6ac:'frame_history_ms',0x421310:'measured_fps'}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory',type=Path)
    args=parser.parse_args(); directory=args.directory
    source=(directory/'block130_decompiled.c').read_text(encoding='utf-8')
    bodies={int(address,16):body for address,body in re.findall(
        r'/\* Address: ([0-9a-f]+); size: \d+ \*/(.*?)(?=/\* Address: |\Z)',source,re.S)}
    functions=[]
    for row in csv.DictReader((directory/'functions.tsv').read_text(encoding='utf-8').splitlines(),delimiter='\t'):
        address=int(row['address'],16); body=bodies.get(address,'')
        functions.append({'address':'0x'+row['address'],'name':row['name'],
                          'suggested_name':ALIASES.get(address), 'size':int(row['size']),
                          'category':'game' if address<0x40d880 else 'sound_library' if address<0x40f3f0 else 'runtime_or_thunk',
                          'decompiled':row['decompiled']=='true',
                          'warnings':re.findall(r'/\* WARNING.*?\*/',body,re.S),
                          'unresolved_x87_values':len(re.findall(r'\b(?:extraout_ST\w*|unaff_\w*)\b',body))})
    manifest=json.loads((directory/'manifest.json').read_text(encoding='utf-8'))
    result={'input_sha256':manifest['input_sha256'],'functions':functions,
            'function_count':len(functions),'decompiled_count':sum(f['decompiled'] for f in functions),
            'game_function_count':sum(f['category']=='game' for f in functions),
            'warning_function_count':sum(bool(f['warnings']) for f in functions),
            'decompiled_sha256':hashlib.sha256(source.encode('utf-8')).hexdigest()}
    (directory/'source-map.json').write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    game='/* Decompiled gameplay functions with evidence-based aliases. Requires type/global recovery before rebuilding. */\n'
    game+='\n'.join('/* Address: %08x */\n%s'%(address,body) for address,body in bodies.items() if address<0x40d880)
    for address,name in ALIASES.items():
        game=game.replace('FUN_%08x'%address,name)
    for address,name in GLOBALS.items():
        game=game.replace('DAT_%08x'%address,name)
    (directory/'gameplay_decompiled.c').write_text(game,encoding='utf-8')
    print(json.dumps({k:v for k,v in result.items() if k!='functions'}))
