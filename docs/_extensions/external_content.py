"""Sync repository samples/**/*.rst into the Sphinx source tree at build time."""

import filecmp
import os
import re
import shutil
import tempfile
from pathlib import Path
from typing import Any

from sphinx.application import Sphinx

__version__ = "0.1.0"
DEFAULT_DIRECTIVES = ("figure", "image", "include", "literalinclude")


def adjust_includes(fname, basepath, directives, encoding, dstpath=None):
    if fname.suffix != ".rst":
        return
    dstpath = dstpath or fname.parent

    def _adjust(m):
        directive, fpath = m.groups()
        if fpath.startswith("/"):
            fpath_adj = fpath
        else:
            fpath_adj = Path(os.path.relpath(basepath / fpath, dstpath)).as_posix()
        return f".. {directive}:: {fpath_adj}"

    with open(fname, "r+", encoding=encoding) as f:
        content_adj, modified = re.subn(
            r"\.\. (" + "|".join(directives) + r")::\s*([^`\n]+)",
            _adjust,
            f.read(),
        )
        if modified:
            f.seek(0)
            f.write(content_adj)
            f.truncate()


def _remove_srcdir_paths(srcdir: Path, relative_paths: list[str]) -> None:
    for rel in relative_paths:
        target = srcdir / rel
        if target.is_dir():
            shutil.rmtree(target)
        elif target.is_file():
            target.unlink()


def cleanup_ephemeral_contents(app, exc) -> None:
    if exc is not None:
        return
    paths = getattr(app.config, "external_content_ephemeral_paths", [])
    if paths:
        _remove_srcdir_paths(Path(app.srcdir).resolve(), paths)


def _orphan_candidates(srcdir: Path, sync_roots: list[str]) -> set[Path]:
    """Files under sync_roots that may be removed when no longer in the external source."""
    orphans: set[Path] = set()
    for rel in sync_roots:
        root = srcdir / rel
        if root.is_dir():
            orphans.update(f for f in root.glob("**/*") if not f.is_dir())
        elif root.is_file():
            orphans.add(root)
    return orphans


def sync_contents(app):
    srcdir = Path(app.srcdir).resolve()
    ephemeral = getattr(app.config, "external_content_ephemeral_paths", [])
    if ephemeral:
        _remove_srcdir_paths(srcdir, ephemeral)

    sync_roots = list(getattr(app.config, "external_content_sync_roots", []))
    to_delete = _orphan_candidates(srcdir, sync_roots) if sync_roots else set()
    to_keep = {
        f
        for pattern in app.config.external_content_keep
        for f in srcdir.glob(pattern)
        if not f.is_dir()
    }

    to_copy: list[tuple[Path, Path]] = []

    def _pattern_excludes(path: Path) -> bool:
        return path.match(".#*") or path.match("*~")

    for prefix_src, glob in app.config.external_content_contents:
        for src in prefix_src.glob(glob):
            if src.is_dir():
                to_copy.extend(
                    (f, prefix_src)
                    for f in src.glob("**/*")
                    if not f.is_dir() and not _pattern_excludes(f)
                )
            elif not _pattern_excludes(src):
                to_copy.append((src, prefix_src))

    for src, prefix_src in to_copy:
        dst = (srcdir / src.relative_to(prefix_src)).resolve()
        to_delete.discard(dst)
        dst.parent.mkdir(parents=True, exist_ok=True)
        if not dst.exists():
            shutil.copy(src, dst)
            adjust_includes(
                dst,
                src.parent,
                app.config.external_content_directives,
                app.config.source_encoding,
            )
        elif src.stat().st_mtime > dst.stat().st_mtime:
            with tempfile.TemporaryDirectory() as td:
                src_adjusted = Path(td) / src.name
                shutil.copy(src, src_adjusted)
                adjust_includes(
                    src_adjusted,
                    src.parent,
                    app.config.external_content_directives,
                    app.config.source_encoding,
                    dstpath=dst.parent,
                )
                if not filecmp.cmp(src_adjusted, dst):
                    dst.unlink()
                    shutil.move(os.fspath(src_adjusted), os.fspath(dst))

    for path in to_delete - to_keep:
        path.unlink()


def setup(app):
    app.add_config_value("external_content_contents", [], "env")
    app.add_config_value("external_content_directives", DEFAULT_DIRECTIVES, "env")
    app.add_config_value("external_content_keep", [], "")
    app.add_config_value("external_content_sync_roots", [], "env")
    app.add_config_value("external_content_ephemeral_paths", [], "env")
    app.connect("builder-inited", sync_contents)
    app.connect("build-finished", cleanup_ephemeral_contents)
    return {"version": __version__, "parallel_read_safe": True, "parallel_write_safe": True}
