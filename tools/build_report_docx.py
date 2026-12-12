"""Builds docs/Asteroids_Software_Design_Patterns_Report.docx from the Markdown report.

1. Renders every ```mermaid block to a PNG under docs/diagrams (needs the Mermaid CLI:
   set MMDC to the path of mmdc, or install it with: npm install @mermaid-js/mermaid-cli).
2. Converts the Markdown (headings, paragraphs, lists, tables, code, images) to Word.

Usage: python tools/build_report_docx.py
"""
import os
import re
import subprocess
import sys

from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Inches, Pt, RGBColor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs")
SRC = os.path.join(DOCS, "Asteroids_Software_Design_Patterns_Report.md")
OUT = os.path.join(DOCS, "Asteroids_Software_Design_Patterns_Report.docx")
DIAGRAMS = os.path.join(DOCS, "diagrams")
MMDC = os.environ.get("MMDC", os.path.join(os.environ.get("TEMP", ""), "mmdc", "node_modules", ".bin", "mmdc.cmd"))


def render_mermaid(markdown):
    """Replaces each mermaid block with a Markdown image reference to a rendered PNG."""
    os.makedirs(DIAGRAMS, exist_ok=True)
    counter = [0]

    def repl(match):
        counter[0] += 1
        name = f"uml-{counter[0]:02d}"
        mmd = os.path.join(DIAGRAMS, name + ".mmd")
        png = os.path.join(DIAGRAMS, name + ".png")
        with open(mmd, "w", encoding="utf-8") as f:
            f.write(match.group(1))
        if not os.path.exists(png) or os.path.getmtime(png) < os.path.getmtime(mmd):
            subprocess.run([MMDC, "-i", mmd, "-o", png, "-b", "white", "-s", "2"], check=True, shell=True)
        caption = f"Figure: UML {'sequence' if 'sequenceDiagram' in match.group(1) else 'class'} diagram ({name})"
        return f"![{caption}](diagrams/{name}.png)"

    return re.sub(r"```mermaid\n(.*?)```", repl, markdown, flags=re.S)


def shade(cell, hex_color):
    tc_pr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), hex_color)
    tc_pr.append(shd)


def add_inline(paragraph, text):
    """Adds text with **bold** and `code` spans."""
    for part in re.split(r"(\*\*[^*]+\*\*|`[^`]+`)", text):
        if not part:
            continue
        if part.startswith("**") and part.endswith("**"):
            run = paragraph.add_run(part[2:-2])
            run.bold = True
        elif part.startswith("`") and part.endswith("`"):
            run = paragraph.add_run(part[1:-1])
            run.font.name = "Consolas"
            run.font.size = Pt(9)
        else:
            paragraph.add_run(part)


def add_table(doc, rows):
    header = [c.strip() for c in rows[0].strip().strip("|").split("|")]
    body = []
    for r in rows[2:]:
        body.append([c.strip() for c in r.strip().strip("|").split("|")])
    table = doc.add_table(rows=1, cols=len(header))
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    for i, h in enumerate(header):
        cell = table.rows[0].cells[i]
        cell.text = ""
        add_inline(cell.paragraphs[0], h)
        for run in cell.paragraphs[0].runs:
            run.bold = True
            run.font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
        shade(cell, "1F4E79")
    for row in body:
        cells = table.add_row().cells
        for i, value in enumerate(row[: len(header)]):
            cells[i].text = ""
            add_inline(cells[i].paragraphs[0], value)
            for p in cells[i].paragraphs:
                for run in p.runs:
                    run.font.size = Pt(9)
    doc.add_paragraph()


def cover(doc, title_lines, team_rows):
    for _ in range(4):
        doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = p.add_run(title_lines[0].lstrip("# ").strip())
    run.bold = True
    run.font.size = Pt(26)
    run.font.color.rgb = RGBColor(0x1F, 0x4E, 0x79)
    for line in title_lines[1:]:
        line = line.strip()
        if not line:
            continue
        p = doc.add_paragraph()
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        add_inline(p, line)
    doc.add_paragraph()
    table = doc.add_table(rows=1, cols=2)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.rows[0].cells[0].text = "Team member"
    table.rows[0].cells[1].text = "Student ID"
    for cell in table.rows[0].cells:
        shade(cell, "1F4E79")
        for run in cell.paragraphs[0].runs:
            run.bold = True
            run.font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
    for name, sid in team_rows:
        cells = table.add_row().cells
        cells[0].text = name
        cells[1].text = sid
    doc.add_page_break()


def build():
    with open(SRC, encoding="utf-8") as f:
        markdown = f.read()
    markdown = render_mermaid(markdown)
    lines = markdown.splitlines()

    doc = Document()
    style = doc.styles["Normal"]
    style.font.name = "Calibri"
    style.font.size = Pt(10.5)
    for section in doc.sections:
        section.left_margin = section.right_margin = Inches(0.9)
        section.top_margin = section.bottom_margin = Inches(0.8)

    # Cover page: the title block before the first "## " heading.
    first_h2 = next(i for i, l in enumerate(lines) if l.startswith("## "))
    team = [(m.group(1), m.group(2)) for m in
            (re.match(r"\| (.+?) \| (\d+) \|", l) for l in lines[:first_h2]) if m]
    title_block = [l for l in lines[:first_h2] if l.startswith("# ") or l.startswith("**")]
    cover(doc, [lines[0]] + title_block[1:], team)

    i = first_h2
    while i < len(lines):
        line = lines[i]
        if line.startswith("```"):
            i += 1
            code = []
            while i < len(lines) and not lines[i].startswith("```"):
                code.append(lines[i])
                i += 1
            p = doc.add_paragraph()
            run = p.add_run("\n".join(code))
            run.font.name = "Consolas"
            run.font.size = Pt(8.5)
            i += 1
            continue
        if line.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append(lines[i])
                i += 1
            add_table(doc, rows)
            continue
        m = re.match(r"!\[(.*?)\]\((.*?)\)", line.strip())
        if m:
            path = os.path.join(DOCS, m.group(2))
            if os.path.exists(path):
                doc.add_picture(path, width=Inches(6.2))
                doc.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
            cap = doc.add_paragraph()
            cap.alignment = WD_ALIGN_PARAGRAPH.CENTER
            add_inline(cap, "*" + m.group(1) + "*" if not m.group(1).startswith("Figure") else m.group(1))
            i += 1
            continue
        if line.startswith("# "):
            doc.add_heading(line[2:].strip(), level=1)
        elif line.startswith("## "):
            if re.match(r"## 1\. ", line):
                doc.add_page_break()
            doc.add_heading(line[3:].strip(), level=1)
        elif line.startswith("### "):
            doc.add_heading(line[4:].strip(), level=2)
        elif line.startswith("#### "):
            doc.add_heading(line[5:].strip(), level=3)
        elif line.strip() == "---" or not line.strip():
            pass
        elif re.match(r"^\s*- ", line):
            p = doc.add_paragraph(style="List Bullet")
            add_inline(p, re.sub(r"^\s*- ", "", line))
        elif re.match(r"^\d+\. ", line):
            p = doc.add_paragraph(style="List Number")
            add_inline(p, re.sub(r"^\d+\. ", "", line))
        else:
            p = doc.add_paragraph()
            add_inline(p, line)
        i += 1

    # Footer with page numbers.
    footer = doc.sections[0].footer.paragraphs[0]
    footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
    run = footer.add_run("ASTEROIDS - Software Design Patterns - page ")
    run.font.size = Pt(8)
    field = OxmlElement("w:fldSimple")
    field.set(qn("w:instr"), "PAGE")
    footer._p.append(field)

    doc.save(OUT)
    print("wrote", OUT)


if __name__ == "__main__":
    try:
        build()
    except subprocess.CalledProcessError as e:
        print("diagram rendering failed:", e, file=sys.stderr)
        sys.exit(1)
