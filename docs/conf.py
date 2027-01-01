# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima
"""Sphinx configuration of the ph-tracy_rp2350 documentation (built on Read the Docs).

The documentation has two sources, and this file prepares both before Sphinx reads the pages:

* The Markdown documents of the repository (``README.md`` and ``hardware/*.md``)
  are copied into ``docs/_generated`` together with the drawings and files they link to, keeping
  their relative places, so that their links and images work unchanged.
* The reference of the two programs is generated from the comments in ``main.c`` and
  ``ph_test.c``: Doxygen writes XML into ``docs/_doxygen``, and Breathe shows it.

Build locally (Doxygen must be installed and on the path)::

    python -m pip install -r docs/requirements.txt
    python -m sphinx -b html docs docs/_build/html
"""
import re
import shutil
import subprocess
from pathlib import Path

DOCS = Path(__file__).resolve().parent
ROOT = DOCS.parent
GENERATED = DOCS / "_generated"
DOXYGEN = DOCS / "_doxygen"

project = "ph-tracy_rp2350"
author = "Kazuhiko Sugimoto, Ichiro Terashima"
copyright = "2026-2027, Kazuhiko Sugimoto, Ichiro Terashima"
# The version is the one the firmware prints (FW_VERSION in main.c).
version = release = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', (ROOT / "main.c").read_text(encoding="utf-8")).group(1)

extensions = ["myst_parser", "breathe"]
myst_heading_anchors = 3
exclude_patterns = ["_build", "_doxygen"]
html_theme = "furo"
html_title = f"ph-tracy_rp2350 {release}"

#: The programs documented from their source: Doxygen project name -> source file.
PROGRAMS = {"ph_logger": "main.c", "ph_test": "ph_test.c"}
breathe_projects = {name: str(DOXYGEN / name / "xml") for name in PROGRAMS}
breathe_default_project = "ph_logger"
breathe_domain_by_extension = {"c": "c"}
breathe_default_members = ("members", "undoc-members")

DOXYFILE = """
PROJECT_NAME           = {name}
INPUT                  = {source}
OUTPUT_DIRECTORY       = {out}
GENERATE_XML           = YES
GENERATE_HTML          = NO
GENERATE_LATEX         = NO
OPTIMIZE_OUTPUT_FOR_C  = YES
EXTRACT_ALL            = YES
EXTRACT_STATIC         = YES
EXTRACT_ANON_NSPACES   = YES
MARKDOWN_SUPPORT       = YES
ENABLE_PREPROCESSING   = YES
MACRO_EXPANSION        = YES
EXPAND_ONLY_PREDEF     = YES
PREDEFINED             = "_Static_assert(x,y)="
QUIET                  = YES
WARN_IF_UNDOCUMENTED   = NO
"""


def copy_documents():
    """Copy the Markdown documents and the files they link to into ``docs/_generated``.

    The relative places are kept (``hardware/design_notes.md`` becomes
    ``_generated/hardware/design_notes.md``), so links between the documents and their
    images need no change. A link to a folder cannot be a page, so it is written as
    plain text.
    """
    if GENERATED.exists():
        shutil.rmtree(GENERATED)
    folder_link = re.compile(r"\[(`[^`\]]+`)\]\([^)\s]*/\)")
    for src in [ROOT / "README.md", ROOT / "LICENSE", ROOT / "CITATION.cff", *sorted((ROOT / "hardware").glob("*.*")),
                *sorted((ROOT / "hardware" / "kicad").glob("*.kicad_*")), *sorted((ROOT / "usage").glob("*.*"))]:
        if not src.is_file():
            continue
        dst = GENERATED / src.relative_to(ROOT)
        dst.parent.mkdir(parents=True, exist_ok=True)
        if src.suffix == ".md":
            dst.write_text(folder_link.sub(r"\1", src.read_text(encoding="utf-8")), encoding="utf-8")
        else:
            shutil.copyfile(src, dst)


def run_doxygen():
    """Run Doxygen once for each program, writing XML for Breathe into ``docs/_doxygen``."""
    exe = shutil.which("doxygen")
    if not exe:
        raise RuntimeError("Doxygen was not found. Install it (for example: sudo apt install doxygen) "
                           "and build the documentation again.")
    for name, source in PROGRAMS.items():
        out = DOXYGEN / name
        out.mkdir(parents=True, exist_ok=True)
        config = DOXYFILE.format(name=name, source=(ROOT / source).as_posix(), out=out.as_posix())
        subprocess.run([exe, "-"], input=config, text=True, check=True, cwd=str(DOCS))


copy_documents()
run_doxygen()
