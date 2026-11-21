# SPDX-License-Identifier: Apache-2.0
"""Build searchable Chinese Windows CHM manual (docs + C API reference) for DPCK."""

import argparse
import html
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_HHC = Path(r"C:\Program Files (x86)\HTML Help Workshop\hhc.exe")

CSS = """
body {
  font-family: "Microsoft YaHei", "Segoe UI", Arial, sans-serif;
  font-size: 14px;
  line-height: 1.65;
  color: #1f2937;
  background: #ffffff;
  margin: 0;
  padding: 20px 28px 40px 28px;
}
h1 {
  font-size: 22px;
  color: #0f3d6e;
  border-bottom: 2px solid #0f3d6e;
  padding-bottom: 6px;
  margin-top: 0;
}
h2 {
  font-size: 18px;
  color: #164e87;
  border-bottom: 1px solid #d1d5db;
  padding-bottom: 4px;
  margin-top: 24px;
}
h3 { font-size: 15px; color: #1e3a5f; margin-top: 18px; }
h4 { font-size: 14px; color: #334155; margin-top: 14px; }
a { color: #0b5cab; text-decoration: none; }
a:hover { text-decoration: underline; }
p { margin: 8px 0; }
ul, ol { margin: 8px 0 12px 24px; padding: 0; }
li { margin: 3px 0; }
blockquote {
  margin: 12px 0;
  padding: 8px 14px;
  background: #f0f6fc;
  border-left: 4px solid #0b5cab;
  color: #334155;
}
code {
  font-family: Consolas, "Courier New", monospace;
  font-size: 13px;
  background: #f3f4f6;
  padding: 1px 4px;
  border-radius: 3px;
  color: #991b1b;
}
pre {
  background: #f8fafc;
  border: 1px solid #cbd5e1;
  border-left: 4px solid #3b82f6;
  padding: 10px 14px;
  overflow-x: auto;
  font-family: Consolas, "Courier New", monospace;
  font-size: 12.5px;
  line-height: 1.5;
  color: #0f172a;
}
pre code { background: transparent; padding: 0; color: inherit; }
table {
  border-collapse: collapse;
  width: 100%;
  margin: 12px 0 16px 0;
  font-size: 13px;
}
th, td {
  border: 1px solid #cbd5e1;
  padding: 6px 10px;
  text-align: left;
  vertical-align: top;
}
th {
  background: #e8f1fa;
  color: #0f3d6e;
  font-weight: bold;
}
tr:nth-child(even) td { background: #f8fafc; }
.breadcrumb {
  font-size: 12px;
  color: #64748b;
  margin-bottom: 12px;
  padding-bottom: 6px;
  border-bottom: 1px dashed #cbd5e1;
}
.badge {
  display: inline-block;
  padding: 2px 8px;
  font-size: 12px;
  border-radius: 3px;
  background: #dbeafe;
  color: #1e40af;
  margin-right: 6px;
}
.badge-green { background: #dcfce7; color: #166534; }
.api-sig {
  background: #f1f5f9;
  border: 1px solid #cbd5e1;
  border-left: 4px solid #0f3d6e;
  padding: 8px 12px;
  font-family: Consolas, "Courier New", monospace;
  font-size: 13px;
  margin: 12px 0 6px 0;
  white-space: pre-wrap;
}
.api-doc {
  margin: 0 0 14px 12px;
  font-size: 13.5px;
}
.hero-grid td {
  width: 25%;
  text-align: center;
  background: #f8fafc;
}
.hero-num {
  font-size: 20px;
  font-weight: bold;
  color: #0f3d6e;
  display: block;
}
hr { border: 0; border-top: 1px solid #e2e8f0; margin: 18px 0; }
"""


def chm_safe_title(text):
    """Sanitize titles for GB18030 HHC/HHK (no HTML tags, safe punctuation)."""
    clean = re.sub(r"<[^>]+>", "", text)
    clean = clean.replace("`", "").replace("*", "").strip()
    clean = clean.replace("\u2014", "-").replace("\u2013", "-").replace("\u00b7", " / ")
    return clean


def write_gb_html(path, title, body_html, rel_css="style.css", breadcrumb=""):
    path.parent.mkdir(parents=True, exist_ok=True)
    crumb_html = f'<div class="breadcrumb">{breadcrumb}</div>\n' if breadcrumb else ""
    doc = (
        '<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN">\n'
        "<html>\n<head>\n"
        '<meta http-equiv="Content-Type" content="text/html; charset=gb18030">\n'
        f"<title>{html.escape(title)}</title>\n"
        f'<link rel="stylesheet" type="text/css" href="{rel_css}">\n'
        "</head>\n<body>\n"
        f"{crumb_html}"
        f"{body_html}\n"
        "</body>\n</html>\n"
    )
    path.write_bytes(doc.encode("gb18030", errors="xmlcharrefreplace"))


def _inline_md(text, src_rel, doc_map):
    """Render inline markdown: code spans, links, bold, italic, strike."""
    tokens = []

    def hold(snippet):
        idx = len(tokens)
        tokens.append(snippet)
        return f"\x00T{idx}\x00"

    # Inline code first so contents are never parsed further
    def repl_code(m):
        return hold(f"<code>{html.escape(m.group(1))}</code>")

    text = re.sub(r"`([^`]+)`", repl_code, text)

    # Links [label](target)
    def repl_link(m):
        label = html.escape(m.group(1))
        target = m.group(2).strip()
        if target.startswith(("http://", "https://", "mailto:")):
            return hold(f'<a href="{html.escape(target)}">{label}</a>')
        anchor = ""
        if "#" in target:
            target, anchor = target.split("#", 1)
            anchor = "#" + anchor
        if target.endswith(".md"):
            resolved = (ROOT / src_rel).parent.joinpath(target).resolve()
            try:
                rel_key = resolved.relative_to(ROOT).as_posix()
            except ValueError:
                rel_key = None
            if rel_key and rel_key in doc_map:
                cur_out = Path(doc_map[src_rel])
                dst_out = Path(doc_map[rel_key])
                rel_href = Path(*([".."] * (len(cur_out.parts) - 1))) / dst_out
                return hold(f'<a href="{rel_href.as_posix()}{anchor}">{label}</a>')
        return hold(f"<span>{label}</span>")

    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", repl_link, text)
    text = html.escape(text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"~~([^~]+)~~", r"<del>\1</del>", text)
    text = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"<em>\1</em>", text)

    for idx, snippet in enumerate(tokens):
        text = text.replace(f"\x00T{idx}\x00", snippet)
    return text


def md_to_html(md_text, src_rel, doc_map):
    """Zero-dependency Markdown to HTML converter supporting tables, fences, lists, quotes."""
    lines = md_text.splitlines()
    out = []
    i = 0
    n = len(lines)

    def flush_list(tag, items):
        if items:
            out.append(f"<{tag}>")
            for it in items:
                out.append(f"<li>{_inline_md(it, src_rel, doc_map)}</li>")
            out.append(f"</{tag}>")

    while i < n:
        line = lines[i]
        stripped = line.strip()

        if not stripped:
            i += 1
            continue

        # Fenced code block
        if stripped.startswith("```"):
            code_lines = []
            i += 1
            while i < n and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1
            out.append("<pre><code>" + html.escape("\n".join(code_lines)) + "</code></pre>")
            continue

        # Horizontal rule
        if re.fullmatch(r"[-*_]{3,}", stripped):
            out.append("<hr>")
            i += 1
            continue

        # Headings
        hm = re.match(r"^(#{1,4})\s+(.*)$", stripped)
        if hm:
            lvl = len(hm.group(1))
            out.append(f"<h{lvl}>{_inline_md(hm.group(2).strip(), src_rel, doc_map)}</h{lvl}>")
            i += 1
            continue

        # Blockquote
        if stripped.startswith(">"):
            q_lines = []
            while i < n and lines[i].strip().startswith(">"):
                q_lines.append(re.sub(r"^>\s?", "", lines[i].strip()))
                i += 1
            body = "<br>\n".join(_inline_md(q, src_rel, doc_map) for q in q_lines if q)
            out.append(f"<blockquote>{body}</blockquote>")
            continue

        # Table (header + separator row)
        if "|" in stripped and i + 1 < n and re.match(r"^\|?[\s:\-|\+]+$", lines[i + 1].strip()) and "-" in lines[i + 1]:
            def split_row(row):
                r = row.strip()
                if r.startswith("|"):
                    r = r[1:]
                if r.endswith("|"):
                    r = r[:-1]
                return [c.strip() for c in r.split("|")]

            headers = split_row(lines[i])
            i += 2
            rows = []
            while i < n and "|" in lines[i] and lines[i].strip():
                rows.append(split_row(lines[i]))
                i += 1
            out.append("<table>\n<thead><tr>")
            for h in headers:
                out.append(f"<th>{_inline_md(h, src_rel, doc_map)}</th>")
            out.append("</tr></thead>\n<tbody>")
            for row in rows:
                out.append("<tr>")
                for col in range(len(headers)):
                    cell = row[col] if col < len(row) else ""
                    out.append(f"<td>{_inline_md(cell, src_rel, doc_map)}</td>")
                out.append("</tr>")
            out.append("</tbody></table>")
            continue

        # Unordered list
        if re.match(r"^[-*+]\s+", stripped):
            items = []
            while i < n and re.match(r"^\s*[-*+]\s+", lines[i]):
                item = re.sub(r"^\s*[-*+]\s+", "", lines[i]).strip()
                item = re.sub(r"^\[[ xX]\]\s+", lambda m: ("☑ " if "x" in m.group(0).lower() else "☐ "), item)
                items.append(item)
                i += 1
            flush_list("ul", items)
            continue

        # Ordered list
        if re.match(r"^\d+\.\s+", stripped):
            items = []
            while i < n and re.match(r"^\s*\d+\.\s+", lines[i]):
                items.append(re.sub(r"^\s*\d+\.\s+", "", lines[i]).strip())
                i += 1
            flush_list("ol", items)
            continue

        # Paragraph
        para = []
        while i < n:
            cur = lines[i].strip()
            if not cur or cur.startswith(("```", "#", ">")) or re.fullmatch(r"[-*_]{3,}", cur):
                break
            if re.match(r"^[-*+]\s+", cur) or re.match(r"^\d+\.\s+", cur):
                break
            if "|" in cur and i + 1 < n and "-" in lines[i + 1] and re.match(r"^\|?[\s:\-|\+]+$", lines[i + 1].strip()):
                break
            para.append(cur)
            i += 1
        out.append("<p>" + _inline_md(" ".join(para), src_rel, doc_map) + "</p>")

    return "\n".join(out)


def first_heading(md_text, fallback):
    for line in md_text.splitlines():
        m = re.match(r"^#\s+(.*)$", line.strip())
        if m:
            return chm_safe_title(m.group(1))
    return fallback


def parse_header_api(header_path):
    """Extract Doxygen file brief, macros, structs, and functions from a DPCK C header."""
    text = header_path.read_text(encoding="utf-8")
    rel = header_path.relative_to(ROOT / "include").as_posix()

    brief_m = re.search(r"@brief\s+([^\n*]+)", text)
    file_brief = brief_m.group(1).strip() if brief_m else rel

    # Constants / macros
    defines = []
    for m in re.finditer(r"^(?:\/\*\*\s*([^*]+?)\s*\*\/\s*\n)?#define\s+(DPC_[A-Z0-9_]+)\s+([^\n]+)", text, re.M):
        name = m.group(2)
        if name.endswith("_H"):
            continue
        defines.append((name, m.group(3).strip(), (m.group(1) or "").strip()))

    # Typedef structs
    structs = []
    for m in re.finditer(
        r"(?:\/\*\*\s*([^*]+?)\s*\*\/\s*\n)?typedef\s+struct\s*\{(.*?)\}\s*(dpc_[a-z0-9_]+_t)\s*;",
        text,
        re.S,
    ):
        sdoc = (m.group(1) or "").strip()
        sbody = m.group(2)
        sname = m.group(3)
        fields = []
        for line in sbody.splitlines():
            fm = re.match(r"^\s*([^;]+?);\s*(?:/\*\*<\s*(.*?)\s*\*/)?\s*$", line)
            if fm and fm.group(1).strip():
                fields.append((fm.group(1).strip(), (fm.group(2) or "").strip()))
        structs.append((sname, sdoc, fields))

    # Functions (both declarations and DPC_FORCE_INLINE / DPC_STATIC_INLINE)
    funcs = []
    fn_pat = re.compile(
        r"(?:\/\*\*(.*?)\*\/\s*\n)?"
        r"((?:DPC_FORCE_INLINE|DPC_STATIC_INLINE)\s+)?([a-zA-Z0-9_]+(?:\s*\*|\s+)+)(dpc_[a-z0-9_]+)\s*\(([^;{}]*?)\)\s*(?:;|\{)",
        re.S,
    )
    seen = set()
    for m in fn_pat.finditer(text):
        fname = m.group(4)
        if fname in seen:
            continue
        seen.add(fname)
        raw_doc = m.group(1) or ""
        inline_kw = (m.group(2) or "").strip()
        ret = " ".join(m.group(3).split())
        params = " ".join(m.group(5).split())
        sig = f"{(inline_kw + ' ') if inline_kw else ''}{ret} {fname}({params})"
        doc_lines = []
        for dl in raw_doc.splitlines():
            cleaned = re.sub(r"^\s*\*?\s?", "", dl).strip()
            if cleaned:
                doc_lines.append(cleaned)
        funcs.append((fname, sig, doc_lines))

    return {
        "rel": rel,
        "name": header_path.name,
        "brief": file_brief,
        "defines": defines,
        "structs": structs,
        "funcs": funcs,
        "has_f64": header_path.with_name(header_path.name.replace("_f32.h", "_f64.h")).is_file()
        if header_path.name.endswith("_f32.h")
        else False,
    }


def render_api_page(info):
    parts = [f"<h1>{html.escape(info['name'])}</h1>"]
    badges = [f'<span class="badge">{html.escape(info["rel"])}</span>']
    if info["has_f64"]:
        badges.append('<span class="badge badge-green">自动生成 f64 镜像</span>')
    parts.append("<p>" + "".join(badges) + "</p>")
    parts.append(f"<p><strong>简介：</strong>{html.escape(info['brief'])}</p>")
    parts.append(f'<pre><code>#include "{html.escape(info["rel"])}"</code></pre>')

    if info["defines"]:
        parts.append("<h2>宏与常量</h2>")
        parts.append("<table><thead><tr><th>名称</th><th>定义值</th><th>说明</th></tr></thead><tbody>")
        for name, val, doc in info["defines"]:
            parts.append(
                f"<tr><td><code>{html.escape(name)}</code></td>"
                f"<td><code>{html.escape(val)}</code></td>"
                f"<td>{html.escape(doc)}</td></tr>"
            )
        parts.append("</tbody></table>")

    if info["structs"]:
        parts.append("<h2>数据结构</h2>")
        for sname, sdoc, fields in info["structs"]:
            parts.append(f"<h3><code>{html.escape(sname)}</code></h3>")
            if sdoc:
                parts.append(f"<p>{html.escape(sdoc)}</p>")
            parts.append("<table><thead><tr><th>成员声明</th><th>说明与量纲</th></tr></thead><tbody>")
            for decl, fdoc in fields:
                parts.append(f"<tr><td><code>{html.escape(decl)}</code></td><td>{html.escape(fdoc)}</td></tr>")
            parts.append("</tbody></table>")

    if info["funcs"]:
        parts.append("<h2>函数接口</h2>")
        for fname, sig, doc_lines in info["funcs"]:
            parts.append(f'<div class="api-sig">{html.escape(sig)}</div>')
            if doc_lines:
                formatted = []
                for dl in doc_lines:
                    dl_esc = html.escape(dl)
                    dl_esc = re.sub(r"^@(brief|param(?:\[[^\]]+\])?|return|note|details)\s*", r"<strong>@\1</strong> ", dl_esc)
                    formatted.append(dl_esc)
                parts.append('<div class="api-doc">' + "<br>\n".join(formatted) + "</div>")

    return "\n".join(parts)


def build_hhc(tree):
    lines = [
        '<!DOCTYPE HTML PUBLIC "-//IETF//DTD HTML//EN">',
        "<HTML><HEAD></HEAD><BODY>",
        '<OBJECT type="text/site properties">',
        '<param name="ImageType" value="Folder">',
        "</OBJECT>",
        "<UL>",
    ]

    def emit(nodes):
        for node in nodes:
            title = chm_safe_title(node["title"])
            local = node.get("local")
            children = node.get("children")
            lines.append('<LI> <OBJECT type="text/sitemap">')
            lines.append(f'<param name="Name" value="{html.escape(title)}">')
            if local:
                lines.append(f'<param name="Local" value="{local}">')
            lines.append("</OBJECT>")
            if children:
                lines.append("<UL>")
                emit(children)
                lines.append("</UL>")

    emit(tree)
    lines.extend(["</UL>", "</BODY></HTML>", ""])
    return "\n".join(lines)


def build_hhk(index_entries):
    lines = [
        '<!DOCTYPE HTML PUBLIC "-//IETF//DTD HTML//EN">',
        "<HTML><HEAD></HEAD><BODY>",
        "<UL>",
    ]
    seen = set()
    for name, local in sorted(index_entries, key=lambda item: (item[0].lower(), item[1])):
        key = (name, local)
        if key in seen:
            continue
        seen.add(key)
        lines.append('<LI> <OBJECT type="text/sitemap">')
        lines.append(f'<param name="Name" value="{html.escape(chm_safe_title(name))}">')
        lines.append(f'<param name="Local" value="{local}">')
        lines.append("</OBJECT>")
    lines.extend(["</UL>", "</BODY></HTML>", ""])
    return "\n".join(lines)


def read_version():
    """Read DPC_VERSION_MAJOR/MINOR/PATCH from include/L0/core/dpc_version.h."""
    hdr = (ROOT / "include/L0/core/dpc_version.h").read_text(encoding="utf-8")
    major = re.search(r"#define\s+DPC_VERSION_MAJOR\s+(\d+)", hdr)
    minor = re.search(r"#define\s+DPC_VERSION_MINOR\s+(\d+)", hdr)
    patch = re.search(r"#define\s+DPC_VERSION_PATCH\s+(\d+)", hdr)
    if not (major and minor and patch):
        return "0.0.0"
    return f"{major.group(1)}.{minor.group(1)}.{patch.group(1)}"


def build_hhp(chm_name, html_files, version):
    title = f"DPCK v{version} 跨平台数字电源与电机控制算法库技术手册"
    lines = [
        "[OPTIONS]",
        "Compatibility=1.1 or later",
        f"Compiled file={chm_name}",
        "Contents file=dpck.hhc",
        "Default Window=main",
        "Default topic=index.html",
        "Display compile progress=No",
        "Full-text search=Yes",
        "Index file=dpck.hhk",
        "Language=0x804 Chinese (PRC)",
        f"Title={title}",
        "",
        "[WINDOWS]",
        f'main="{title}","dpck.hhc","dpck.hhk","index.html","index.html",,,,,0x23520,260,0x10384e,[40,40,1240,820],,,,,,,0',
        "",
        "[FILES]",
        "style.css",
    ]
    lines.extend(sorted(set(html_files)))
    lines.extend(["", "[INFOTYPES]", ""])
    return "\n".join(lines)


def verify_internal_links(stage, html_files):
    """Fail if any local href in generated HTML points to a non-existent file."""
    href_re = re.compile(r'href="([^"]+)"')
    broken = []
    for rel in html_files:
        cur = stage / rel
        text = cur.read_bytes().decode("gb18030", errors="replace")
        for href in href_re.findall(text):
            if href.startswith(("http://", "https://", "mailto:", "#")):
                continue
            target = href.split("#", 1)[0]
            if not target:
                continue
            resolved = (cur.parent / target).resolve()
            if not resolved.is_file():
                broken.append(f"{rel} -> {href}")
    return broken


def main():
    version = read_version()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        default=f"build/docs/dpck_v{version}_manual.chm",
        help="Output CHM path (default: build/docs/dpck_v<version>_manual.chm)",
    )
    parser.add_argument("--hhc", default=str(DEFAULT_HHC), help="Path to HTML Help Workshop hhc.exe")
    parser.add_argument(
        "--include-internal",
        action="store_true",
        help="Also include internal spec/B0-B8/M0-M3 archive docs (excluded from user manual by default)",
    )
    args = parser.parse_args()

    hhc_exe = Path(args.hhc)
    if not hhc_exe.is_file():
        found = shutil.which("hhc")
        if found:
            hhc_exe = Path(found)
        else:
            sys.exit(f"hhc.exe not found at {hhc_exe}; install Microsoft HTML Help Workshop")

    out_chm = (ROOT / args.out).resolve() if not Path(args.out).is_absolute() else Path(args.out).resolve()
    stage = out_chm.parent / "chm_stage"
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True, exist_ok=True)
    (stage / "style.css").write_text(CSS, encoding="utf-8")

    # User-facing manual documents (curated, clean, zero internal batch jargon)
    manual_guides = [
        ("docs/manual/01_architecture.md", "1. 库架构与设计原则"),
        ("docs/manual/02_modules_catalog.md", "2. 模块功能全览（L0-L3）"),
        ("docs/manual/03_configuration_and_integration.md", "3. 配置裁剪与工程集成"),
        ("docs/manual/04_usage_examples.md", "4. C 语言编程实战与示例"),
        ("docs/manual/05_examples_and_debug_tools.md", "5. 端到端示例工程（Vitis / CCS）与调试工具"),
        ("docs/verification/design_and_bindings.md", "6. 离线补偿器设计与 Python 仿真"),
    ]
    platform_guides = [
        ("docs/porting/zynq7000.md", "Xilinx Zynq-7000 移植与集成"),
        ("docs/porting/f2837xs.md", "TI TMS320F28377S (C28x/CLA1) 移植与集成"),
        ("docs/verification/zynq7020_ps_board.md", "Zynq-7020 真实开发板综合测试报告（PS-only）"),
        ("docs/verification/misra_deviations.md", "MISRA C:2012 偏离声明"),
    ]
    meta_guides = [
        ("README.md", "项目总览（README）"),
        ("CHANGELOG.md", "更新日志（CHANGELOG）"),
    ]

    curated_order = [rel for rel, _ in (*manual_guides, *platform_guides, *meta_guides)]
    curated_titles = dict((*manual_guides, *platform_guides, *meta_guides))

    if args.include_internal:
        doc_mds = sorted(p.relative_to(ROOT).as_posix() for p in (ROOT / "docs").rglob("*.md"))
        all_mds = list(dict.fromkeys([*curated_order, *doc_mds]))
    else:
        all_mds = [m for m in curated_order if (ROOT / m).is_file()]

    doc_map = {}
    for rel in all_mds:
        if rel == "README.md":
            doc_map[rel] = "md/readme.html"
        elif rel == "CHANGELOG.md":
            doc_map[rel] = "md/changelog.html"
        else:
            doc_map[rel] = "md/" + rel.replace(".md", ".html")

    html_files = ["index.html"]
    index_entries = [(f"DPCK v{version} 用户手册首页", "index.html")]
    md_titles = {}

    for rel in all_mds:
        raw = (ROOT / rel).read_text(encoding="utf-8")
        title = curated_titles.get(rel) or first_heading(raw, Path(rel).stem)
        md_titles[rel] = title
        out_rel = doc_map[rel]
        depth = len(Path(out_rel).parts) - 1
        rel_css = "../" * depth + "style.css"
        body = md_to_html(raw, rel, doc_map)
        write_gb_html(
            stage / out_rel,
            title,
            body,
            rel_css=rel_css,
            breadcrumb=f"DPCK v{version} 用户手册 &raquo; {html.escape(title)}",
        )
        html_files.append(out_rel)
        index_entries.append((title, out_rel))

    # Collect all public C headers (exclude generated *_f64.h mirrors)
    api_groups = [
        ("L0 核心与移植层", "include/L0/core"),
        ("L1 基础数学（L1/math）", "include/L1/math"),
        ("L1 数字信号处理（L1/dsp）", "include/L1/dsp"),
        ("L2 控制器（L2/ctrl/controller）", "include/L2/ctrl/controller"),
        ("L2 参考生成（L2/ctrl/ref）", "include/L2/ctrl/ref"),
        ("L2 同步与观测器（L2/ctrl/observer）", "include/L2/ctrl/observer"),
        ("L2 通用调制（L2/pe/modulation）", "include/L2/pe/modulation"),
        ("L2 测量分析（L2/pe/measure）", "include/L2/pe/measure"),
        ("L2 软件保护（L2/pe/protect）", "include/L2/pe/protect"),
        ("L3 公共运行框架（L3/app/common）", "include/L3/app/common"),
        ("L3 数字电源应用（L3/app/power）", "include/L3/app/power"),
        ("L3 电机控制应用（L3/app/motor）", "include/L3/app/motor"),
    ]
    api_toc = []
    api_count = 0
    for group_title, rel_dir in api_groups:
        folder = ROOT / rel_dir
        if not folder.is_dir():
            continue
        children = []
        headers = sorted(p for p in folder.rglob("*.h") if not p.name.endswith("_f64.h"))
        for hdr in headers:
            info = parse_header_api(hdr)
            out_rel = "api/" + info["rel"].replace(".h", ".html")
            depth = len(Path(out_rel).parts) - 1
            rel_css = "../" * depth + "style.css"
            body = render_api_page(info)
            write_gb_html(
                stage / out_rel,
                f"{info['name']} - API 参考",
                body,
                rel_css=rel_css,
                breadcrumb=f"DPCK v{version} API 参考 &raquo; {html.escape(group_title)} &raquo; {html.escape(info['name'])}",
            )
            html_files.append(out_rel)
            children.append({"title": f"{info['name']} - {info['brief'][:28]}", "local": out_rel})
            index_entries.append((info["name"], out_rel))
            for sname, _, _ in info["structs"]:
                index_entries.append((sname, out_rel))
            for fname, _, _ in info["funcs"]:
                index_entries.append((fname, out_rel))
            api_count += 1
        if children:
            api_toc.append({"title": group_title, "children": children})

    # Build landing index.html focused on 4 core user questions
    hero = f"""
    <h1>DPCK（Digital Power Conversion Kit）v{html.escape(version)} 用户与 API 参考手册</h1>
    <p>跨平台数字电源（DC-DC / AC-DC / DC-AC）与电机控制（PMSM FOC）C99 实时算法库。零动态内存分配、面向硬实时中断确定性设计、Kconfig 单一配置源按需裁剪。</p>
    <table class="hero-grid"><tr>
      <td><span class="hero-num">79</span>L1/L2 通用算法模块（f32/f64）</td>
      <td><span class="hero-num">5 + 20</span>L3 公共框架与电源/新能源/电机应用</td>
      <td><span class="hero-num">{api_count}</span>C 头文件 API 参考页</td>
      <td><span class="hero-num">168/168</span>Zynq-7020 实板 PS-only 通过</td>
    </tr></table>
    <h2>四步快速上手</h2>
    <table>
      <tr><th style="width:26%">您想了解什么</th><th>直接阅读章节</th></tr>
      <tr><td><strong>1. 这个库是什么架构？</strong></td><td><a href="md/docs/manual/01_architecture.html">1. 库架构与设计原则</a>（四层分层图、核心设计原则、目录结构与安全边界）</td></tr>
      <tr><td><strong>2. 库里有哪些算法模块？</strong></td><td><a href="md/docs/manual/02_modules_catalog.html">2. 模块功能全览（L0-L3）</a>（按工程功能速查全部 79 个算法、框架与电源/电机应用）</td></tr>
      <tr><td><strong>3. 怎么配置并集成到工程？</strong></td><td><a href="md/docs/manual/03_configuration_and_integration.html">3. 配置裁剪与工程集成</a>（Kconfig 图形裁剪、一键导出至 TI CCS / Xilinx Vitis、CMake 集成）</td></tr>
      <tr><td><strong>4. 怎么写 C 代码调用？</strong></td><td><a href="md/docs/manual/04_usage_examples.html">4. C 语言编程实战与示例</a>（PI / 同步 Buck / 编码器 FOC / 无锁调参+触发录波完整可编译范例）</td></tr>
      <tr><td><strong>5. 有现成 IDE 工程与调试工具吗？</strong></td><td><a href="md/docs/manual/05_examples_and_debug_tools.html">5. 端到端示例工程与调试工具</a>（Vitis 2021.1 Zynq-7020 / CCS 12.8.0 F28377S / 示波与 Bode 绘图）</td></tr>
    </table>
    <h2>平台移植、工具链与实板证据</h2>
    <ul>
      <li><a href="md/docs/verification/design_and_bindings.html">离线补偿器设计工具（PI / Type II / Type III / PR / Notch）与 Python 联合仿真</a></li>
      <li><a href="md/docs/porting/zynq7000.html">Xilinx Zynq-7000（ARM Cortex-A9）移植与集成</a> · <a href="md/docs/porting/f2837xs.html">TI TMS320F28377S（C28x + CLA1）移植与集成</a></li>
      <li><a href="md/docs/verification/zynq7020_ps_board.html"><strong>Zynq-7020 真实开发板综合测试报告（PS-only 168/168 PASS，PI 39.09 ns / FOC 540.71 ns）</strong></a></li>
      <li><a href="md/docs/verification/misra_deviations.html">MISRA C:2012 偏离声明</a> · <a href="md/changelog.html">v{html.escape(version)} 更新日志</a> · <a href="md/readme.html">项目总览</a></li>
    </ul>
    <blockquote>
      提示：如需查询某个具体函数或结构体字段，直接展开左侧「<strong>三、C API 参考手册</strong>」，或切换到「<strong>索引 / 搜索</strong>」页输入 <code>dpc_*</code> 即可直达。
    </blockquote>
    """
    write_gb_html(stage / "index.html", f"DPCK v{version} 用户与 API 参考手册", hero, rel_css="style.css")

    def md_nodes(rel_list):
        items = []
        for rel in rel_list:
            if rel in doc_map:
                items.append({"title": md_titles[rel], "local": doc_map[rel]})
        return items

    toc = [
        {"title": f"手册首页（v{version}）", "local": "index.html"},
        {"title": "一、快速入门与架构指南", "children": md_nodes([r for r, _ in manual_guides])},
        {"title": "二、目标平台移植与实板验证", "children": md_nodes([r for r, _ in platform_guides])},
        {"title": "三、C API 参考手册（L0-L3）", "children": api_toc},
        {"title": "四、版本与项目总览", "children": md_nodes([r for r, _ in meta_guides])},
    ]

    if args.include_internal:
        internal_mds = [m for m in all_mds if m not in set(curated_order)]
        if internal_mds:
            toc.append({"title": "五、维护者内部规范与过程归档", "children": md_nodes(internal_mds)})

    broken = verify_internal_links(stage, html_files)
    if broken:
        sys.exit("Broken internal links detected in CHM HTML:\n  " + "\n  ".join(broken))

    (stage / "dpck.hhc").write_bytes(build_hhc(toc).encode("gb18030", errors="replace"))
    (stage / "dpck.hhk").write_bytes(build_hhk(index_entries).encode("gb18030", errors="replace"))
    (stage / "dpck.hhp").write_bytes(build_hhp(out_chm.name, html_files, version).encode("gb18030", errors="replace"))

    proc = subprocess.run([str(hhc_exe), "dpck.hhp"], cwd=stage, capture_output=True)
    built = stage / out_chm.name
    if proc.returncode not in (0, 1) or not built.is_file() or built.stat().st_size == 0:
        out_txt = proc.stdout.decode("gb18030", errors="replace")
        err_txt = proc.stderr.decode("gb18030", errors="replace")
        sys.exit(f"hhc failed (rc={proc.returncode}):\n{out_txt}\n{err_txt}")
    out_chm.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(built, out_chm)
    print(f"Built CHM manual: {out_chm} ({out_chm.stat().st_size:,} bytes; "
          f"v{version}; {len(all_mds)} docs + {api_count} C API pages + {len(index_entries)} index entries; 0 broken links)")


if __name__ == "__main__":
    main()
