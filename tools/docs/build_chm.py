# SPDX-License-Identifier: Apache-2.0
"""Build searchable Chinese Windows CHM manual (docs + C API reference) for DPCK."""

import argparse
import atexit
import html
import importlib.util
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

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
.arch-box {
  border: 1px solid #cbd5e1;
  background: #f8fafc;
  padding: 14px 16px 10px 16px;
  margin: 14px 0 18px 0;
}
.arch-tier {
  border: 1px solid #93c5fd;
  border-left: 6px solid #1d4ed8;
  background: #ffffff;
  padding: 8px 12px;
  margin: 0;
}
.arch-tier-l3 { border-left-color: #0f3d6e; background: #f0f6fc; }
.arch-tier-l2 { border-left-color: #0284c7; background: #f0f9ff; }
.arch-tier-l1 { border-left-color: #0d9488; background: #f0fdfa; }
.arch-tier-l0 { border-left-color: #475569; background: #f8fafc; }
.arch-title {
  font-weight: bold;
  color: #0f172a;
  font-size: 13.5px;
  margin-bottom: 4px;
}
.arch-desc {
  font-size: 12.5px;
  color: #334155;
  margin: 0;
}
.arch-arrow {
  text-align: center;
  font-size: 12px;
  color: #64748b;
  line-height: 1.3;
  padding: 2px 0;
}
.arch-chips {
  margin-top: 6px;
  padding-top: 6px;
  border-top: 1px dashed #cbd5e1;
  font-size: 12.5px;
  color: #334155;
}
.arch-chip {
  display: inline-block;
  padding: 1px 7px;
  margin: 2px 4px 2px 0;
  border: 1px solid #cbd5e1;
  background: #ffffff;
  color: #0f3d6e;
  font-size: 12px;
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


def preceding_doc_comment(text, pos):
    """Return the single /** ... */ Doxygen block immediately preceding pos (never crossing code or */)."""
    before = text[:pos]
    lines = before.splitlines()
    # Skip trailing blank lines and optional preprocessor guard lines like #if !DPC_TARGET_CLA
    i = len(lines) - 1
    while i >= 0:
        s = lines[i].strip()
        if not s or s.startswith("#if") or s.startswith("#endif") or s.startswith("#else"):
            i -= 1
            continue
        break
    if i < 0 or not lines[i].strip().endswith("*/"):
        return ""
    # Walk upward until the opening /** of THIS comment block (must not cross another */)
    end_idx = i
    start_idx = i
    while start_idx >= 0:
        line = lines[start_idx]
        if start_idx < end_idx and "*/" in line:
            return ""
        if "/**" in line:
            # Exclude member inline comments /**<
            if "/**<" in line and line.strip().startswith("/**<"):
                return ""
            chunk = "\n".join(lines[start_idx : end_idx + 1])
            m = re.search(r"/\*\*(.*?)\*/", chunk, re.S)
            if not m:
                return ""
            body = m.group(1)
            # Never treat the file header (@file) as a function or struct docstring
            if "@file" in body:
                return ""
            return body
        if "/*" in line:
            return ""
        start_idx -= 1
    return ""


def parse_header_api(header_path):
    """Extract Doxygen file brief, macros, structs, and functions from a DPCK C header."""
    text = header_path.read_text(encoding="utf-8")
    rel = header_path.relative_to(ROOT / "include").as_posix()

    # Extract @brief only from the file-header comment (first /** ... */ containing @file)
    file_brief = rel
    file_doc_m = re.search(r"/\*\*((?:(?!\*/).)*?@file(?:(?!\*/).)*?)\*/", text, re.S)
    if file_doc_m:
        bm = re.search(r"@brief\s+([^\n*]+)", file_doc_m.group(1))
        if bm:
            file_brief = bm.group(1).strip()

    # Constants / macros
    defines = []
    for m in re.finditer(r"^#define\s+(DPC_[A-Z0-9_]+)\s+([^\n]+)", text, re.M):
        name = m.group(1)
        if name.endswith("_H"):
            continue
        raw_doc = preceding_doc_comment(text, m.start())
        doc = " ".join(re.sub(r"^\s*\*?\s?", "", ln).strip() for ln in raw_doc.splitlines() if ln.strip())
        defines.append((name, m.group(2).strip(), doc))

    # Typedef structs
    structs = []
    for m in re.finditer(r"typedef\s+struct\s*\{(.*?)\}\s*(dpc_[a-z0-9_]+_t)\s*;", text, re.S):
        raw_doc = preceding_doc_comment(text, m.start())
        sdoc = " ".join(re.sub(r"^\s*\*?\s?", "", ln).strip() for ln in raw_doc.splitlines() if ln.strip())
        sdoc = re.sub(r"^@brief\s+", "", sdoc)
        sbody = m.group(1)
        sname = m.group(2)
        fields = []
        for line in sbody.splitlines():
            fm = re.match(r"^\s*([^;]+?);\s*(?:/\*\*<\s*(.*?)\s*\*/)?\s*$", line)
            if fm and fm.group(1).strip():
                fields.append((fm.group(1).strip(), (fm.group(2) or "").strip()))
        structs.append((sname, sdoc, fields))

    # Functions (both declarations and DPC_FORCE_INLINE / DPC_STATIC_INLINE)
    funcs = []
    fn_pat = re.compile(
        r"^[ \t]*((?:DPC_FORCE_INLINE|DPC_STATIC_INLINE)\s+)?"
        r"([a-zA-Z0-9_]+(?:\s*\*|\s+)+)(dpc_[a-z0-9_]+)\s*\(([^;{}]*?)\)\s*(?:;|\{)",
        re.M | re.S,
    )
    seen = set()
    for m in fn_pat.finditer(text):
        fname = m.group(3)
        if fname in seen:
            continue
        seen.add(fname)
        raw_doc = preceding_doc_comment(text, m.start())
        inline_kw = (m.group(1) or "").strip()
        ret = " ".join(m.group(2).split())
        params = " ".join(m.group(4).split())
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


def load_kconfig_metadata():
    """Map header filename (e.g. dpc_mppt_f32.h) -> Kconfig symbol, menu path, selects and help text."""
    meta = {}
    cli_path = ROOT / "tools/kconfig/dpc_kconfig.py"
    if not cli_path.is_file():
        return meta
    try:
        spec = importlib.util.spec_from_file_location("dpck_chm_kconf", cli_path)
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
        kconf = mod.new_config()
    except Exception:
        return meta

    import kconfiglib as kcl

    menu_paths = {}

    def walk(node, ancestry=()):
        while node is not None:
            label = node.prompt[0] if node.prompt else None
            if isinstance(node.item, kcl.Symbol) and label:
                menu_paths[node.item.name] = " / ".join(ancestry)
            if node.list:
                walk(node.list, (*ancestry, label) if node.item is kcl.MENU and label else ancestry)
            node = node.next

    walk(kconf.top_node.list)

    for sym in kconf.unique_defined_syms:
        name = sym.name
        if name.startswith(("MOD_", "APP_")):
            base = name[4:].lower()
            candidates = (f"dpc_{base}_f32.h", f"dpc_{base}.h")
        elif name.startswith("CLA_MOD_"):
            base = name.removeprefix("CLA_MOD_").lower()
            candidates = (f"dpc_cla_{base}_f32.h",)
        else:
            continue
        selects = []
        for s_sym, _ in sym.selects:
            if hasattr(s_sym, "name") and s_sym.name not in selects:
                selects.append(s_sym.name)
        prompt = ""
        help_text = ""
        for node in sym.nodes:
            if node.prompt and not prompt:
                prompt = node.prompt[0].strip()
            if node.help and not help_text:
                help_text = " ".join(line.strip() for line in node.help.strip().splitlines() if line.strip())
        entry = {
            "symbol": name,
            "prompt": prompt,
            "help": help_text,
            "selects": selects,
            "menu_path": menu_paths.get(name, ""),
        }
        for cand in candidates:
            meta[cand] = entry
    return meta


def short_toc_title(info, kmeta):
    """Build a clean, non-truncated CHM TOC title (never cutting English or Chinese words mid-way)."""
    raw = (kmeta.get("prompt") if kmeta else "") or info["brief"]
    raw = raw.strip().rstrip("。.")
    # Prefer the concise main phrase before Chinese colon / comma / parenthesis if long.
    for sep in ("：", ":", "，", ",", "；", ";"):
        if sep in raw:
            head = raw.split(sep, 1)[0].strip()
            if len(head) >= 4:
                raw = head
                break
    if len(raw) > 26 and "（" in raw:
        head = raw.split("（", 1)[0].strip()
        if len(head) >= 4:
            raw = head
    return f"{info['name']} - {raw}"


def guide_link_for_header(rel, depth):
    """Return (label, relative_href) to the detailed engineering reference chapter for a header."""
    prefix = "../" * depth
    if rel.startswith(("L1/", "L2/")):
        return ("6. L1/L2 算法原理与工程整定详解", prefix + "md/docs/manual/06_l1_l2_algorithm_reference.html")
    if rel.startswith("L3/app/common/"):
        return ("7.1 L3 公共运行框架详解", prefix + "md/docs/manual/07_l3_application_reference.html")
    if rel.startswith("L3/app/power/"):
        return ("7.2–7.5 L3 数字电源与新能源应用详解", prefix + "md/docs/manual/07_l3_application_reference.html")
    if rel.startswith("L3/app/motor/"):
        return ("7.6 L3 电机控制与工业伺服应用详解", prefix + "md/docs/manual/07_l3_application_reference.html")
    return ("1. 库架构与设计原则", prefix + "md/docs/manual/01_architecture.html")


def render_api_page(info, kmeta=None, depth=1):
    parts = [f"<h1>{html.escape(info['name'])}</h1>"]
    badges = [f'<span class="badge">{html.escape(info["rel"])}</span>']
    if info["has_f64"]:
        badges.append('<span class="badge badge-green">自动生成 f64 镜像</span>')
    if kmeta:
        badges.append(f'<span class="badge">Kconfig: {html.escape(kmeta["symbol"])}</span>')
    parts.append("<p>" + "".join(badges) + "</p>")

    # Rich overview & configuration box
    guide_label, guide_href = guide_link_for_header(info["rel"], depth)
    overview_rows = [
        f"<tr><th style=\"width:18%\">功能摘要</th><td>{html.escape(info['brief'])}</td></tr>",
    ]
    if kmeta:
        if kmeta.get("menu_path"):
            overview_rows.append(
                f"<tr><th>Kconfig 菜单路径</th><td>{html.escape(kmeta['menu_path'])} &raquo; "
                f"<code>{html.escape(kmeta['symbol'])}</code></td></tr>"
            )
        if kmeta.get("help"):
            overview_rows.append(f"<tr><th>详细工程说明</th><td>{html.escape(kmeta['help'])}</td></tr>")
        if kmeta.get("selects"):
            dep_html = " · ".join(f"<code>{html.escape(s)}</code>" for s in kmeta["selects"])
            overview_rows.append(f"<tr><th>自动引入依赖</th><td>{dep_html}</td></tr>")
    overview_rows.append(
        f'<tr><th>原理与整定详解</th><td><a href="{html.escape(guide_href)}">{html.escape(guide_label)}</a></td></tr>'
    )
    parts.append("<h2>模块概览与配置裁剪</h2>")
    parts.append("<table><tbody>" + "".join(overview_rows) + "</tbody></table>")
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
                brief_txt = []
                params = []
                ret_txt = []
                note_txt = []
                cur_bucket = brief_txt
                for dl in doc_lines:
                    pm = re.match(r"^@param(?:\[([^\]]+)\])?\s+(\S+)\s*(.*)$", dl)
                    if pm:
                        params.append((pm.group(1) or "-", pm.group(2), pm.group(3)))
                        cur_bucket = None
                    elif dl.startswith("@brief"):
                        brief_txt.append(dl[6:].strip())
                        cur_bucket = brief_txt
                    elif dl.startswith("@return"):
                        ret_txt.append(dl[7:].strip())
                        cur_bucket = ret_txt
                    elif dl.startswith("@note"):
                        note_txt.append(dl[5:].strip())
                        cur_bucket = note_txt
                    elif dl.startswith("@details"):
                        brief_txt.append(dl[8:].strip())
                        cur_bucket = brief_txt
                    else:
                        if cur_bucket is not None:
                            cur_bucket.append(dl)
                        elif params:
                            d_dir, d_name, d_desc = params[-1]
                            params[-1] = (d_dir, d_name, (d_desc + " " + dl).strip())
                doc_parts = []
                if brief_txt:
                    doc_parts.append(f"<p><strong>说明：</strong>{html.escape(' '.join(brief_txt))}</p>")
                if params:
                    doc_parts.append(
                        "<table><thead><tr><th style=\"width:12%\">方向</th>"
                        "<th style=\"width:20%\">参数名</th><th>含义与范围</th></tr></thead><tbody>"
                    )
                    for pdir, pname, pdesc in params:
                        doc_parts.append(
                            f"<tr><td><code>{html.escape(pdir)}</code></td>"
                            f"<td><code>{html.escape(pname)}</code></td>"
                            f"<td>{html.escape(pdesc)}</td></tr>"
                        )
                    doc_parts.append("</tbody></table>")
                if ret_txt:
                    doc_parts.append(f"<p><strong>返回值：</strong>{html.escape(' '.join(ret_txt))}</p>")
                if note_txt:
                    doc_parts.append(f"<blockquote><strong>注意事项：</strong>{html.escape(' '.join(note_txt))}</blockquote>")
                parts.append('<div class="api-doc">' + "\n".join(doc_parts) + "</div>")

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


def verify_api_docs_clean(stage, html_files):
    """Fail if any API docstring accidentally swallowed raw C code (e.g. #ifndef, typedef struct, /**<)."""
    doc_re = re.compile(r'<div class="api-doc">(.*?)</div>', re.S)
    bad = []
    for rel in html_files:
        if not rel.startswith("api/"):
            continue
        text = (stage / rel).read_bytes().decode("gb18030", errors="replace")
        for m in doc_re.finditer(text):
            body = m.group(1)
            for token in ("#ifndef", "#include", "typedef struct", "@file"):
                if token in body:
                    bad.append(f"{rel}: leaked '{token}' inside api-doc")
                    break
    return bad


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
    stage = Path(tempfile.mkdtemp(prefix="dpck-chm-stage-"))
    atexit.register(shutil.rmtree, stage, True)
    (stage / "style.css").write_text(CSS, encoding="utf-8")

    # User-facing manual documents (curated, clean, zero internal batch jargon)
    manual_guides = [
        ("docs/manual/01_architecture.md", "1. 库架构与设计原则"),
        ("docs/manual/02_modules_catalog.md", "2. 模块功能全览（L0-L3）"),
        ("docs/manual/03_configuration_and_integration.md", "3. 配置裁剪与工程集成"),
        ("docs/manual/04_usage_examples.md", "4. C 语言编程实战与示例"),
        ("docs/manual/05_examples_and_debug_tools.md", "5. 端到端示例工程（Vitis / CCS）与调试工具"),
        ("docs/manual/06_l1_l2_algorithm_reference.md", "6. L1/L2 核心算法原理与工程整定详解"),
        ("docs/manual/07_l3_application_reference.md", "7. L3 公共框架与电源/新能源/电机应用详解"),
        ("docs/verification/design_and_bindings.md", "8. 离线补偿器设计与 Python 仿真"),
        ("docs/verification/power_lab.md", "虚拟电源实验室与自动整定"),
        ("docs/manual/08_performance_benchmarks.md", "9. 性能基准与 CPU 周期预算"),
    ]
    topic_guides = [
        ("docs/algorithms/L3/app/common.md", "L3 公共运行框架专题设计"),
        ("docs/algorithms/L3/app/power_ext.md", "L3 电源拓扑扩展专题（FSBB/交错/PSFB/逆变/VSG）"),
        ("docs/algorithms/L3/app/energy_vienna.md", "L3 新能源与三电平 Vienna 整流专题"),
        ("docs/algorithms/L3/app/motor_ext.md", "L3 高端电机与工业伺服专题（MTPA/伺服/HFI/BLDC）"),
    ]
    platform_guides = [
        ("docs/porting/zynq7000.md", "Xilinx Zynq-7000 移植与集成"),
        ("docs/porting/f2837xs.md", "TI TMS320F28377S (C28x/CLA1) 移植与集成"),
        ("docs/porting/cortex_m.md", "ARM Cortex-M (STM32G4 / F4 / H7) 移植与集成"),
        ("docs/verification/zynq7020_ps_board.md", "Zynq-7020 真实开发板综合测试报告（PS-only）"),
        ("docs/verification/numerics.md", "数值精度回归与验证计划"),
        ("docs/verification/misra_deviations.md", "MISRA C:2012 偏离声明"),
        ("docs/verification/extension_checklist.md", "模块扩展工程审查清单与防漂移门禁"),
    ]
    meta_guides = [
        ("README.md", "项目总览（README）"),
        ("CHANGELOG.md", "更新日志（CHANGELOG）"),
    ]

    curated_order = [rel for rel, _ in (*manual_guides, *topic_guides, *platform_guides, *meta_guides)]
    curated_titles = dict((*manual_guides, *topic_guides, *platform_guides, *meta_guides))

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

    # Collect all public C headers (exclude generated *_f64.h mirrors) with clean nested grouping
    kconfig_meta = load_kconfig_metadata()

    def build_hdr_nodes(headers, group_breadcrumb):
        nonlocal api_count
        nodes = []
        for hdr in headers:
            if not hdr.is_file() or hdr.name.endswith("_f64.h"):
                continue
            info = parse_header_api(hdr)
            kmeta = kconfig_meta.get(info["name"])
            out_rel = "api/" + info["rel"].replace(".h", ".html")
            depth = len(Path(out_rel).parts) - 1
            rel_css = "../" * depth + "style.css"
            body = render_api_page(info, kmeta=kmeta, depth=depth)
            write_gb_html(
                stage / out_rel,
                f"{info['name']} - API 参考",
                body,
                rel_css=rel_css,
                breadcrumb=f"DPCK v{version} API 参考 &raquo; {html.escape(group_breadcrumb)} &raquo; {html.escape(info['name'])}",
            )
            html_files.append(out_rel)
            nodes.append({"title": short_toc_title(info, kmeta), "local": out_rel})
            index_entries.append((info["name"], out_rel))
            if kmeta and kmeta.get("symbol"):
                index_entries.append((kmeta["symbol"], out_rel))
            for sname, _, _ in info["structs"]:
                index_entries.append((sname, out_rel))
            for fname, _, _ in info["funcs"]:
                index_entries.append((fname, out_rel))
            api_count += 1
        return nodes

    def dir_headers(rel_dir):
        folder = ROOT / rel_dir
        if not folder.is_dir():
            return []
        return sorted(p for p in folder.glob("*.h") if not p.name.endswith("_f64.h"))

    def named_headers(rel_dir, names):
        folder = ROOT / rel_dir
        return [folder / n for n in names if (folder / n).is_file()]

    api_count = 0
    api_toc = []

    simple_groups = [
        ("L0 核心与移植层", "include/L0/core"),
        ("L1 基础数学（L1/math）", "include/L1/math"),
        ("L1 数字信号处理（L1/dsp）", "include/L1/dsp"),
        ("L2 数字控制器（L2/ctrl/controller）", "include/L2/ctrl/controller"),
        ("L2 参考波形生成（L2/ctrl/ref）", "include/L2/ctrl/ref"),
    ]
    for title, rel_dir in simple_groups:
        children = build_hdr_nodes(dir_headers(rel_dir), title)
        if children:
            api_toc.append({"title": title, "children": children})

    # L2 Observer cleanly sub-grouped into 3 functional categories matching Kconfig
    obs_subgroups = [
        ("电网锁相与测频（PLL / FLL / 测频）", [
            "dpc_srf_pll_f32.h", "dpc_sogi_f32.h", "dpc_sogi_pll_f32.h",
            "dpc_sogi_fll_f32.h", "dpc_dsogi_pll_f32.h", "dpc_ddsrf_pll_f32.h", "dpc_freqmeas_f32.h",
        ]),
        ("角度与电机/状态观测", [
            "dpc_ato_f32.h", "dpc_smo_f32.h", "dpc_flux_f32.h",
            "dpc_ekf_f32.h", "dpc_luenberger_f32.h", "dpc_dob_f32.h",
        ]),
        ("频率响应与自整定辨识（FRA / Relay）", [
            "dpc_fra_f32.h", "dpc_relay_tune_f32.h",
        ]),
    ]
    obs_children = []
    for sub_title, names in obs_subgroups:
        nodes = build_hdr_nodes(named_headers("include/L2/ctrl/observer", names), f"L2 同步与观测 / {sub_title}")
        if nodes:
            obs_children.append({"title": sub_title, "children": nodes})
    if obs_children:
        api_toc.append({"title": "L2 电网同步与状态观测（L2/ctrl/observer）", "children": obs_children})

    for title, rel_dir in (
        ("L2 通用调制（L2/pe/modulation）", "include/L2/pe/modulation"),
        ("L2 测量分析（L2/pe/measure）", "include/L2/pe/measure"),
        ("L2 软件保护（L2/pe/protect）", "include/L2/pe/protect"),
        ("L3 公共运行框架（L3/app/common）", "include/L3/app/common"),
    ):
        children = build_hdr_nodes(dir_headers(rel_dir), title)
        if children:
            api_toc.append({"title": title, "children": children})

    # L3 Power cleanly sub-grouped into 4 functional categories matching Kconfig
    power_subgroups = [
        ("DC-DC 变换器（非隔离 / 隔离 / 谐振）", "include/L3/app/power/dcdc"),
        ("PFC 功率因数校正（单相 / 三相三电平）", "include/L3/app/power/pfc"),
        ("DC-AC 逆变与并网 / 构网 PCS", "include/L3/app/power/dcac"),
        ("新能源与电池管理（光伏 / 充电 / 双向储能）", "include/L3/app/power/energy"),
    ]
    power_children = []
    for sub_title, rel_dir in power_subgroups:
        nodes = build_hdr_nodes(dir_headers(rel_dir), f"L3 数字电源与新能源 / {sub_title}")
        if nodes:
            power_children.append({"title": sub_title, "children": nodes})
    if power_children:
        api_toc.append({"title": "L3 数字电源与新能源应用（L3/app/power）", "children": power_children})

    # L3 Motor cleanly sub-grouped into 4 functional categories matching Kconfig
    motor_subgroups = [
        ("位置传感器与电流环内核", [
            *dir_headers("include/L3/app/motor/sensor"),
            *named_headers("include/L3/app/motor/foc", ["dpc_foc_current_f32.h", "dpc_cla_foc_current_f32.h"]),
        ]),
        ("PMSM FOC 完整应用", named_headers("include/L3/app/motor/foc", [
            "dpc_mc_foc_f32.h", "dpc_mc_hall_f32.h", "dpc_mc_smo_f32.h",
            "dpc_mc_mtpa_fw_f32.h", "dpc_mc_hfi_f32.h",
        ])),
        ("工业伺服与 BLDC 驱动", [
            *dir_headers("include/L3/app/motor/servo"),
            *dir_headers("include/L3/app/motor/bldc"),
        ]),
        ("电机参数辨识与整定", dir_headers("include/L3/app/motor/ident")),
    ]
    motor_children = []
    for sub_title, hdrs in motor_subgroups:
        nodes = build_hdr_nodes(hdrs, f"L3 电机控制与工业伺服 / {sub_title}")
        if nodes:
            motor_children.append({"title": sub_title, "children": nodes})
    if motor_children:
        api_toc.append({"title": "L3 电机控制与工业伺服应用（L3/app/motor）", "children": motor_children})

    # Load live module & example counts from SSOT JSON files (never hardcode stale counts!)
    import json
    mod_meta = json.loads((ROOT / "modules.json").read_text(encoding="utf-8"))
    mod_sum = mod_meta["summary"]
    l1_cnt = mod_sum["L1"]
    l2_cnt = mod_sum["L2"]
    l3_cnt = mod_sum["L3"]
    cla_cnt = mod_sum["CLA"]
    total_cnt = mod_sum["total"]
    f64_cnt = mod_sum["f64_mirrored"]
    fix_cnt = mod_sum["fixed_point"]
    ex_cnt = len(json.loads((ROOT / "examples" / "catalog.json").read_text(encoding="utf-8"))["examples"])

    # Build landing index.html focused on architecture overview & core user questions
    hero = f"""
    <h1>DPCK（Digital Power Conversion Kit）v{html.escape(version)} 用户与 API 参考手册</h1>
    <p>跨平台数字电源（DC-DC / AC-DC / DC-AC / 新能源储能）与电机伺服（PMSM FOC / MTPA 弱磁 / 伺服 / HFI / BLDC）C99 实时算法库。零动态内存分配、面向硬实时中断确定性设计、Kconfig 单一配置源按需裁剪，配合 DPCK Studio 一键生成 4 大平台可编译工程。</p>
    <table class="hero-grid"><tr>
      <td><span class="hero-num">{total_cnt}</span>可配置模块（L1:{l1_cnt} / L2:{l2_cnt} / L3:{l3_cnt} / CLA:{cla_cnt}）</td>
      <td><span class="hero-num">{ex_cnt}</span>DPCK Studio 可选框架示例模板</td>
      <td><span class="hero-num">{api_count}</span>C 头文件 API 参考页</td>
      <td><span class="hero-num">168/168</span>Zynq-7020 实板 PS-only 通过</td>
    </tr></table>
    <h2>四层单向依赖架构一览</h2>
    <div class="arch-box">
      <div class="arch-tier arch-tier-l3">
        <div class="arch-title">L3 控制应用与公共运行框架（共 {l3_cnt} 模块：6 框架 + 16 电源/新能源 + 8 电机/伺服 + 3 电机核）</div>
        <p class="arch-desc"><strong>公共框架 (6)：</strong>AppCommon · FSM · RateDiv · ParamShadow · Seq · Scope &nbsp;|&nbsp; <strong>电源与新能源 (16)：</strong>DC-DC (7) · PFC (3) · DC-AC (3) · 光伏/充电/双向储能 (3) &nbsp;|&nbsp; <strong>电机伺服 (8+3)：</strong>FOC (5) · 三环伺服 · BLDC · 参数辨识 · 电流环/传感核</p>
      </div>
      <div class="arch-arrow">&#9660; 仅向下调用（零外设寄存器依赖）</div>
      <div class="arch-tier arch-tier-l2">
        <div class="arch-title">L2 通用控制与电力电子层（共 {l2_cnt} 模块：56 浮点/通用 + 2 定点 Q15/Q31）</div>
        <p class="arch-desc"><strong>控制与参考 (17)：</strong>PI/PI-Q31/PID/2P2Z/3P3Z/PR/Notch/ADRC/SMC/S曲线 &nbsp;|&nbsp; <strong>同步与观测 (15)：</strong>SRF/SOGI/DSOGI/DDSRF-PLL · SMO/ATO/Flux/EKF · FRA &nbsp;|&nbsp; <strong>调制与测保 (26)：</strong>SVPWM/SVPWM-Q15/DPWM/过调制/移相/PFM/交错/Burst · RMS/功率/电能/THD/NTC/I&sup2;t/故障锁存</p>
      </div>
      <div class="arch-arrow">&#9660; 仅向下调用</div>
      <div class="arch-tier arch-tier-l1">
        <div class="arch-title">L1 基础数学与数字信号处理层（共 {l1_cnt} 模块：23 f32/f64 + 1 定点 Q15/Q31；全库 {f64_cnt} 模块镜像 f64，{fix_cnt} 个定点核）</div>
        <p class="arch-desc"><strong>基础数学 (11)：</strong>限幅/死区 · 角度回绕 · 三角/开方 · 1D/2D 查表 · 多项式 · 矩阵 · Welford 统计 · QMath &nbsp;|&nbsp; <strong>DSP (13)：</strong>Clarke/Park · LPF/HPF/Biquad/FIR · 滑动平均/中值 · Goertzel/SDFT · 对称分量</p>
      </div>
      <div class="arch-arrow">&#9660; 仅向下调用</div>
      <div class="arch-tier arch-tier-l0">
        <div class="arch-title">L0 核心契约与平台移植层（include/L0/core/ · port/）</div>
        <p class="arch-desc">统一类型与错误码 · 非有限值/次正规数保护 · 跨平台数学后端（libm / Poly / VFPv3 / TMU0）· 内存屏障 · RAMFUNC / CLA 段抽象 · Kconfig 自动校验与版本哈希</p>
      </div>
      <div class="arch-chips">
        <strong>支持平台与工具链：</strong>
        <span class="arch-chip">Host PC（GCC / MSVC + Python 仿真）</span>
        <span class="arch-chip">ARM Cortex-M（STM32G4 / F4 M4F &amp; STM32H7 M7F DP）</span>
        <span class="arch-chip">Xilinx Zynq-7000（Cortex-A9 VFPv3 / Vitis 2021.1）</span>
        <span class="arch-chip">TI F28377S（C28x FPU32 + TMU0 + CLA1 / CCS 12.8.0）</span>
      </div>
    </div>
    <h2>快速上手与详细参考</h2>
    <table>
      <tr><th style="width:28%">您想了解什么</th><th>直接阅读章节</th></tr>
      <tr><td><strong>1. 这个库是什么架构？</strong></td><td><a href="md/docs/manual/01_architecture.html">1. 库架构与设计原则</a>（四层分层图、核心设计原则、目录结构与安全边界）</td></tr>
      <tr><td><strong>2. 库里有哪些模块与开关？</strong></td><td><a href="md/docs/manual/02_modules_catalog.html">2. 模块功能全览（L0-L3）</a>（按 Kconfig 分类速查全部 {total_cnt} 个模块与依赖）</td></tr>
      <tr><td><strong>3. 怎么配置并集成到工程？</strong></td><td><a href="md/docs/manual/03_configuration_and_integration.html">3. 配置裁剪与工程集成</a>（DPCK Studio 选示例一键导出 / Kconfig 裁剪 / 四大平台集成）</td></tr>
      <tr><td><strong>4. 怎么写 C 代码调用？</strong></td><td><a href="md/docs/manual/04_usage_examples.html">4. C 语言编程实战与示例</a>（PI / 同步 Buck / 编码器 FOC / 无锁调参+触发录波完整范例）</td></tr>
      <tr><td><strong>5. 有现成示例工程与调试工具吗？</strong></td><td><a href="md/docs/manual/05_examples_and_debug_tools.html">5. 端到端示例工程与调试工具</a>（9 套完整工程、{ex_cnt} 套 Studio 可选拓扑示例与示波/Bode 上位机）</td></tr>
      <tr><td><strong>6. 每个算法原理与参数怎么整定？</strong></td><td><a href="md/docs/manual/06_l1_l2_algorithm_reference.html">6. L1/L2 核心算法原理与整定详解</a> · <a href="md/docs/manual/07_l3_application_reference.html">7. L3 电源/新能源/电机应用控制详解</a></td></tr>
      <tr><td><strong>7. 性能开销与 CPU 周期预算？</strong></td><td><a href="md/docs/manual/08_performance_benchmarks.html">9. 性能基准与 CPU 周期预算</a>（23 个热路径 <code>libm</code> vs 内联 <code>POLY</code> 实测对比）</td></tr>
    </table>
    <h2>平台移植、工具链与实板证据</h2>
    <ul>
      <li><a href="md/docs/verification/power_lab.html">虚拟电源实验室与自动整定</a></li>
      <li><a href="md/docs/verification/design_and_bindings.html">离线补偿器设计工具（PI / Type II / Type III / PR / Notch）与 Python 联合仿真</a></li>
      <li><a href="md/docs/porting/cortex_m.html">ARM Cortex-M（STM32G4 / F4 / H7）移植与集成</a> · <a href="md/docs/porting/zynq7000.html">Xilinx Zynq-7000（ARM Cortex-A9）移植与集成</a> · <a href="md/docs/porting/f2837xs.html">TI TMS320F28377S（C28x + CLA1）移植与集成</a></li>
      <li><a href="md/docs/verification/zynq7020_ps_board.html"><strong>Zynq-7020 真实开发板综合测试报告（PS-only 168/168 PASS，PI 39.09 ns / FOC 540.71 ns）</strong></a></li>
      <li><a href="md/docs/verification/misra_deviations.html">MISRA C:2012 偏离声明</a> · <a href="md/docs/verification/extension_checklist.html">模块扩展工程审查清单</a> · <a href="md/changelog.html">v{html.escape(version)} 更新日志</a> · <a href="md/readme.html">项目总览</a></li>
    </ul>
    <blockquote>
      提示：如需查询具体函数、参数表、Kconfig 开关及依赖，直接展开左侧「<strong>四、C API 参考手册（按功能分层分类）</strong>」，或切换到「<strong>索引 / 搜索</strong>」页输入 <code>dpc_*</code> / <code>APP_*</code> / <code>MOD_*</code> 即可直达。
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
        {"title": "一、用户手册与算法原理详解", "children": md_nodes([r for r, _ in manual_guides])},
        {"title": "二、L3 专题控制设计文档", "children": md_nodes([r for r, _ in topic_guides])},
        {"title": "三、目标平台移植与实板验证", "children": md_nodes([r for r, _ in platform_guides])},
        {"title": "四、C API 参考手册（L0-L3）", "children": api_toc},
        {"title": "五、版本与项目总览", "children": md_nodes([r for r, _ in meta_guides])},
    ]

    if args.include_internal:
        internal_mds = [m for m in all_mds if m not in set(curated_order)]
        if internal_mds:
            toc.append({"title": "六、维护者内部规范与过程归档", "children": md_nodes(internal_mds)})

    broken = verify_internal_links(stage, html_files)
    if broken:
        sys.exit("Broken internal links detected in CHM HTML:\n  " + "\n  ".join(broken))
    leaked = verify_api_docs_clean(stage, html_files)
    if leaked:
        sys.exit("Malformed API docstrings detected in CHM HTML:\n  " + "\n  ".join(leaked))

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
