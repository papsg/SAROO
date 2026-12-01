"""Force a two-caller long-name overlap against the selected FatFs source."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class FatFsReentrancyTests(unittest.TestCase):
    def test_bootloader_retains_original_fatfs_profile(self):
        config = ROOT / 'Firm_MCU/FatFS/ffconf.h'
        result = subprocess.run([
            *shlex.split(os.environ.get('CC', 'cc')), '-DBOOT=1', '-fsyntax-only',
            '-include', str(config), '-x', 'c', '-'], input=(
                '#if FF_USE_LFN != 1 || FF_FS_REENTRANT != 0\n'
                '#error BootLoader FatFs profile changed\n#endif\n'),
            capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        project = (ROOT / 'Firm_MCU/ssmaster.uvprojx').read_text()
        app, boot = project.split('<TargetName>BootLoader</TargetName>', 1)
        self.assertIn('<FileName>fatfs_sync.c</FileName>', app)
        self.assertNotIn('<FileName>fatfs_sync.c</FileName>', boot)

    def test_app_lock_preserves_both_lookup_results(self):
        source = Path(os.environ.get('SAROO_FATFS_DIR', ROOT / 'Firm_MCU/FatFS'))
        build = ROOT / 'tests/build/fatfs-reentrancy'
        build.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='case-', dir=build) as d:
            target = Path(d)
            raw = (source / 'ff.c').read_bytes()
            hook = b'\t\t\tres = create_name(dp, &path);\t/* Get a segment name of the path */\n'
            self.assertEqual(raw.count(hook), 1)
            raw = raw.replace(hook, hook +
                              b'\t\t\textern void yield_between_name_and_lookup(void); '
                              b'yield_between_name_and_lookup();\n')
            support = (ROOT / 'tests/fatfs_seek.c').read_bytes()
            old = (
                b'int ff_mutex_create(int vol) { assert(!vol);return pthread_mutex_init(&mutex,NULL)==0; }\n'
                b'void ff_mutex_delete(int vol) { assert(!vol);assert(!pthread_mutex_destroy(&mutex)); }\n'
                b'int ff_mutex_take(int vol) { assert(!vol);return pthread_mutex_lock(&mutex)==0; }\n'
                b'void ff_mutex_give(int vol) { assert(!vol);assert(!pthread_mutex_unlock(&mutex)); }\n'
            )
            new = (
                b'int ff_mutex_create(int vol) { assert(!vol);return pthread_mutex_init(&mutex,NULL)==0; }\n'
                b'void ff_mutex_delete(int vol) { assert(!vol);assert(!pthread_mutex_destroy(&mutex)); }\n'
                b'int ff_mutex_take(int vol) { assert(!vol); int ok=pthread_mutex_lock(&mutex)==0; if(ok) ++lock_depth; return ok; }\n'
                b'void ff_mutex_give(int vol) { assert(!vol && lock_depth); --lock_depth; assert(!pthread_mutex_unlock(&mutex)); if(!lock_depth && pending_nested) { pending_nested=0; run_nested(); } }\n'
            )
            self.assertEqual(support.count(old), 1)
            support = support.replace(old, new)
            config = (source / 'ffconf.h').read_bytes()
            self.assertIn(b'#define FF_USE_LFN\t\tSAROO_LFN_WORKSPACE', config)
            self.assertIn(b'#define FF_FS_REENTRANT\tSAROO_FATFS_MUTEX', config)
            config = config.replace(b'#define FF_USE_MKFS\t\t0', b'#define FF_USE_MKFS\t\t1')

            for reentrant in (False, True):
                folder = target / ('selected' if reentrant else 'old-static')
                folder.mkdir()
                for name in ('ff.h', 'ffunicode.c', 'diskio.h'):
                    (folder / name).write_bytes((source / name).read_bytes())
                (folder / 'ff.c').write_bytes(raw)
                profile = config if reentrant else config.replace(
                    b'#define FF_USE_LFN\t\tSAROO_LFN_WORKSPACE', b'#define FF_USE_LFN\t\t1').replace(
                    b'#define FF_FS_REENTRANT\tSAROO_FATFS_MUTEX', b'#define FF_FS_REENTRANT\t0')
                (folder / 'ffconf.h').write_bytes(profile)
                (folder / 'staged_seek.c').write_bytes(support)
                begin = raw.index(b'if (ifptr ', raw.index(b'FRESULT f_lseek ('))
                end = raw.index(b'{', begin)
                (folder / 'seek.inc').write_bytes(
                    b'if (!ofs) return 0;\n' + raw[begin:end] +
                    b'{ return 1; }\nreturn 0;\n')
                binary = folder / 'fixture'
                flags = ['-O2'] if os.environ.get('SAROO_FATFS_PROFILE') == 'release' else [
                    '-O1', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
                result = subprocess.run([
                    os.environ.get('CC', 'cc'), '-std=gnu11', '-g', *flags, '-pthread',
                    f'-DEXPECT_REENTRANT={int(reentrant)}', '-I', str(folder),
                    str(ROOT / 'tests/fatfs_reentrancy.c'), str(folder / 'ff.c'),
                    str(folder / 'ffunicode.c'), '-o', str(binary)],
                    capture_output=True, text=True, timeout=60)
                self.assertEqual(result.returncode, 0, result.stderr)
                card = folder / 'card.img'
                with card.open('wb') as out:
                    out.truncate(64 * 1024**2)
                try:
                    result = subprocess.run([str(binary), str(card)], capture_output=True,
                                            text=True, timeout=30,
                                            env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'})
                except subprocess.TimeoutExpired as error:
                    self.fail(f'{folder.name} timed out: {error.stderr!r}')
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
