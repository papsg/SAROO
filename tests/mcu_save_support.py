"""Synthetic, sparse FAT32 media for actual firmware/FatFs tests only."""
# Adapted from paps-g's aa74eb3e host fixtures; no SD device operations.
import hashlib
import json
import os
import re
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from menu_command_source import load_case
from file_buffer_source import file_buffer_source
from cdc_reply_source import bswap_source
from test_menu_cdplayer import function as menu_function

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'tests/build/mcu-save'

def make_fat32(path, sectors=131072):
    """Small sparse FAT32 fixture with two FATs and a single root cluster."""
    fat_sectors = (sectors + 127) // 128
    boot = bytearray(512)
    boot[:11] = b'\xeb\x58\x90MSDOS5.0'
    struct.pack_into('<HBHBHHBHHHII', boot, 11,
                     512, 1, 32, 2, 0, 0, 0xf8, 0, 32, 16, 0, sectors)
    struct.pack_into('<IHHIHH', boot, 36, fat_sectors, 0, 0, 2, 1, 6)
    boot[64] = 0x80; boot[66] = 0x29
    boot[71:82] = b'SAVE TEST  '
    boot[82:90] = b'FAT32   '; boot[510:512] = b'\x55\xaa'
    info = bytearray(512)
    struct.pack_into('<I', info, 0, 0x41615252)
    struct.pack_into('<III', info, 484, 0x61417272, 0xffffffff, 0xffffffff)
    info[510:512] = b'\x55\xaa'
    with path.open('wb') as f:
        f.truncate(sectors * 512)
        for sector in (0, 6): f.seek(sector * 512); f.write(boot)
        for sector in (1, 7): f.seek(sector * 512); f.write(info)
        for sector in (32, 32 + fat_sectors):
            f.seek(sector * 512); f.write(struct.pack('<III', 0x0ffffff8, 0x0fffffff, 0x0fffffff))


def config_loader_source(module):
    """Keep the matcher and loader through the end of parse_config."""
    start = module.index(b'static char *gameid_split(')
    matcher = module[start:module.index(b'/******************************************************************************/', start)]
    start = module.index(b'char *get_line(')
    parse = module.index(b' parse_config(', start)
    end = module.index(b'\n}', parse) + 2
    return (matcher + module[start:end] + b'\n').replace(b'0x24002000', b'TEST_SCRATCH_ADDR')


class MCUSaveTest(unittest.TestCase):
    fixture = 'startup'

    @classmethod
    def setUpClass(cls):
        source = Path(os.environ.get('SAROO_MCU_SAVE_DIR', ROOT / 'Firm_MCU/Saturn')).resolve()
        BUILD.mkdir(parents=True, exist_ok=True)
        cls.target = Path(tempfile.mkdtemp(prefix=cls.fixture+'-', dir=BUILD))
        cls.results = []
        module = (source / 'saturn_utils.c').read_bytes()
        begin = module.index(b'#define SSAVE_FILE')
        marker = b'static FIL cover_fp;' if cls.fixture in ('runtime', 'extents', 'reopen', 'api', 'disc', 'owner') else b'int load_savefile(char *gameid)'
        end = module.index(marker, begin)
        save = (module[begin:end].replace(b'0x24002000', b'TEST_SCRATCH_ADDR')
                .replace(b'SYSINFO_ADDR', b'TEST_SAVE_SYSINFO_ADDR')
                .replace(b'(0x02000000u | (SMEMS_HDR & 0xffffffu))', b'TEST_SATURN_SMEMS_HDR'))
        (cls.target / 'save-startup.inc').write_bytes(file_buffer_source(module) + save)
        main = (source / 'saturn_main.c').read_bytes()
        call = main.index(b'open_savefile();')
        begin = main.rfind(b'\n', 0, call) + 1
        end = main.index(b'\t*(u32*)(SYSINFO_ADDR+0x00)', call)
        (cls.target / 'save-startup-gate.inc').write_bytes(main[begin:end])
        inputs = {'Saturn/saturn_utils.c': module, 'Saturn/saturn_main.c': main}
        harnesses = ['mcu_save_startup.c', 'mcu_save_support.py', 'test_mcu_save_startup.py',
                     'file_buffer_source.py']
        catalog_definitions = b''
        if cls.fixture in ('disc', 'cue', 'header', 'discovery', 'cover'):
            header = (source / 'cdc.h').read_bytes(); inputs['Saturn/cdc.h'] = header
            catalog_definitions = b'\n'.join(line for line in header.splitlines() if line.startswith(
                (b'#define BIN_DIRECTORY_ENTRY ', b'#define BIN_PATH_CAPACITY ', b'#define BIN_ROOT '))) + b'\n'
        invalidate_directory = b''
        if cls.fixture in ('disc', 'cue', 'header'):
            cdc = (source/'saturn_cdc.c').read_bytes()
            inputs['Saturn/saturn_cdc.c'] = cdc
            signature = b'void invalidate_directory('
            if signature in cdc:
                begin = cdc.index(signature)
                invalidate_directory = cdc[begin:cdc.index(b'\n}',begin)+2]+b'\n'
            (cls.target/'directory-invalidate.inc').write_bytes(invalidate_directory)
        if cls.fixture in ('runtime', 'extents', 'reopen', 'disc', 'cue', 'header', 'owner'):
            header = (source / 'cdc.h').read_bytes(); inputs['Saturn/cdc.h'] = header
            start = header.rfind(b'typedef struct', 0, header.index(b'}TRACK_INFO;'))
            last = b'} SUBINDEX_TABLE;' if b'} SUBINDEX_TABLE;' in header else b'}TRACK_INFO;'
            end = header.index(b'typedef struct', header.index(last))
            (cls.target / 'track-layout.h').write_bytes(header[start:end])
            (cls.target / 'track-limit.h').write_bytes(b'\n'.join(
                line for line in header.splitlines() if line.startswith((b'#define MAX_TRACKS', b'#define PLAYTYPE_')))+b'\n')
            harnesses += ['track_fixture.h']
        if cls.fixture in ('runtime', 'extents', 'reopen', 'owner'):
            disc = (source / 'cdimg.c').read_bytes(); inputs['Saturn/cdimg.c'] = disc
            begin = disc.index(b'int get_gameid(')
            selected = disc[begin:disc.index(b'\n}', begin)+2]
            if b'static int read_ip(' in disc:
                selected = disc[disc.index(b'static int read_ip('):begin] + selected
            (cls.target / 'game-id.inc').write_bytes(selected.replace(b'0x24002000', b'TEST_SCRATCH_ADDR'))
            call = disc.index(b'load_savefile(gameid);')
            tail = disc[disc.rfind(b'\n', 0, call)+1:disc.index(b'int get_disc_ip(', call)]
            if b'sector_overlay_publish_handoff();' in tail:
                # This fixture owns saves only. The complete overlay loader
                # is exercised separately with its actual mount and handoff.
                tail = re.sub(rb'        if \(overlay_requested && retv\) \{\n'
                              rb'            unload_disc\(\);\n            goto _exit;\n        \}\n'
                              rb'        if \(open_disc && overlay_requested && sector_overlay_(?:replaces_callback|action)\(\)\)\n'
                              rb'            sector_overlay_publish_handoff\(\);\n', b'', tail)
            (cls.target / 'disc-finish.inc').write_bytes(tail)
            harnesses += ['mcu_save_runtime.c', 'test_mcu_save_runtime.py']
        if cls.fixture == 'extents':
            harnesses += ['mcu_save_extents.c', 'test_mcu_save_extents.py']
        if cls.fixture == 'reopen':
            harnesses += ['mcu_save_reopen.c', 'test_mcu_save_reopen.py']
        if cls.fixture == 'owner':
            harnesses += ['mcu_save_owner.c', 'test_mcu_save_owner.py']
            if hasattr(cls, 'prepare_menu'):
                inputs.update(cls.prepare_menu(source, cls.target))
                harnesses += ['menu_save_owner.c', 'test_mcu_save_menu_owner.py']
        if cls.fixture in ('api', 'disc'):
            harnesses += ['mcu_save_api.c', 'test_mcu_save_api.py']
            path = Path(os.environ.get('SAROO_GAME_SAVE_SOURCE', ROOT / 'Firm_Saturn/game_save.c'))
            data = path.read_bytes(); inputs['Firm_Saturn/game_save.c'] = data
            (cls.target / 'game_save.c').write_bytes(data.replace(b'0x06000c20', b'TEST_IP_ADDR'))
            for name in ('main.h', 'smpc.h'):
                data = (ROOT / 'tests/firmware-save-stubs' / name).read_bytes()
                (cls.target / name).write_bytes(data); inputs['tests/firmware-save-stubs/' + name] = data
        if cls.fixture == 'disc':
            harnesses += ['mcu_save_disc.c', 'test_mcu_save_disc.py', 'menu_command_source.py']
            (cls.target / 'config-disc.inc').write_bytes(config_loader_source(module))
            coupled = (ROOT / 'tests/mcu_save_api.c').read_bytes()
            (cls.target / 'coupled-harness.inc').write_bytes(coupled[:coupled.index(b'int main(')])
            disc = (source / 'cdimg.c').read_bytes(); inputs['Saturn/cdimg.c'] = disc
            cdc = (source / 'saturn_cdc.c').read_bytes()
            begin = cdc.index(b'static int file_info_index(u32 fid)')
            index = cdc[begin:cdc.index(b'\n}', begin)+2]
            begin = cdc.index(b'int get_file_info(void)')
            query = cdc[begin:cdc.index(b'\n}', begin)+2]
            (cls.target / 'file-info.inc').write_bytes(index + b'\n' + query + b'\n')
            begin = cdc.index(b'static __attribute__((noinline)) void clear_drive_position(void)')
            publisher = cdc.index(b'void publish_open_tray(void)', begin)
            end = cdc.index(b'\n}', publisher) + 2
            (cls.target / 'tray-publish.inc').write_bytes(cdc[begin:end] + b'\n')
            begin = disc.index(b'int parse_iso(')
            close = disc.index(b'static int close_tracks(int count)\n{') if b'static int close_tracks(int count)\n{' in disc else disc.index(b'int unload_disc(')
            parts = [disc[disc.index(b'int get_gameid('):disc.index(b'int load_pcm(')],
                     disc[disc.index(b'int load_pcm('):disc.index(b'int parse_iso(')],
                     disc[begin:disc.index(b'\n}', begin)+2],
                     disc[close:disc.index(b'int find_cue_iso(')]]
            if b'static int join_path(' in disc:
                parts.insert(0, disc[disc.index(b'static int join_path('):disc.index(b'int get_gameid(')])
                parts.append(disc[disc.index(b'static int game_dir('):disc.index(b'int load_disc(')])
            (cls.target / 'disc-core.inc').write_bytes(catalog_definitions +
                b''.join(parts).replace(b'0x24002000', b'TEST_SCRATCH_ADDR'))
            overlay = re.search(rb'^#define SD_OVERLAY_REQUEST .+$', header, re.M)
            (cls.target / 'disc-load.inc').write_bytes((overlay[0] + b'\n' if overlay else b'') + disc[disc.index(b'int load_disc('):])
            signature = b'int load_disc(int index, int start_save)' in disc
            (cls.target / 'disc-api.h').write_text('#define DISC_STARTS_SAVE %d\n' % signature)
            if b'int pause_disc(void)' in main:
                begin = main.index(b'int pause_drive(void)') if b'int pause_drive(void)' in main else main.index(b'int pause_disc(void)')
                if b'int synchronize_drive(' in main:
                    begin = main.index(b'int synchronize_drive(')
                pause = main[begin:main.index(b'void cdc_delay(', begin)]
            else:
                pause = b'static int pause_disc(void) { return 0; }\n'
            (cls.target / 'pause-disc.inc').write_bytes(pause)
            ack = b''
            for signature in (b'static void acknowledge_disc_pause(void)', b'int outside_play_range(',
                              b'static int acknowledge_drive_request('):
                if signature in main:
                    start = main.index(signature)
                    ack += main[start:main.index(b'\n}', start)+2] + b'\n'
            begin = main.index(b'_restart_nowait:')
            begin = main.index(b'\t\tif(cdb.pause_request)',begin)
            end = main.index(b'\n\t\t}',begin)+4
            restart = main[begin:end]
            begin = main.index(b'\t\t\tif(cdb.pause_request)',end)
            end = main.index(b'\n\t\t\t}',begin)+5
            active = main[begin:end]
            # Test-only preemption checkpoint after actual idle publication.
            for name, code in (('pause-ack.inc', ack), ('pause-worker.inc', restart), ('pause-active-worker.inc', active)):
                code = re.sub(rb'(cdb\.play_type\s*=\s*0;)', rb'\1 publication_checkpoint();', code)
                (cls.target / name).write_bytes(code)
            signature = b'static int service_tray(void)'
            if signature in main:
                begin = main.index(signature)
                code = main[begin:main.index(b'\n}', begin)+2]
            else:
                begin = main.index(b'\t\t\tif(next_disc>=0)')
                end = main.index(b'\n\t\t\tHIRQ = HIRQ_SCDQ;', begin)
                code = b'static int service_tray(void) { int retv = 0;\n' + main[begin:end] + b'\nreturn 0;\n}'
            (cls.target / 'swap.inc').write_bytes(code + b'\n')
            (cls.target / 'menu-load.inc').write_bytes(load_case(main))
            startup = main.index(b'case SSCMD_STARTUP:')
            select = main.index(b'case SSCMD_SELECT:', startup)
            reply = main.index(b'    save_reply:')
            (cls.target / 'menu-startup.inc').write_bytes(
                main[startup:select] + main[reply:startup])
            data = (source.parent / 'Main/sdio_h7.c').read_bytes(); inputs['Main/sdio_h7.c'] = data
            clock = data.index(b'#define SDCLK_LOW ')
            prefix = data[clock:data.index(b'\n', clock)+1]
            if b'static u8 sd_pending_write;' in data:
                prefix += b'static u8 sd_pending_write;\n'
            reset = data.find(b'static void sd_reset_controller(')
            if reset >= 0:
                prefix += data[reset:data.index(b'\n}', reset)+3]
            begin = data.index(b'int sdio_reset(void)')
            (cls.target / 'sd-reset.inc').write_bytes(prefix + data[begin:data.index(b'\n}', begin)+3])
        if cls.fixture in ('discovery', 'cover'):
            harnesses += ['mcu_save_discovery.c', 'test_mcu_save_discovery.py']
            data = (source / 'cdimg.c').read_bytes(); inputs['Saturn/cdimg.c'] = data
            if b'int list_bin_dir(' in data:
                catalog_definitions += b'#define HAS_BIN_DIRECTORY 1\n'
            helper = data.index(b'static int join_path(') if b'static int join_path(' in data else -1
            helpers = data[helper:data.index(b'\n}', helper)+2] if helper >= 0 else b''
            suffix = data.find(b'static int image_suffix(')
            if suffix >= 0: helpers += data[suffix:data.index(b'\n}', suffix)+2]
            close = data.index(b'static int close_tracks(int count)\n{') if b'static int close_tracks(int count)\n{' in data else data.index(b'int unload_disc(')
            catalog = data[data.index(b'int category_current'):close]
            scanner = data[data.index(b'int find_cue_iso('):data.index(b'int load_disc(')]
            (cls.target / 'discovery.inc').write_bytes(catalog_definitions + helpers + catalog + scanner)
            if b'static int game_dir(' in data:
                (cls.target / 'path.inc').write_text('return game_dir(index, out);\n')
            else:
                begin = data.index(b'\n\tif(', data.index(b'int load_disc('))
                end = data.index(b'\tfname = malloc(256);', begin)
                (cls.target / 'path.inc').write_bytes(b'char cat_dir[256];\n' + data[begin:end] + b'memcpy(out,cat_dir,256); return 0;\n')
            begin = module.find(b'static int max_depth;')
            if begin < 0:
                begin = module.index(b'void qsort4(')
            end = module.index(b'char *get_token(', begin)
            (cls.target / 'sort.inc').write_bytes(module[begin:end].replace(b'0x2400a000', b'TEST_SORT_ADDR'))
            path = Path(os.environ.get('SAROO_MENU_BINARY_SOURCE', ROOT / 'Firm_Saturn/main.c'))
            data = path.read_bytes(); inputs['Firm_Saturn/main.c'] = data
            # Select complete functions, not the next unrelated menu callback.
            # Launch-choice declarations now legitimately sit between them.
            binary = b''
            if b'static int load_binary_file(' in data:
                binary += menu_function(data, 'load_binary_file')
            binary += menu_function(data, 'run_binary')
            harnesses += ['test_menu_cdplayer.py']
            if b'static u32 file_capacity(' in data:
                helper = data.index(b'static u32 file_capacity(')
                binary = data[helper:data.index(b'\n}', helper)+2] + b'\n' + binary
            (cls.target / 'binary.inc').write_bytes(binary)
        if cls.fixture == 'cover':
            harnesses += ['mcu_save_cover.c', 'test_mcu_save_cover.py']
            header = (source / 'cdc.h').read_bytes(); inputs['Saturn/cdc.h'] = header
            layout = b'\n'.join(line for line in header.splitlines() if line.startswith(
                (b'#define COVER_INDEX_OFFSET ', b'#define COVER_CACHE_OFFSET ')))
            hash_start = b'#define COVER_TITLE_BYTES ' if b'cover_title_hash(' in module else b'u32 adler32('
            begin = module.index(hash_start)
            adler = module[begin:module.index(b'/******************************************************************************/', begin)]
            code = module[module.index(b'static FIL cover_fp;'):]
            # Keep the old 32-bit physical cache representation on a 64-bit host.
            # This translation changes only addresses, not cache capacity/fields.
            code = re.sub(rb'0x614([0-9a-fA-F]{5})',
                          lambda m: b'(TEST_GFX_BASE + 0x' + m[1] + b')', code)
            code = code.replace(b'return (int)hdr;',
                                b'return (int)(0x614f0000 + (hdr - cover_buf));')
            code = re.sub(rb'\((u16|int)\*\)\(chdr\+(0x[0-9a-f]+)\)',
                          rb'(\1*)(TEST_GFX_BASE + (u32)chdr - 0x61400000 + \2)', code)
            if b'void cover_reset(void)' not in code:
                code += b'\nvoid cover_reset(void) {}\n'
            start = module.index(b'static int save_io(')
            helper = module[start:module.index(b'\n}', start) + 2] + b'\n'
            cover_io = (file_buffer_source(module) + helper).replace(b'file_buffer_io', b'cover_buffer_io')
            (cls.target / 'cover.inc').write_bytes(layout + b'\n' + adler + cover_io + code)
            path = Path(os.environ.get('SAROO_COVER_MENU_SOURCE', ROOT / 'Firm_Saturn/main.c'))
            data = path.read_bytes(); inputs['Firm_Saturn/main.c'] = data
            begin = data.index(b'static int last_w, last_h, last_f;')
            code = data[begin:data.index(b'static void change_cover_layer(', begin)]
            code = re.sub(rb'0x224([0-9a-fA-F]{5})',
                          lambda m: b'(TEST_GFX_BASE + 0x' + m[1] + b')', code)
            (cls.target / 'cover-display.inc').write_bytes(code)
        if cls.fixture in ('disc', 'cue', 'header') and (source / 'sector_overlay_media.c').exists():
            for name in ('sector_overlay.h', 'sector_overlay.c', 'sector_overlay_media.c'):
                data = (source / name).read_bytes()
                (cls.target / name).write_bytes(data)
                inputs['Saturn/' + name] = data
        if cls.fixture in ('cue', 'header'):
            harnesses += ['mcu_save_cue.c', 'test_mcu_save_cue.py', 'cdc_reply_source.py']
            if getattr(cls, 'overlay_fixture', False):
                harnesses += ['sector_overlay_mount.c', 'test_sector_overlay_mount.py']
                data = (cls.target / 'sector_overlay_media.c').read_bytes()
                code = data[data.index(b'void sector_overlay_reset_handoff('):]
                (cls.target / 'overlay-media.inc').write_bytes(code.replace(b'0x24002000', b'TEST_SCRATCH_ADDR'))
            if cls.fixture == 'header':
                harnesses += ['mcu_save_header.c', 'test_mcu_save_header.py']
            data = (source / 'cdimg.c').read_bytes(); inputs['Saturn/cdimg.c'] = data
            begin = data.index(b'static int join_path(')
            code = data[begin:data.index(b'int category_current')]
            close = data.index(b'static int close_tracks(int count)\n{') if b'static int close_tracks(int count)\n{' in data else data.index(b'int unload_disc(')
            code += data[close:data.index(b'int find_cue_iso(')]
            for old, new in ((b'0x24002000', b'TEST_SCRATCH_ADDR'), (b'0x2400b000', b'TEST_CUE_ADDR'),
                             (b'0x2400a200', b'TEST_FULL_PATH'), (b'0x2400a000', b'TEST_DIR_PATH')):
                code = code.replace(old, new)
            (cls.target / 'cue.inc').write_bytes(invalidate_directory + code)
            begin = data.index(b'static int game_dir(')
            overlay = re.search(rb'^#define SD_OVERLAY_REQUEST .+$', header, re.M)
            (cls.target / 'load.inc').write_bytes(catalog_definitions + (overlay[0] + b'\n' if overlay else b'') + data[begin:data.index(b'int get_disc_ip(', begin)])
            (cls.target / 'preview.inc').write_bytes(data[data.index(b'int get_disc_ip('):])
            begin = main.index(b'void init_toc('); end = main.index(b'u32 track_to_fad(', begin)
            (cls.target / 'toc.inc').write_bytes(bswap_source(header, main) + main[begin:end])
            begin = module.index(b'char *get_token('); end = module.index(b'\n}', module.index(b'char *get_line(', begin)) + 3
            (cls.target / 'token.inc').write_bytes(module[begin:end])
            if getattr(cls, 'reader_fixture', False):
                def function(signature):
                    start = main.index(signature)
                    return main[start:main.index(b'\n}', start)+2]+b'\n'
                code = b''.join(function(signature) for signature in (
                    b'TRACK_INFO *get_track_info(', b'u32 track_to_fad(', b'int fad_to_track('))
                start = main.index(b'static u8 reorder[')
                code += main[start:main.index(b'int get_sector(', start)]
                code += function(b'int get_sector(')
                if cls.c_source == 'cue_subcode.c' and b'static void publish_subrw(' in main:
                    code += b'#define HAS_SUBRW_PUBLISHER 1\n' + function(b'static void publish_subrw(')
                (cls.target / 'reader.inc').write_bytes(code)
                harnesses += [cls.c_source, getattr(cls, 'test_source', 'test_cue_geometry.py')]
        harnesses += list(getattr(cls, 'extra_harnesses', ()))
        for name in harnesses:
            data = (ROOT / 'tests' / name).read_bytes()
            (cls.target / name).write_bytes(data); inputs['tests/' + name] = data
        fatfs = cls.target / 'FatFS'; fatfs.mkdir()
        fatfs_source = Path(os.environ.get('SAROO_FATFS_DIR', ROOT / 'Firm_MCU/FatFS'))
        for name in ('ff.c', 'ff.h', 'ffconf.h', 'ffunicode.c', 'diskio.h'):
            data = (fatfs_source / name).read_bytes()
            if name == 'ffconf.h' and cls.fixture in ('extents', 'reopen', 'owner'):
                inputs['FatFS-production/ffconf.h'] = data
                before = b'#define FF_USE_MKFS\t\t0'
                assert data.count(before) == 1
                data = data.replace(before, b'#define FF_USE_MKFS\t\t1')
            (fatfs / name).write_bytes(data); inputs['FatFS/' + name] = data
        for name,data in inputs.items():
            target = cls.target / 'inputs' / name; target.parent.mkdir(parents=True, exist_ok=True); target.write_bytes(data)
        (cls.target / 'inputs.json').write_text(json.dumps(
            {name: hashlib.sha256(data).hexdigest() for name, data in inputs.items()}, indent=2)+'\n')
        cls.binary = cls.target / cls.fixture
        flags = ['-O2'] if os.environ.get('SAROO_FIRMWARE_SAVE_PROFILE') == 'release' else [
            '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
        if cls.fixture in ('api', 'disc', 'discovery', 'cover'):
            flags += ['-Wno-int-to-pointer-cast', '-Wno-pointer-to-int-cast', '-fno-strict-aliasing']
        if getattr(cls, 'generic_formats', False):
            flags.append('-DSAROO_FAT32_ONLY=0')
        args = [os.environ.get('CC', 'cc'), '-std=gnu11', '-g', *flags, '-pthread',
                '-I', str(cls.target), '-I', str(fatfs), str(cls.target / getattr(cls, 'c_source', 'mcu_save_'+cls.fixture+'.c')),
                str(fatfs / 'ff.c'), str(fatfs / 'ffunicode.c'), '-o', str(cls.binary)]
        core = cls.target / 'sector_overlay.c'
        if core.exists():
            args.insert(-2, str(core))
        result = subprocess.run(args, capture_output=True)
        (cls.target / 'compile.log').write_bytes(result.stdout + result.stderr)
        result.check_returncode()

    @classmethod
    def tearDownClass(cls):
        (cls.target / 'results.json').write_text(json.dumps(cls.results, indent=2)+'\n')

    def run_case(self, arguments, sectors=131072):
        with tempfile.TemporaryDirectory(dir=self.target) as tmp:
            card = Path(tmp) / 'card.img'; make_fat32(card, sectors)
            result = subprocess.run([str(self.binary), str(card), *map(str, arguments)],
                                    capture_output=True, timeout=getattr(self, 'timeout', 20),
                                    env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1',
                                         'ASAN_OPTIONS': 'detect_leaks=0'})
            record = dict(arguments=arguments, returncode=result.returncode,
                          stdout=result.stdout.decode(errors='replace'), stderr=result.stderr.decode(errors='replace'))
            self.results.append(record)
            with (self.target / 'cases.log').open('ab') as log:
                log.write((json.dumps(record)+'\n').encode())
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertNotIn(b'runtime error:', result.stderr)
            return result.stdout.decode(errors='replace')
