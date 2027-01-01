#!/usr/bin/env python3
"""Checks the links between the Markdown files of this repository: the file exists, and so does the section.

Usage: check_links.py [<file.md>...]

Without files it checks all *.md below docs/, CLAUDE.md and Building.md. It prints `file:line: target` for each broken
link. Sections get their anchors by GitHub's rule. A path that begins with / starts at the top of the repository.

Exit status: 1 if a link is broken.

Limits: links with a scheme (https:) are not checked, nor is code. HTML links (<a href>) and code blocks that are only
indented are not recognised. An anchor in a file that isn't Markdown is not checked. On macOS and Windows a wrong case
in a file name is not noticed.
"""
import html
import re
import sys
from collections import Counter
from functools import cache
from pathlib import Path
from urllib.parse import unquote

REPO = Path(__file__).resolve().parents[1]

FENCE = re.compile(r"[\s>]*(?:(?:[-*+]|\d+[.)])\s+)*(`{3,}(?!.*`)|~{3,})")
CODE = re.compile(r"(?<![`\\])(`+)(?!`)((?:(?!\n[ \t]*\n).)+?)(?<!`)\1(?!`)", re.DOTALL)
COMMENT = re.compile(r"<!--.*?-->", re.DOTALL)
TITLE = r"""(?:\s+(?:"[^"]*"|'[^']*'|\([^)]*\)))?"""
LINK = re.compile(r"(?<!\\)\]\(\s*(<[^>\n]*>|(?:[^\s()]|\([^\s()]*\))+)" + TITLE + r"\s*\)")
REFERENCE = re.compile(r"^ {0,3}\[[^]^][^]]*\]:\s*(<[^>\n]*>|\S+)" + TITLE + r"[ \t]*$", re.MULTILINE)
HEADING = re.compile(r"^ {0,3}#{1,6}[ \t]+(.*?)(?:[ \t]+#+)?[ \t]*$|^ {0,3}(\S.*)\n {0,3}(?:=+|-+)[ \t]*$",
                     re.MULTILINE)
EXPLICIT = re.compile(r"""<[a-zA-Z][^>]*\s(?:id|name)\s*=\s*["']?([^"'\s>]+)""")


def blank(match):
    """Spaces instead of the text, so that offsets and lines stay."""
    return re.sub(r"[^\n]", " ", match[0])


@cache
def read(path):
    """The text without fenced code and comments."""
    lines, fence = [], None
    for line in path.read_text(encoding="utf-8-sig").split("\n"):
        match = FENCE.match(line)
        if fence:
            if match and match[1].startswith(fence) and not line[match.end():].strip():
                fence = None
            line = ""
        elif match:
            fence, line = match[1], ""
        lines.append(line)
    return COMMENT.sub(blank, "\n".join(lines))


def anchor(heading):
    """GitHub's rule, for the text as it is shown: code as it is, the rest without its markup."""
    shown, end = "", 0
    for code in [*CODE.finditer(heading), None]:
        text = heading[end:code.start() if code else None]
        text = re.sub(r"!\[[^]]*\]\([^)]*\)|</?[a-zA-Z][^>]*>", "", text)
        text = re.sub(r"(?<![\w\\])(_+)(?=\S)(.+?)(?<=\S)\1(?!\w)", r"\2", text)
        shown += html.unescape(text)
        if code:
            shown += code[2]
            end = code.end()
    shown = re.sub(r"\[([^]]*)\]\([^)]*\)", r"\1", shown)
    return re.sub(r"[^\w\- ]", "", shown.strip().lower()).replace(" ", "-")


@cache
def anchors(path):
    text = read(path)
    found, seen = set(EXPLICIT.findall(CODE.sub(blank, text))), Counter()
    for match in HEADING.finditer(text):
        name = base = anchor(match[1] if match[2] is None else match[2])
        while name in seen:
            seen[base] += 1
            name = f"{base}-{seen[base]}"
        seen[name] = 0
        found.add(name)
    return found


def is_broken(path, target):
    if re.match(r"[a-zA-Z][a-zA-Z0-9+.-]*:|//", target):
        return False
    name, _, section = target.partition("#")
    name, section = unquote(name), unquote(section)
    file = REPO / name.lstrip("/") if name.startswith("/") else path.parent / name if name else path
    if not file.exists():
        return True
    return bool(section) and file.suffix == ".md" and section not in anchors(file.resolve())


def main():
    paths = [Path(name) for name in sys.argv[1:]]
    if not paths:
        paths = [*sorted((REPO / "docs").rglob("*.md")), REPO / "CLAUDE.md", REPO / "Building.md"]
    broken = 0
    for path in paths:
        text = CODE.sub(blank, read(path.resolve()))
        for match in sorted([*LINK.finditer(text), *REFERENCE.finditer(text)], key=lambda m: m.start(1)):
            target = match[1].strip("<>")
            if is_broken(path.resolve(), target):
                shown = path.resolve()
                shown = shown.relative_to(REPO) if shown.is_relative_to(REPO) else path
                print(f"{shown.as_posix()}:{text.count(chr(10), 0, match.start(1)) + 1}: {target}")
                broken += 1
    return 1 if broken else 0


if __name__ == "__main__":
    sys.exit(main())
