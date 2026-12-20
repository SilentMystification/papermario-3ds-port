"""KITPIN: bench.kit_checkout writes the kit of the gitlink commit, not the kit working tree of the repo.

Run: python 3ds/tools/test_kitpin.py    (stdlib plus git). Prints "kitpin cases 4 bad <b>"; exit 1 when b > 0.
Case 1: the kit working tree of the superproject is at another kit commit than the gitlink. The scratch kit must hold the gitlink's bytes.
Case 2: a commit without a kit gitlink writes no kit files.
Case 3: two calls for the same commit give equal files (the cold build path is deterministic on this check).
Case 4: a worktree of the superproject, with GIT_DIR set to its git dir: the kit still comes from the common git dir.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bench  # noqa: E402

GIT = ["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "protocol.file.allow=always"]


def git(cwd, *a):
    return subprocess.run(GIT + list(a), cwd=cwd, capture_output=True, text=True, check=True).stdout.strip()


def tree_bytes(root):
    return {p.relative_to(root).as_posix(): p.read_bytes() for p in sorted(root.rglob("*")) if p.is_file() and ".git" not in p.parts}


def make_repos(tmp):
    kit = tmp / "kit"
    kit.mkdir()
    git(kit, "init", "-q")
    (kit / "r.c").write_text("int one;\n", encoding="utf-8")
    git(kit, "add", "r.c")
    git(kit, "commit", "-qm", "k1")
    k1 = git(kit, "rev-parse", "HEAD")
    (kit / "r.c").write_text("int two;\n", encoding="utf-8")
    git(kit, "commit", "-qam", "k2")
    k2 = git(kit, "rev-parse", "HEAD")
    sup = tmp / "main"
    sup.mkdir()
    git(sup, "init", "-q")
    (sup / "a.txt").write_text("a\n", encoding="utf-8")
    git(sup, "add", "a.txt")
    git(sup, "commit", "-qm", "m0")
    no_kit = git(sup, "rev-parse", "HEAD")
    git(sup, "submodule", "add", "-q", str(kit), "libs/ctr-devkit")
    git(sup, "-C", "libs/ctr-devkit", "checkout", "-q", k1)
    git(sup, "add", "-A")
    git(sup, "commit", "-qm", "m1")
    with_kit = git(sup, "rev-parse", "HEAD")
    # the working tree of the kit (a worktree's own checkout) is at k2, the gitlink is k1
    git(sup / "libs" / "ctr-devkit", "checkout", "-q", k2)
    return sup, with_kit, no_kit, k1


def case_pinned(tmp, sup, with_kit, k1):
    scratch = tmp / "scratch1"
    scratch.mkdir()
    bench.kit_checkout(with_kit, scratch, repo=sup)
    got = (scratch / "libs" / "ctr-devkit" / "r.c").read_text(encoding="utf-8")
    return got == "int one;\n" and not (scratch / "libs" / "ctr-devkit" / ".git").exists()


def case_nokit(tmp, sup, no_kit):
    scratch = tmp / "scratch2"
    scratch.mkdir()
    kc = bench.kit_checkout(no_kit, scratch, repo=sup)
    return kc is None and not (scratch / "libs" / "ctr-devkit" / "r.c").exists()


def case_repeat(tmp, sup, with_kit):
    outs = []
    for i in range(2):
        scratch = tmp / ("scratch3_%d" % i)
        scratch.mkdir()
        bench.kit_checkout(with_kit, scratch, repo=sup)
        outs.append(tree_bytes(scratch / "libs" / "ctr-devkit"))
    return outs[0] == outs[1] and outs[0].get("r.c") == b"int one;\n"


def case_worktree(tmp, sup, with_kit):
    """A worktree run with GIT_DIR set (the postmerge lane): the kit modules are under the common git dir, not the worktree's."""
    wt = tmp / "wt"
    git(sup, "worktree", "add", "-q", "--detach", str(wt), with_kit)
    gd = git(wt, "rev-parse", "--absolute-git-dir")
    scratch = tmp / "scratch4"
    scratch.mkdir()
    old = os.environ.get("GIT_DIR")
    os.environ["GIT_DIR"] = gd
    try:
        bench.kit_checkout(with_kit, scratch, repo=wt)
    finally:
        if old is None:
            os.environ.pop("GIT_DIR", None)
        else:
            os.environ["GIT_DIR"] = old
    return (scratch / "libs" / "ctr-devkit" / "r.c").read_text(encoding="utf-8") == "int one;\n"


def main():
    bad = 0
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        sup, with_kit, no_kit, k1 = make_repos(tmp)
        cases = [("pinned", lambda: case_pinned(tmp, sup, with_kit, k1)),
                 ("nokit", lambda: case_nokit(tmp, sup, no_kit)),
                 ("repeat", lambda: case_repeat(tmp, sup, with_kit)),
                 ("worktree", lambda: case_worktree(tmp, sup, with_kit))]
        for name, fn in cases:
            try:
                ok = fn()
            except Exception as e:  # a raise is a failed case, not a crash of the test
                print("kitpin raise %s: %s" % (name, e))
                ok = False
            if not ok:
                bad += 1
                print("kitpin FAIL %s" % name)
    print("kitpin cases %d bad %d" % (len(cases), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
