"""Check tracked text and relative inline links without network access."""
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parents[1]


def paths():
    if (ROOT / ".git").exists():
        files = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
        return [ROOT / name for name in files.decode("utf-8").split("\0") if name]
    # Exported source trees have no Git index. Avoid build and sibling directories.
    return [*ROOT.glob("*.md"), *ROOT.glob("docs/*.md"), *ROOT.glob("design/*.md"),
            *ROOT.glob("Game/*.md"), *ROOT.glob("Game/Source/**/*.*")]


def check():
    tracked = paths()
    known = set(tracked)
    for path in tracked:
        if path.suffix == ".png":
            continue
        name = path.relative_to(ROOT)
        data = path.read_bytes()
        if path.suffix.lower() not in {".bat", ".cmd"} and b"\r" in data:
            yield f"{name} expected LF endings"
        for number, line in enumerate(data.decode("utf-8-sig").splitlines(), 1):
            if line.rstrip(" \t") != line:
                yield f"{name}:{number} trailing whitespace"
            if path.suffix != ".md":
                continue
            for link in re.findall(r"\[[^\]]*\]\(([^()\s]+)\)", line):
                url = urlsplit(link)
                if url.scheme or url.netloc or not url.path:
                    continue
                target = (path.parent / unquote(url.path)).resolve()
                if not target.is_relative_to(ROOT) or not target.exists():
                    yield f"{name}:{number} missing local target {link}"
                elif (ROOT / ".git").exists() and target.is_file() and target not in known:
                    yield f"{name}:{number} untracked local target {link}"


if __name__ == "__main__":
    errors = list(check())
    if errors:
        raise SystemExit("\n".join(errors))
