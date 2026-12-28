"""Check Core or the optional studio repositories without staging or changing the working trees."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
RENDERER = 'Web/src/render'
REPOS = ('.', 'Web', RENDERER, 'Web/circuit', 'Site', 'Duo')


def git(repo, *args):
    return subprocess.check_output(['git', *args], cwd=repo).decode('utf-8').strip()


def verify(root, studio=False):
    required = REPOS if studio else ('.',)
    missing = [name for name in required if not (root / name / '.git').exists()]
    if missing:
        raise RuntimeError('Missing checkout(s): ' + ', '.join(missing) +
                           '. See private-docs/REPOSITORIES.md or omit --studio and --restore for Core only.')
    for name in required:
        repo = root / name
        if Path(git(repo, 'rev-parse', '--show-toplevel')).resolve() != repo.resolve():
            raise RuntimeError(f'Wrong repository at {repo}')
        git(repo, 'fsck', '--no-dangling')
        changes = git(repo, 'status', '--porcelain')
        print(name, git(repo, 'rev-parse', '--short', 'HEAD'), len(changes.splitlines()), 'pending paths')
        if root != ROOT and changes:
            raise RuntimeError(f'Dirty checkout at {repo}')
    for unit in json.loads((root / 'sim/sources.json').read_text(encoding='utf-8')):
        path = root / 'Game/Source/T3Hoops' / unit
        if not path.is_file():
            raise FileNotFoundError(path)


def restore():
    # No Git hardlinks. Remove only the disposable clone tree on exit.
    with tempfile.TemporaryDirectory(prefix='rimbreakers-restore-') as tmp:
        root = Path(tmp) / 'rimbreakers-core'
        for name in REPOS:
            if name == RENDERER:
                # Exercise Live's committed pin, even if the artists have advanced main.
                git(root / 'Web', '-c', 'protocol.file.allow=always', '-c',
                    f'submodule.on-court.url={(ROOT / name).as_posix()}',
                    'submodule', 'update', '--init', '--', 'src/render')
                continue
            git(ROOT / name, 'clone', '--quiet', '--local', '--no-hardlinks', '.', str(root / name))
        verify(root, studio=True)
        for name, folder in [('Web', 'public'), ('Web/circuit', 'art')]:
            repo = root / name
            tree = git(repo, 'ls-tree', '-rz', 'HEAD', '--', folder)
            if not tree:
                raise RuntimeError(f'No tracked assets under {repo / folder}')
            algorithm = git(repo, 'rev-parse', '--show-object-format')
            for entry in tree.rstrip('\0').split('\0'):
                meta, rel = entry.split('\t', 1)
                data = (repo / rel).read_bytes()
                blob = f'blob {len(data)}\0'.encode() + data
                if hashlib.new(algorithm, blob).hexdigest() != meta.split()[2]:
                    raise RuntimeError(f'Checkout changed asset bytes in {rel}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--studio', action='store_true', help='require optional studio products')
    parser.add_argument('--restore', action='store_true', help='also test a disposable checkout including the pinned renderer')
    args = parser.parse_args()
    try:
        verify(ROOT, args.studio or args.restore)
        if args.restore:
            restore()
        elif not args.studio:
            print("Core verified. Optional products skipped. Use --studio in the full workspace.")
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Repository check failed: {error}\n")
