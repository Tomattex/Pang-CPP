"""Regression check: the translated 2.0 (pixpang) against the original 2.0
program run by the Fénix interpreter (pixpang-fxi pixpang.dcb). Both run the
same frames with the same seed (intro, menus, the demos) and their
screenshots must be the same pixels.

    python tools/regresion.py <game folder> [build/bin folder] [--frames 100-6000/100]

The game folder is the one with pixpang.dcb and fpg/, fnt/, ... Neither
program saves anything (--nosave). Exit code 1 if any frame differs.
"""
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))


def run(exe, args, cwd, shots, frames, seed, keys):
    cmd = [exe] + args + ['--window', '--nosave', '--fast', '--seed', str(seed), '--keys', keys,
                          '--shot', os.path.join(shots, 'p_#.png'), '--frames', frames]
    subprocess.run(cmd, cwd=cwd, timeout=900, check=False)
    return {f: os.path.join(shots, f) for f in os.listdir(shots) if f.endswith('.png')}


def digest(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def pixels_differing(a, b):
    try:
        from PIL import Image, ImageChops
    except ImportError:
        return None
    ia, ib = Image.open(a).convert('RGB'), Image.open(b).convert('RGB')
    if ia.size != ib.size:
        return -1
    box = ImageChops.difference(ia, ib).getbbox()
    if not box:
        return 0
    diff = ImageChops.difference(ia, ib).convert('L').point(lambda v: 255 if v else 0)
    return sum(1 for v in diff.tobytes() if v)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('game')
    ap.add_argument('bin', nargs='?', default=os.path.join(HERE, '..', 'build', 'bin'))
    ap.add_argument('--frames', default='100-6000/100')
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--keep', help='folder to keep the screenshots in')
    # Without saved options (--nosave) the game asks for the language first: Enter picks it.
    ap.add_argument('--keys', default='100:28:3')
    a = ap.parse_args()
    game = os.path.abspath(a.game)
    ext = '.exe' if sys.platform == 'win32' else ''
    translated = os.path.abspath(os.path.join(a.bin, 'pixpang' + ext))
    interpreter = os.path.abspath(os.path.join(a.bin, 'pixpang-fxi' + ext))
    with tempfile.TemporaryDirectory() as tmp:
        if a.keep:
            tmp = os.path.abspath(a.keep)
            os.makedirs(tmp, exist_ok=True)
        dirs = [os.path.join(tmp, 'traducido'), os.path.join(tmp, 'interprete')]
        for d in dirs:
            os.mkdir(d)
        # The translated game takes the 16-bit look from video.cfg; the interpreter from its command line.
        colors16 = []
        cfg = os.path.join(game, 'video.cfg')
        if os.path.isfile(cfg) and 'colores16=1' in open(cfg, encoding='latin-1').read():
            colors16 = ['--colores16']
        mine = run(translated, [], game, dirs[0], a.frames, a.seed, a.keys)
        theirs = run(interpreter, [os.path.join(game, 'pixpang.dcb')] + colors16, game, dirs[1], a.frames, a.seed, a.keys)
        frames = sorted(set(mine) | set(theirs))
        bad = 0
        for f in frames:
            if f not in mine or f not in theirs:
                print('%s: solo en %s' % (f, 'el traducido' if f in mine else 'el intérprete'))
                bad += 1
            elif digest(mine[f]) != digest(theirs[f]):
                n = pixels_differing(mine[f], theirs[f])
                print('%s: distinto (%s píxeles)' % (f, '?' if n is None else n))
                bad += 1
        print('%d capturas, %d distintas' % (len(frames), bad))
        return 1 if bad or not frames else 0


if __name__ == '__main__':
    sys.exit(main())
