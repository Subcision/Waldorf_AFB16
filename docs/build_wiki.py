#!/usr/bin/env python3
"""
build_wiki.py - Compiles docs/AFB16_Compendium.md into the standalone,
zero-dependency interactive HTML wiki docs/AFB16_Compendium_Wiki.html.

Usage:
    python docs/build_wiki.py
"""

from __future__ import annotations

import html
import os
import re
from pathlib import Path


ROOT = Path(__file__).resolve().parent
SRC_MD = ROOT / "AFB16_Compendium.md"
OUT_HTML = ROOT / "AFB16_Compendium_Wiki.html"


def plain_title(text: str) -> str:
    s = re.sub(r"`([^`]*)`", r"\1", text)
    s = re.sub(r"\*\*([^*]+)\*\*", r"\1", s)
    s = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"\1", s)
    return s


def slugify(text: str) -> str:
    s = re.sub(r"`([^`]*)`", r"\1", text)
    s = re.sub(r"<[^>]+>", "", s)
    s = s.lower().strip()
    s = re.sub(r"[^\w\s-]", "", s)
    s = re.sub(r"[\s]+", "-", s)
    return s


def render_math_html(expr: str) -> str:
    """Lightweight offline LaTeX-to-HTML formatter for the compendium's equations."""
    s = expr.strip()

    # Piecewise cases block MUST be parsed before HTML entity substitutions
    # (e.g. \cdot -> &middot;), otherwise splitting on '&' corrupts entities.
    if r"\begin{cases}" in s:
        inner = re.search(r"\\begin\{cases\}(.*?)\\end\{cases\}", s, re.S)
        if inner:
            rows = re.split(r"\\\\(?:\[\d+pt\])?", inner.group(1).strip())
            html_rows = []
            for row in rows:
                parts = [p.strip() for p in re.split(r"(?<!\\)&", row)]
                lhs = render_math_html(parts[0]) if parts else ""
                rhs = render_math_html(parts[1]) if len(parts) > 1 else ""
                html_rows.append(f"<tr><td>{lhs}</td><td class='case-cond'>{rhs}</td></tr>")
            table = "<table class='math-cases'>" + "".join(html_rows) + "</table>"
            prefix = s[: inner.start()].strip()
            suffix = s[inner.end() :].strip()
            tail = f" {render_math_html(suffix)}" if suffix else ""
            return f"{render_math_html(prefix)} <span class='math-brace'>{{</span>{table}{tail}"

    # Escape raw HTML angle brackets (e.g. r < 0.893) before emitting tags
    s = s.replace("<", "&lt;").replace(">", "&gt;")
    s = s.replace(r"\left\lfloor", "&lfloor;").replace(r"\right\rfloor", "&rfloor;")
    s = s.replace(r"\lfloor", "&lfloor;").replace(r"\rfloor", "&rfloor;")
    s = s.replace(r"\left(", "(").replace(r"\right)", ")")
    s = s.replace(r"\qquad", "&emsp;&emsp;").replace(r"\quad", "&emsp;")
    s = s.replace(r"\cdot", "&middot;").replace(r"\approx", "&asymp;")
    s = s.replace(r"\ge", "&ge;").replace(r"\le", "&le;")
    s = s.replace(r"\in", "&isin;").replace(r"\dots", "&hellip;")
    s = s.replace(r"\ll", "&lt;&lt;").replace(r"\mid", "|").replace(r"\&", "&amp;")
    s = s.replace(r"\ ", " ")
    s = re.sub(r"\\text\{([^}]*)\}", r"<span class='math-txt'>\1</span>", s)
    s = re.sub(r"\\ln", "ln", s)
    s = re.sub(r"\\max", "max", s)

    # Balanced-brace \frac / \dfrac replacement
    def replace_fracs(text: str) -> str:
        while True:
            m = re.search(r"\\d?frac\{", text)
            if not m:
                return text
            def grab_group(start_brace: int) -> tuple[str, int]:
                depth = 0
                for idx in range(start_brace, len(text)):
                    if text[idx] == "{":
                        depth += 1
                    elif text[idx] == "}":
                        depth -= 1
                        if depth == 0:
                            return text[start_brace + 1 : idx], idx + 1
                return text[start_brace + 1 :], len(text)

            num, after_num = grab_group(m.end() - 1)
            if after_num < len(text) and text[after_num] == "{":
                den, after_den = grab_group(after_num)
                repl = f"<span class='math-frac'><span class='num'>{replace_fracs(num)}</span><span class='den'>{replace_fracs(den)}</span></span>"
                text = text[: m.start()] + repl + text[after_den:]
            else:
                return text

    s = replace_fracs(s)

    # Subscripts and superscripts
    s = re.sub(r"_\{([^}]+)\}", r"<sub>\1</sub>", s)
    s = re.sub(r"\^\{([^}]+)\}", r"<sup>\1</sup>", s)
    s = re.sub(r"_([A-Za-z0-9])", r"<sub>\1</sub>", s)
    s = re.sub(r"\^([A-Za-z0-9])", r"<sup>\1</sup>", s)
    return s


def render_inline(text: str) -> str:
    """Render inline Markdown (code, math, links, bold, italic)."""
    placeholders: list[str] = []

    def stash(fragment: str) -> str:
        idx = len(placeholders)
        placeholders.append(fragment)
        return f"\x00PH{idx}\x00"

    # Inline code first so contents aren't touched
    def repl_code(m: re.Match[str]) -> str:
        return stash(f"<code>{html.escape(m.group(1))}</code>")

    text = re.sub(r"`([^`]+)`", repl_code, text)

    # Inline math $...$
    def repl_math(m: re.Match[str]) -> str:
        return stash(f"<span class='math-inline'>{render_math_html(m.group(1))}</span>")

    text = re.sub(r"\$([^$\n]+)\$", repl_math, text)

    # Markdown links [label](href)
    def repl_link(m: re.Match[str]) -> str:
        label = render_inline(m.group(1))
        href = m.group(2).strip()
        target = ' target="_blank" rel="noopener"' if href.startswith("http") else ""
        return stash(f'<a href="{html.escape(href, quote=True)}"{target}>{label}</a>')

    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", repl_link, text)

    text = html.escape(text)
    text = re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", text)
    text = re.sub(r"(?<!\*)\*([^*]+)\*(?!\*)", r"<em>\1</em>", text)
    text = text.replace(" -&gt; ", " &rarr; ")

    for idx in range(len(placeholders) - 1, -1, -1):
        text = text.replace(f"\x00PH{idx}\x00", placeholders[idx])
    return text


def split_table_row(line: str) -> list[str]:
    stripped = line.strip()
    if stripped.startswith("|"):
        stripped = stripped[1:]
    if stripped.endswith("|"):
        stripped = stripped[:-1]
    return [cell.strip().replace(r"\|", "|") for cell in re.split(r"(?<!\\)\|", stripped)]


def parse_markdown(md_text: str) -> tuple[str, list[dict]]:
    lines = md_text.splitlines()
    out: list[str] = []
    toc: list[dict] = []
    i = 0
    n = len(lines)
    in_section = False
    skip_toc_block = False

    def close_section() -> None:
        nonlocal in_section
        if in_section:
            out.append("</section>")
            in_section = False

    while i < n:
        line = lines[i]
        stripped = line.strip()

        # Skip the markdown's manual Table of Contents section (sidebar replaces it)
        if re.match(r"^##\s+Table of Contents\s*$", stripped):
            skip_toc_block = True
            i += 1
            continue
        if skip_toc_block:
            if stripped == "---" or stripped.startswith("## "):
                skip_toc_block = False
                if stripped == "---":
                    i += 1
                    continue
            else:
                i += 1
                continue

        # Blank line
        if not stripped:
            i += 1
            continue

        # Horizontal rule
        if stripped == "---":
            i += 1
            continue

        # Fenced code block
        if stripped.startswith("```"):
            lang = stripped[3:].strip() or "text"
            code_lines = []
            i += 1
            while i < n and not lines[i].strip().startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1  # consume closing fence
            code_body = html.escape("\n".join(code_lines))
            is_diagram = lang == "text" and ("+---" in code_body or "|   " in code_body)
            cls = "code-block diagram-block" if is_diagram else "code-block"
            badge = "ARCHITECTURE" if is_diagram else lang.upper()
            out.append(
                f'<div class="{cls}"><div class="code-head"><span class="code-lang">{html.escape(badge)}</span>'
                f'<button class="copy-btn" type="button" onclick="copyCode(this)">Copy</button></div>'
                f'<pre><code>{code_body}</code></pre></div>'
            )
            continue

        # Display math $$...$$
        if stripped.startswith("$$"):
            math_lines = [stripped[2:]]
            if math_lines[0].endswith("$$") and len(stripped) > 4:
                expr = math_lines[0][:-2]
                i += 1
            else:
                i += 1
                while i < n and not lines[i].strip().endswith("$$"):
                    math_lines.append(lines[i])
                    i += 1
                if i < n:
                    math_lines.append(lines[i].strip()[:-2])
                    i += 1
                expr = "\n".join(math_lines)
            out.append(f'<div class="math-block">{render_math_html(expr)}</div>')
            continue

        # Headings
        hm = re.match(r"^(#{1,4})\s+(.+)$", stripped)
        if hm:
            level = len(hm.group(1))
            raw_title = hm.group(2).strip()
            slug = slugify(raw_title)
            title_html = render_inline(raw_title)
            if level == 1:
                i += 1
                continue  # Rendered in hero banner
            if level == 2:
                close_section()
                toc_title = plain_title(raw_title)
                out.append(f'<section class="wiki-section" id="{slug}" data-title="{html.escape(toc_title, quote=True)}">')
                in_section = True
                toc.append({"level": 2, "id": slug, "title": toc_title, "children": []})
                anchor = f'<a class="h-anchor" href="#{slug}" aria-label="Link to section">#</a>'
                out.append(f'<h2>{title_html}{anchor}</h2>')
            else:
                if level == 3 and toc:
                    toc[-1]["children"].append({"id": slug, "title": plain_title(raw_title)})
                anchor = f'<a class="h-anchor" href="#{slug}" aria-label="Link to section">#</a>'
                out.append(f'<h{level} id="{slug}">{title_html}{anchor}</h{level}>')
            i += 1
            continue

        # Blockquote
        if stripped.startswith(">"):
            bq_lines = []
            while i < n and lines[i].strip().startswith(">"):
                bq_lines.append(lines[i].strip().lstrip(">").strip())
                i += 1
            out.append(f'<blockquote><p>{render_inline(" ".join(bq_lines))}</p></blockquote>')
            continue

        # GFM Table
        if "|" in line and i + 1 < n and re.match(r"^\s*\|?[\s:|-]+\|[\s:|-]*$", lines[i + 1]):
            headers = split_table_row(line)
            align_cells = split_table_row(lines[i + 1])
            aligns = []
            for ac in align_cells:
                if ac.startswith(":") and ac.endswith(":"):
                    aligns.append("center")
                elif ac.endswith(":"):
                    aligns.append("right")
                else:
                    aligns.append("left")
            i += 2
            rows = []
            while i < n and "|" in lines[i] and lines[i].strip():
                rows.append(split_table_row(lines[i]))
                i += 1

            thead = "".join(
                f'<th style="text-align:{aligns[c] if c < len(aligns) else "left"}">{render_inline(h)}</th>'
                for c, h in enumerate(headers)
            )
            tbody_rows = []
            for r in rows:
                tds = "".join(
                    f'<td style="text-align:{aligns[c] if c < len(aligns) else "left"}">{render_inline(val)}</td>'
                    for c, val in enumerate(r)
                )
                tbody_rows.append(f"<tr>{tds}</tr>")
            out.append(
                f'<div class="table-wrap"><table><thead><tr>{thead}</tr></thead>'
                f'<tbody>{"".join(tbody_rows)}</tbody></table></div>'
            )
            continue

        # Lists (unordered & ordered, supporting loose blank lines & 1 level of nested sub-bullets)
        if re.match(r"^(\s*)([-*]|\d+\.)\s+", line):
            is_ol = bool(re.match(r"^\s*\d+\.\s+", line))
            tag = "ol" if is_ol else "ul"
            top_pat = r"^\d+\.\s+(.+)$" if is_ol else r"^[-*]\s+(.+)$"
            items_html: list[str] = []
            while i < n:
                cur = lines[i]
                if not cur.strip():
                    # Keep loose list items of the same kind inside one <ol>/<ul>
                    j = i + 1
                    while j < n and not lines[j].strip():
                        j += 1
                    if j < n and (re.match(top_pat, lines[j]) or re.match(r"^  +([-*])\s+(.+)$", lines[j])):
                        i = j
                        continue
                    break
                m_sub = re.match(r"^  +([-*])\s+(.+)$", cur)
                m_top = re.match(top_pat, cur)
                if m_sub and items_html:
                    sub_text = render_inline(m_sub.group(2).strip())
                    if "</ul></li>" in items_html[-1]:
                        items_html[-1] = items_html[-1].replace("</ul></li>", f"<li>{sub_text}</li></ul></li>")
                    else:
                        items_html[-1] = items_html[-1].replace("</li>", f"<ul><li>{sub_text}</li></ul></li>")
                    i += 1
                elif m_top:
                    parts: list[str] = []
                    text_buf: list[str] = [m_top.group(1).strip()]

                    def flush_text() -> None:
                        if text_buf:
                            parts.append(render_inline(" ".join(text_buf)))
                            text_buf.clear()

                    i += 1
                    # Attach indented display math, code blocks, or continuation lines in source order
                    while i < n and lines[i].startswith("  ") and not re.match(r"^  +([-*]|\d+\.)\s+", lines[i]):
                        sub_s = lines[i].strip()
                        if sub_s.startswith("$$") and sub_s.endswith("$$"):
                            flush_text()
                            parts.append(f'<div class="math-block">{render_math_html(sub_s[2:-2])}</div>')
                        elif sub_s.startswith("```"):
                            flush_text()
                            lang = sub_s[3:].strip() or "text"
                            code_lines = []
                            i += 1
                            while i < n and not lines[i].strip().startswith("```"):
                                code_lines.append(lines[i].lstrip())
                                i += 1
                            parts.append(
                                f'<div class="code-block"><div class="code-head"><span class="code-lang">{html.escape(lang.upper())}</span>'
                                f'<button class="copy-btn" type="button" onclick="copyCode(this)">Copy</button></div>'
                                f'<pre><code>{html.escape(chr(10).join(code_lines))}</code></pre></div>'
                            )
                        elif sub_s:
                            text_buf.append(sub_s)
                        i += 1
                    flush_text()
                    items_html.append(f"<li>{''.join(parts)}</li>")
                else:
                    break
            out.append(f"<{tag}>{''.join(items_html)}</{tag}>")
            continue

        # Paragraph
        para_lines = [stripped]
        i += 1
        while (
            i < n
            and lines[i].strip()
            and not lines[i].strip().startswith(("#", ">", "```", "$$", "---"))
            and not re.match(r"^([-*]|\d+\.)\s+", lines[i].strip())
            and not ("|" in lines[i] and i + 1 < n and re.match(r"^\s*\|?[\s:|-]+\|[\s:|-]*$", lines[i + 1]))
        ):
            para_lines.append(lines[i].strip())
            i += 1
        out.append(f"<p>{render_inline(' '.join(para_lines))}</p>")

    close_section()
    return "\n".join(out), toc


def build_sidebar_toc(toc: list[dict]) -> str:
    parts = []
    for item in toc:
        children_html = ""
        if item["children"]:
            sub = "".join(
                f'<li><a class="toc-sub" href="#{c["id"]}">{html.escape(c["title"])}</a></li>'
                for c in item["children"]
            )
            children_html = f'<ul class="toc-children">{sub}</ul>'
        parts.append(
            f'<li class="toc-group"><a class="toc-main" href="#{item["id"]}">{html.escape(item["title"])}</a>{children_html}</li>'
        )
    return "\n".join(parts)


INTERACTIVE_LAB_HTML = r"""
<section class="wiki-section lab-section" id="interactive-hardware-lab" data-title="Interactive Hardware Lab: USB Wire Inspector & DAC/PDC Calculator">
  <h2>Interactive Hardware Lab: USB Wire Inspector &amp; DAC/PDC Calculator<a class="h-anchor" href="#interactive-hardware-lab" aria-label="Link to section">#</a></h2>
  <p class="lab-intro">Binary-verified reference tools derived directly from <code>AFB16usb.sys</code>, <code>afb16.dll</code>, and <code>afb16_winusb.c</code>. Click any byte region in the USB Isochronous frame map or dial parameters below to verify exact 16-bit DAC words and PDC latency.</p>

  <div class="lab-grid">
    <!-- 1. USB Wire Frame Byte Inspector -->
    <div class="lab-card">
      <div class="lab-card-head">
        <h3>1 ms USB 2.0 Isochronous Frame Map</h3>
        <div class="seg-toggle" role="tablist">
          <button type="button" class="seg-btn active" id="btnOutFrame" onclick="selectFrameType('out')">OUT · 1,580 B (0x62C)</button>
          <button type="button" class="seg-btn" id="btnInFrame" onclick="selectFrameType('in')">IN · 1,536 B (0x600)</button>
        </div>
      </div>
      <div id="frameMapBar" class="frame-bar"></div>
      <div id="frameDetail" class="frame-detail"></div>
    </div>

    <!-- 2. DAC & PDC Calculator -->
    <div class="lab-card">
      <div class="lab-card-head">
        <h3>CV DAC Curves &amp; PDC Latency Calculator</h3>
        <span class="lab-tag">12-Point Factory Table</span>
      </div>
      <div class="calc-grid">
        <label>
          <span>Cutoff Pitch (MIDI <strong id="lblMidi">69.0</strong> · <strong id="lblHz">440.0 Hz</strong>)</span>
          <input type="range" id="rngMidi" min="12" max="135" step="0.5" value="69" oninput="updateCalc()">
        </label>
        <label>
          <span>Resonance (<strong id="lblRes">0.50</strong>)</span>
          <input type="range" id="rngRes" min="0" max="1" step="0.01" value="0.50" oninput="updateCalc()">
        </label>
        <label>
          <span>Overdrive VCA (<strong id="lblDrive">0.25</strong> · <strong id="lblDriveDb">+13.5 dB</strong>)</span>
          <input type="range" id="rngDrive" min="0" max="1" step="0.01" value="0.25" oninput="updateCalc()">
        </label>
        <div class="calc-row-3">
          <label>
            <span>Host Rate (Hz)</span>
            <select id="selSr" onchange="updateCalc()">
              <option value="44100">44,100</option>
              <option value="48000" selected>48,000</option>
              <option value="88200">88,200</option>
              <option value="96000">96,000</option>
              <option value="192000">192,000</option>
            </select>
          </label>
          <label>
            <span>Block Size</span>
            <select id="selBlk" onchange="updateCalc()">
              <option value="64">64</option>
              <option value="128">128</option>
              <option value="256">256</option>
              <option value="512" selected>512</option>
              <option value="1024">1024</option>
              <option value="2048">2048</option>
            </select>
          </label>
          <label>
            <span>CPL Latency</span>
            <input type="number" id="numLat" min="16" max="128" step="2" value="64" oninput="updateCalc()">
          </label>
        </div>
      </div>
      <div class="calc-readouts">
        <div class="readout"><span class="ro-k">Cutoff DAC</span><span class="ro-v" id="outCutDac">0x4E96</span><span class="ro-s" id="outCutDec">20,118</span></div>
        <div class="readout"><span class="ro-k">Resonance DAC</span><span class="ro-v" id="outResDac">0x6FC9</span><span class="ro-s" id="outResNote">Linear</span></div>
        <div class="readout"><span class="ro-k">Drive VCA DAC</span><span class="ro-v" id="outDrvDac">0x26AE</span><span class="ro-s" id="outDrvNote">Warmth</span></div>
        <div class="readout accent"><span class="ro-k">AFBGetLatency()</span><span class="ro-v" id="outPdc">4,273 smp</span><span class="ro-s" id="outPdcMs">89.0 ms</span></div>
      </div>
    </div>
  </div>
</section>
"""


HTML_TEMPLATE = r"""<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Waldorf AFB16 — Master Engineering Compendium &amp; Preservation Wiki</title>
<style>
:root {
  --bg: #111317;
  --bg-elev: #181b21;
  --bg-card: #1d2129;
  --bg-code: #14171d;
  --border: #2b313d;
  --text: #e6e9ef;
  --text-muted: #9aa3b2;
  --heading: #f5f7fb;
  --ruby: #dc2638;
  --ruby-soft: rgba(220, 38, 56, 0.14);
  --copper: #d18252;
  --copper-soft: rgba(209, 130, 82, 0.14);
  --cyan: #48b8d0;
  --shadow: 0 8px 28px rgba(0, 0, 0, 0.35);
  --mono: ui-monospace, "Cascadia Code", "JetBrains Mono", Consolas, monospace;
  --sans: -apple-system, BlinkMacSystemFont, "Segoe UI", Inter, Roboto, Helvetica, Arial, sans-serif;
}
html[data-theme="light"] {
  --bg: #f6f7f9;
  --bg-elev: #ffffff;
  --bg-card: #ffffff;
  --bg-code: #f0f2f6;
  --border: #d8dee8;
  --text: #1f2430;
  --text-muted: #586274;
  --heading: #10141d;
  --ruby: #c41e2e;
  --ruby-soft: rgba(196, 30, 46, 0.09);
  --copper: #a85c2d;
  --copper-soft: rgba(168, 92, 45, 0.10);
  --cyan: #0f7890;
  --shadow: 0 6px 20px rgba(16, 20, 29, 0.08);
}
* { box-sizing: border-box; }
html { scroll-behavior: smooth; }
body {
  margin: 0;
  font-family: var(--sans);
  background: var(--bg);
  color: var(--text);
  line-height: 1.65;
  font-size: 15px;
}

/* Signature AFB16 Red Acrylic Top Bar */
.acrylic-bar {
  position: fixed;
  top: 0; left: 0; right: 0;
  height: 4px;
  background: linear-gradient(90deg, #8e111d 0%, var(--ruby) 35%, #ff4757 50%, var(--ruby) 65%, #8e111d 100%);
  z-index: 1000;
}

.layout {
  display: grid;
  grid-template-columns: 300px minmax(0, 1fr);
  min-height: 100vh;
  padding-top: 4px;
}

/* Sidebar */
.sidebar {
  position: sticky;
  top: 4px;
  height: calc(100vh - 4px);
  overflow-y: auto;
  background: var(--bg-elev);
  border-right: 1px solid var(--border);
  padding: 20px 16px 32px;
  display: flex;
  flex-direction: column;
  gap: 14px;
}
.brand {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  padding-bottom: 12px;
  border-bottom: 1px solid var(--border);
}
.brand-title {
  font-weight: 700;
  letter-spacing: 0.06em;
  font-size: 13px;
  text-transform: uppercase;
  color: var(--heading);
}
.brand-sub {
  display: block;
  font-size: 11px;
  color: var(--text-muted);
  font-weight: 400;
  letter-spacing: 0.02em;
  text-transform: none;
  margin-top: 2px;
}
.theme-btn {
  background: var(--bg-card);
  border: 1px solid var(--border);
  color: var(--text);
  border-radius: 6px;
  padding: 5px 9px;
  font-size: 12px;
  cursor: pointer;
}
.theme-btn:hover { border-color: var(--ruby); }

.search-wrap { position: relative; }
.search-input {
  width: 100%;
  background: var(--bg);
  border: 1px solid var(--border);
  border-radius: 7px;
  color: var(--text);
  padding: 8px 34px 8px 11px;
  font-size: 13px;
  outline: none;
}
.search-input:focus { border-color: var(--ruby); box-shadow: 0 0 0 2px var(--ruby-soft); }
.search-kbd {
  position: absolute;
  right: 8px;
  top: 50%;
  transform: translateY(-50%);
  font-family: var(--mono);
  font-size: 11px;
  color: var(--text-muted);
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 0 5px;
  pointer-events: none;
}
.search-meta {
  display: none;
  justify-content: space-between;
  align-items: center;
  font-size: 12px;
  color: var(--text-muted);
  margin-top: 6px;
}
.search-meta.visible { display: flex; }
.search-nav button {
  background: var(--bg-card);
  border: 1px solid var(--border);
  color: var(--text);
  border-radius: 4px;
  padding: 2px 7px;
  font-size: 11px;
  cursor: pointer;
  margin-left: 4px;
}

.toc-list, .toc-children { list-style: none; margin: 0; padding: 0; }
.toc-group { margin-bottom: 4px; }
.toc-main {
  display: block;
  padding: 5px 8px;
  border-radius: 6px;
  color: var(--text);
  text-decoration: none;
  font-size: 13px;
  font-weight: 500;
  border-left: 2px solid transparent;
}
.toc-main:hover { background: var(--bg-card); }
.toc-main.active {
  background: var(--ruby-soft);
  color: var(--heading);
  border-left-color: var(--ruby);
}
.toc-children { padding-left: 14px; margin-top: 2px; }
.toc-sub {
  display: block;
  padding: 3px 8px;
  font-size: 12px;
  color: var(--text-muted);
  text-decoration: none;
  border-radius: 4px;
}
.toc-sub:hover { color: var(--text); background: var(--bg-card); }
.toc-lab { color: var(--copper); font-weight: 600; }

/* Main Content */
.main {
  max-width: 1040px;
  width: 100%;
  margin: 0 auto;
  padding: 32px 44px 80px;
}

/* Hero Banner */
.hero {
  background: linear-gradient(135deg, var(--bg-elev) 0%, var(--bg-card) 100%);
  border: 1px solid var(--border);
  border-left: 4px solid var(--ruby);
  border-radius: 10px;
  padding: 26px 28px;
  margin-bottom: 28px;
  box-shadow: var(--shadow);
}
.hero-kicker {
  font-family: var(--mono);
  font-size: 11px;
  letter-spacing: 0.12em;
  text-transform: uppercase;
  color: var(--ruby);
  margin-bottom: 8px;
}
.hero h1 {
  margin: 0 0 10px;
  font-size: 28px;
  line-height: 1.2;
  color: var(--heading);
  letter-spacing: -0.015em;
}
.hero p { margin: 0 0 16px; color: var(--text-muted); max-width: 78ch; }
.hero-chips {
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
}
.chip {
  font-family: var(--mono);
  font-size: 11.5px;
  padding: 4px 9px;
  border-radius: 5px;
  background: var(--bg);
  border: 1px solid var(--border);
  color: var(--text);
}
.chip.ruby { border-color: var(--ruby); color: var(--ruby); background: var(--ruby-soft); }
.chip.copper { border-color: var(--copper); color: var(--copper); background: var(--copper-soft); }

/* Sections & Typography */
.wiki-section {
  margin-bottom: 42px;
  padding-bottom: 26px;
  border-bottom: 1px solid var(--border);
}
h2 {
  font-size: 21px;
  color: var(--heading);
  margin: 0 0 14px;
  padding-top: 8px;
  letter-spacing: -0.01em;
}
h3 {
  font-size: 16.5px;
  color: var(--heading);
  margin: 22px 0 10px;
}
h4 {
  font-size: 14.5px;
  color: var(--copper);
  margin: 16px 0 8px;
}
.h-anchor {
  margin-left: 8px;
  color: var(--text-muted);
  text-decoration: none;
  opacity: 0;
  font-weight: 400;
}
h2:hover .h-anchor, h3:hover .h-anchor, h4:hover .h-anchor { opacity: 0.85; }
a { color: var(--cyan); text-decoration: none; }
a:hover { text-decoration: underline; }
code {
  font-family: var(--mono);
  font-size: 0.88em;
  background: var(--bg-code);
  border: 1px solid var(--border);
  border-radius: 4px;
  padding: 1px 5px;
}
blockquote {
  margin: 14px 0;
  padding: 10px 16px;
  border-left: 3px solid var(--copper);
  background: var(--copper-soft);
  border-radius: 0 6px 6px 0;
}
blockquote p { margin: 0; }
ul, ol { padding-left: 22px; margin: 8px 0 14px; }
li { margin-bottom: 6px; }

/* Code & Diagrams */
.code-block {
  margin: 14px 0 18px;
  border: 1px solid var(--border);
  border-radius: 8px;
  overflow: hidden;
  background: var(--bg-code);
}
.code-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  padding: 6px 12px;
  background: var(--bg-elev);
  border-bottom: 1px solid var(--border);
  font-family: var(--mono);
  font-size: 11px;
  color: var(--text-muted);
}
.copy-btn {
  background: transparent;
  border: 1px solid var(--border);
  color: var(--text-muted);
  border-radius: 4px;
  padding: 2px 8px;
  font-size: 11px;
  cursor: pointer;
}
.copy-btn:hover { color: var(--text); border-color: var(--ruby); }
.code-block pre {
  margin: 0;
  padding: 14px 16px;
  overflow-x: auto;
  font-family: var(--mono);
  font-size: 12.5px;
  line-height: 1.5;
}
.code-block pre code { background: none; border: none; padding: 0; font-size: inherit; }
.diagram-block pre { color: var(--copper); font-size: 12px; }

/* Tables */
.table-wrap {
  overflow-x: auto;
  margin: 14px 0 18px;
  border: 1px solid var(--border);
  border-radius: 8px;
  background: var(--bg-elev);
}
table { width: 100%; border-collapse: collapse; font-size: 13.5px; }
th, td { padding: 9px 12px; border-bottom: 1px solid var(--border); vertical-align: top; }
thead th {
  background: var(--bg-card);
  color: var(--heading);
  font-weight: 600;
  font-size: 12.5px;
  text-transform: uppercase;
  letter-spacing: 0.03em;
}
tbody tr:last-child td { border-bottom: none; }
tbody tr:hover { background: rgba(128, 128, 128, 0.05); }

/* Offline Math Styling */
.math-block {
  margin: 12px 0;
  padding: 12px 16px;
  background: var(--bg-code);
  border: 1px solid var(--border);
  border-radius: 7px;
  font-family: Georgia, "Times New Roman", serif;
  font-size: 15.5px;
  overflow-x: auto;
  display: flex;
  align-items: center;
  gap: 6px;
}
.math-inline { font-family: Georgia, "Times New Roman", serif; font-style: italic; }
.math-txt { font-family: var(--sans); font-style: normal; font-size: 0.9em; }
.math-frac { display: inline-flex; flex-direction: column; text-align: center; vertical-align: middle; margin: 0 3px; font-size: 0.9em; }
.math-frac .num { border-bottom: 1px solid var(--text); padding: 0 4px 1px; }
.math-frac .den { padding: 1px 4px 0; }
.math-brace { font-size: 2.2em; line-height: 1; font-weight: 200; }
.math-cases { width: auto; border: none; }
.math-cases td { border: none; padding: 3px 10px; }
.math-cases .case-cond { color: var(--text-muted); font-style: italic; }

/* Interactive Hardware Lab */
.lab-grid { display: grid; grid-template-columns: 1fr; gap: 18px; }
.lab-card {
  background: var(--bg-elev);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 18px 20px;
}
.lab-card-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  flex-wrap: wrap;
  gap: 10px;
  margin-bottom: 14px;
}
.lab-card-head h3 { margin: 0; font-size: 15.5px; }
.lab-tag {
  font-family: var(--mono);
  font-size: 11px;
  color: var(--copper);
  background: var(--copper-soft);
  border: 1px solid var(--copper);
  padding: 2px 8px;
  border-radius: 4px;
}
.seg-toggle { display: inline-flex; border: 1px solid var(--border); border-radius: 6px; overflow: hidden; }
.seg-btn {
  background: var(--bg);
  color: var(--text-muted);
  border: none;
  padding: 5px 11px;
  font-family: var(--mono);
  font-size: 11.5px;
  cursor: pointer;
}
.seg-btn.active { background: var(--ruby); color: #fff; }
.frame-bar {
  display: flex;
  flex-wrap: wrap;
  gap: 6px;
  margin-bottom: 12px;
}
.frame-seg {
  flex: 1 1 auto;
  min-width: 90px;
  padding: 8px 10px;
  border-radius: 6px;
  border: 1px solid var(--border);
  background: var(--bg-card);
  cursor: pointer;
  text-align: left;
  color: var(--text);
  font-family: var(--mono);
  font-size: 11.5px;
}
.frame-seg:hover, .frame-seg.active {
  border-color: var(--ruby);
  background: var(--ruby-soft);
}
.frame-seg .f-off { display: block; font-size: 10px; color: var(--text-muted); }
.frame-detail {
  background: var(--bg-code);
  border: 1px solid var(--border);
  border-radius: 7px;
  padding: 12px 14px;
  font-size: 13px;
}
.calc-grid { display: grid; gap: 12px; margin-bottom: 14px; }
.calc-grid label { display: flex; flex-direction: column; gap: 4px; font-size: 12.5px; color: var(--text-muted); }
.calc-grid label strong { color: var(--heading); font-family: var(--mono); }
.calc-grid input[type="range"] { width: 100%; accent-color: var(--ruby); }
.calc-row-3 { display: grid; grid-template-columns: repeat(3, 1fr); gap: 10px; }
.calc-row-3 select, .calc-row-3 input {
  background: var(--bg);
  color: var(--text);
  border: 1px solid var(--border);
  border-radius: 5px;
  padding: 6px 8px;
  font-family: var(--mono);
  font-size: 12.5px;
}
.calc-readouts {
  display: grid;
  grid-template-columns: repeat(4, 1fr);
  gap: 10px;
}
.readout {
  background: var(--bg-code);
  border: 1px solid var(--border);
  border-radius: 7px;
  padding: 10px 12px;
  display: flex;
  flex-direction: column;
}
.readout.accent { border-color: var(--copper); background: var(--copper-soft); }
.ro-k { font-size: 11px; color: var(--text-muted); text-transform: uppercase; letter-spacing: 0.04em; }
.ro-v { font-family: var(--mono); font-size: 16px; font-weight: 700; color: var(--heading); margin: 2px 0; }
.ro-s { font-family: var(--mono); font-size: 11px; color: var(--text-muted); }

/* Search Highlights */
mark.wiki-hit {
  background: #f59e0b;
  color: #111;
  border-radius: 2px;
  padding: 0 2px;
}
mark.wiki-hit.current {
  background: var(--ruby);
  color: #fff;
  outline: 2px solid var(--ruby);
}

/* Mobile drawer */
.mobile-toggle {
  display: none;
  position: fixed;
  bottom: 18px;
  right: 18px;
  z-index: 999;
  background: var(--ruby);
  color: #fff;
  border: none;
  border-radius: 24px;
  padding: 10px 16px;
  font-weight: 600;
  box-shadow: var(--shadow);
  cursor: pointer;
}
@media (max-width: 960px) {
  .layout { grid-template-columns: 1fr; }
  .sidebar {
    position: fixed;
    left: -320px;
    top: 4px;
    width: 300px;
    z-index: 950;
    transition: left 0.2s ease;
    box-shadow: var(--shadow);
  }
  .sidebar.open { left: 0; }
  .mobile-toggle { display: block; }
  .main { padding: 24px 18px 80px; }
  .calc-readouts { grid-template-columns: repeat(2, 1fr); }
}
@media print {
  .acrylic-bar, .sidebar, .mobile-toggle, .copy-btn, .lab-section { display: none !important; }
  .layout { display: block; }
  .main { max-width: none; padding: 0; }
  body { background: #fff; color: #000; }
}
</style>
</head>
<body>
<div class="acrylic-bar"></div>
<button class="mobile-toggle" type="button" onclick="document.getElementById('sidebar').classList.toggle('open')">Menu</button>

<div class="layout">
  <aside class="sidebar" id="sidebar">
    <div class="brand">
      <div>
        <span class="brand-title">Waldorf AFB16 Wiki</span>
        <span class="brand-sub">Master Compendium · VID 12E6 / PID 0012</span>
      </div>
      <button class="theme-btn" type="button" id="themeBtn" onclick="toggleTheme()">Light</button>
    </div>

    <div class="search-wrap">
      <input type="search" id="wikiSearch" class="search-input" placeholder="Search registers, CCs, API, DSP..." autocomplete="off">
      <span class="search-kbd">/</span>
      <div class="search-meta" id="searchMeta">
        <span id="searchCount">0 matches</span>
        <span class="search-nav">
          <button type="button" onclick="stepHit(-1)">&uarr;</button>
          <button type="button" onclick="stepHit(1)">&darr;</button>
        </span>
      </div>
    </div>

    <nav aria-label="Compendium Contents">
      <ul class="toc-list">
        <li class="toc-group"><a class="toc-main toc-lab" href="#interactive-hardware-lab">&#9881; Interactive Hardware Lab</a></li>
        __SIDEBAR_TOC__
      </ul>
    </nav>
  </aside>

  <main class="main" id="wikiContent">
    <header class="hero">
      <div class="hero-kicker">Waldorf-Music AG (2003) &middot; Open Preservation &amp; x64 Revival Archive</div>
      <h1>Waldorf AFB16 — Master Engineering Compendium</h1>
      <p>Complete single-file wiki consolidating hardware &amp; REV 1.4 PCB documentation, USB 2.0 Isochronous wire-protocol forensics, the NEC/PCMCIA <code>ASAP</code> bug root cause, reconstructed 28-export C/C++ SDK, Windows 10/11 x64/x86 WinUSB runtime, 2003 VST suite (ROT, Messing, PPG Red + MIDI CC maps), and the 16-channel <strong>KUPFER</strong> workstation.</p>
      <div class="hero-chips">
        <span class="chip ruby">USB 2.0 HS · VID_12E6&amp;PID_0012</span>
        <span class="chip">16 Discrete Analog Filters + +54 dB VCAs</span>
        <span class="chip">28 SDK &amp; CPL Exports (0x16111964)</span>
        <span class="chip copper">KUPFER x64 VST3 / VST2 / Standalone</span>
        <span class="chip">Source: docs/AFB16_Compendium.md</span>
      </div>
    </header>

    __INTERACTIVE_LAB__
    __BODY_HTML__
  </main>
</div>

<script>
// === Theme toggle ===
(function initTheme() {
  const saved = localStorage.getItem('afb16_wiki_theme') || 'dark';
  document.documentElement.setAttribute('data-theme', saved);
  document.getElementById('themeBtn').textContent = saved === 'dark' ? 'Light' : 'Dark';
})();
function toggleTheme() {
  const cur = document.documentElement.getAttribute('data-theme');
  const next = cur === 'dark' ? 'light' : 'dark';
  document.documentElement.setAttribute('data-theme', next);
  localStorage.setItem('afb16_wiki_theme', next);
  document.getElementById('themeBtn').textContent = next === 'dark' ? 'Light' : 'Dark';
}

// === Copy buttons ===
function copyCode(btn) {
  const code = btn.closest('.code-block').querySelector('pre code').innerText;
  navigator.clipboard.writeText(code).then(() => {
    const old = btn.textContent;
    btn.textContent = 'Copied';
    setTimeout(() => { btn.textContent = old; }, 1200);
  });
}

// === Interactive USB Wire Frame Inspector ===
const FRAME_DATA = {
  out: [
    { off: '+0x000', sz: '2 B', name: 'Sync', desc: '<code>uint16_t</code> Frame Sync: <code>0xAFB0 | (frameIdx &amp; 7)</code> &rarr; cycles <code>0xAFB0 .. 0xAFB7</code>.' },
    { off: '+0x002', sz: '2 B', name: 'Samples', desc: '<code>uint16_t</code> Frame PCM count: <code>44 (0x002C)</code> or <code>45 (0x002D)</code> governed by the 44.1 kHz FIFO PLL (nominal accumulator <code>900</code>).' },
    { off: '+0x004', sz: '2 B', name: 'SlopeMask', desc: '<code>uint16_t</code> 16-bit hardware slope relay/switch mask: bit <code>ch = 0</code> selects <strong>24 dB/oct</strong> (4-pole); bit <code>ch = 1</code> selects <strong>12 dB/oct</strong> (2-pole).' },
    { off: '+0x006', sz: '2 B', name: 'Reserved', desc: '<code>uint16_t</code> Reserved header word, always <code>0x0000</code>.' },
    { off: '+0x008', sz: '2 B', name: 'CtrlMode', desc: '<code>uint16_t</code> Control flags: <code>0x0000</code> normal audio, <code>0x0001</code> self-osc tuning, <code>0x0003</code> trimpot cal triangle, <code>0x0007</code> latch 20 packed trimpot words in Ch0 PCM.' },
    { off: '+0x00A..+0x629', sz: '1,568 B', name: '16 × Ch Blocks (98 B)', desc: '16 channel blocks (<code>ch = 0..15</code>, stride <code>0x62</code>): <code>+0x00</code> tag <code>0xDA00+ch</code>, <code>+0x02</code> Cutoff DAC, <code>+0x04</code> Resonance DAC, <code>+0x06</code> Drive VCA DAC, <code>+0x08..+0x61</code> <code>int16_t[45]</code> PCM samples. When <code>(CtrlMode &amp; 6)==6</code>, Ch0 <code>+0x08..+0x2F</code> carries <code>20 × uint16_t</code> 10-bit serial trimpot words.' },
    { off: '+0x62A', sz: '2 B', name: 'Trailer', desc: '<code>uint16_t</code> Fixed End-of-Frame sentinel: <code>0xDEAD</code>. Total frame length = <code>1,580 B (0x62C)</code> across 8 HS microframes.' }
  ],
  in: [
    { off: '+0x000', sz: '96 B', name: 'Ch 00 ADC', desc: 'Channel 0 sub-block (stride <code>0x60</code>): <code>+0x00</code> sync <code>0xAC00/0xAD00</code>, <code>+0x02</code> status, <code>+0x04</code> valid sample count (44/45), <code>+0x06..+0x5F</code> <code>int16_t[45]</code> returned analog ADC PCM.' },
    { off: '+0x060', sz: '96 B', name: 'Ch 01 + FIFO', desc: 'Channel 1 sub-block. On every 256th frame (<code>(frameIdx &amp; 0xFF) == 0</code>), when <code>+0x060 &amp; 0x7F0F == 0x2D03</code>, word <code>+0x062</code> reports live hardware FIFO depth &rarr; host scales <code>×1.25</code> and clamps to <code>[836, 990]</code>.' },
    { off: '+0x0C0..+0x5FF', sz: '1,344 B', name: 'Ch 02..15 ADC (14 × 96 B)', desc: '14 remaining contiguous <code>96</code>-byte ADC channel blocks. Validated via <code>(hdr &amp; 0xFE00) == 0xAC00</code> with destination channel <code>hdr &amp; 0x0F</code>. Total IN frame = <code>1,536 B (0x600)</code> = 8 microframes × <code>192 B</code>.' }
  ]
};

let activeFrameType = 'out';
function selectFrameType(type) {
  activeFrameType = type;
  document.getElementById('btnOutFrame').classList.toggle('active', type === 'out');
  document.getElementById('btnInFrame').classList.toggle('active', type === 'in');
  renderFrameMap(0);
}
function renderFrameMap(selIdx) {
  const segs = FRAME_DATA[activeFrameType];
  const bar = document.getElementById('frameMapBar');
  bar.innerHTML = segs.map((s, idx) =>
    `<button type="button" class="frame-seg ${idx === selIdx ? 'active' : ''}" onclick="renderFrameMap(${idx})">` +
    `<span class="f-off">${s.off} (${s.sz})</span><strong>${s.name}</strong></button>`
  ).join('');
  const cur = segs[selIdx];
  document.getElementById('frameDetail').innerHTML = `<strong>${cur.name}</strong> (${cur.off}, ${cur.sz}): ${cur.desc}`;
}
selectFrameType('out');

// === Interactive DAC & PDC Calculator ===
const FACTORY_DAC = [0x0000, 0x0000, 0x1128, 0x25A2, 0x3A1C, 0x4E96, 0x6310, 0x778A, 0x8C04, 0xA07E, 0xB4F8, 0xC972];
function hex4(v) { return '0x' + Math.max(0, Math.min(65535, Math.round(v))).toString(16).toUpperCase().padStart(4, '0'); }
function updateCalc() {
  const midi = parseFloat(document.getElementById('rngMidi').value);
  const res  = parseFloat(document.getElementById('rngRes').value);
  const drv  = parseFloat(document.getElementById('rngDrive').value);
  const sr   = parseFloat(document.getElementById('selSr').value);
  const blk  = parseInt(document.getElementById('selBlk').value, 10);
  const lat  = parseInt(document.getElementById('numLat').value, 10) || 64;

  const hz = 440.0 * Math.pow(2.0, (midi - 69.0) / 12.0);
  document.getElementById('lblMidi').textContent = midi.toFixed(1);
  document.getElementById('lblHz').textContent = hz >= 1000 ? (hz / 1000).toFixed(2) + ' kHz' : hz.toFixed(1) + ' Hz';
  document.getElementById('lblRes').textContent = res.toFixed(2);
  document.getElementById('lblDrive').textContent = drv.toFixed(2);
  document.getElementById('lblDriveDb').textContent = '+' + (drv * 54).toFixed(1) + ' dB';

  // 12-point piecewise-linear cutoff DAC
  const pos = (midi - 21.0) / 16.0 + 2.0;
  let cutDac;
  if (pos <= 0) cutDac = FACTORY_DAC[0];
  else if (pos >= 11) cutDac = FACTORY_DAC[11];
  else {
    const idx = Math.floor(pos);
    const f = pos - idx;
    cutDac = FACTORY_DAC[idx] + (FACTORY_DAC[idx + 1] - FACTORY_DAC[idx]) * f;
  }

  // Two-slope resonance DAC
  const resDac = (res < 0.893)
    ? (res / 0.893) * 0.78 * 65535.0
    : (0.78 + ((res - 0.893) / 0.107) * 0.22) * 65535.0;

  // Quartic VCA drive DAC
  const drvDac = (Math.pow(drv, 4) * 0.84 + 0.148) * 65536.0;

  // Exact AFBGetLatency()
  const ratio = 44100.0 / sr;
  const lat44k = blk * ratio * 2.0 + Math.floor(lat / 2) * 88.2 + 160.0;
  const pdc = Math.floor(lat44k / ratio);
  const pdcMs = (pdc / sr) * 1000.0;

  document.getElementById('outCutDac').textContent = hex4(cutDac);
  document.getElementById('outCutDec').textContent = Math.round(cutDac).toLocaleString();
  document.getElementById('outResDac').textContent = hex4(resDac);
  document.getElementById('outResNote').textContent = res >= 0.82 ? 'Self-Oscillating' : (res >= 0.75 ? 'Onset Zone' : 'Linear');
  document.getElementById('outDrvDac').textContent = hex4(drvDac);
  document.getElementById('outDrvNote').textContent = drv < 0.02 ? 'Unity (0 dB)' : (drv < 0.45 ? 'Soft Warmth' : (drv < 0.85 ? 'Overdrive' : 'Meltdown'));
  document.getElementById('outPdc').textContent = pdc.toLocaleString() + ' smp';
  document.getElementById('outPdcMs').textContent = pdcMs.toFixed(1) + ' ms @ ' + (sr / 1000) + 'k';
}
updateCalc();

// === Instant Full-Text Search with Highlight & Jump ===
const searchInput = document.getElementById('wikiSearch');
const searchMeta = document.getElementById('searchMeta');
const searchCount = document.getElementById('searchCount');
const contentEl = document.getElementById('wikiContent');
let hits = [];
let hitIdx = -1;

function clearHits() {
  contentEl.querySelectorAll('mark.wiki-hit').forEach(m => {
    const parent = m.parentNode;
    parent.replaceChild(document.createTextNode(m.textContent), m);
    parent.normalize();
  });
  hits = [];
  hitIdx = -1;
}

function runSearch(q) {
  clearHits();
  const term = q.trim();
  if (term.length < 2) {
    searchMeta.classList.remove('visible');
    return;
  }
  const re = new RegExp(term.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'), 'gi');
  const walker = document.createTreeWalker(contentEl, NodeFilter.SHOW_TEXT, {
    acceptNode(node) {
      if (!node.nodeValue || !node.nodeValue.trim()) return NodeFilter.FILTER_REJECT;
      const p = node.parentElement;
      if (!p || p.closest('.lab-section') || ['SCRIPT', 'STYLE', 'BUTTON', 'INPUT', 'SELECT'].includes(p.tagName)) {
        return NodeFilter.FILTER_REJECT;
      }
      return NodeFilter.FILTER_ACCEPT;
    }
  });
  const nodes = [];
  let n;
  while ((n = walker.nextNode())) nodes.push(n);

  nodes.forEach(textNode => {
    const val = textNode.nodeValue;
    if (!re.test(val)) return;
    re.lastIndex = 0;
    const frag = document.createDocumentFragment();
    let last = 0, m;
    while ((m = re.exec(val)) !== null) {
      if (m.index > last) frag.appendChild(document.createTextNode(val.slice(last, m.index)));
      const mark = document.createElement('mark');
      mark.className = 'wiki-hit';
      mark.textContent = m[0];
      frag.appendChild(mark);
      hits.push(mark);
      last = m.index + m[0].length;
    }
    if (last < val.length) frag.appendChild(document.createTextNode(val.slice(last)));
    textNode.parentNode.replaceChild(frag, textNode);
  });

  searchMeta.classList.add('visible');
  if (hits.length > 0) {
    hitIdx = 0;
    focusHit();
  } else {
    searchCount.textContent = '0 matches';
  }
}

function focusHit() {
  hits.forEach(h => h.classList.remove('current'));
  if (hitIdx >= 0 && hitIdx < hits.length) {
    hits[hitIdx].classList.add('current');
    hits[hitIdx].scrollIntoView({ behavior: 'smooth', block: 'center' });
    searchCount.textContent = `${hitIdx + 1} / ${hits.length} matches`;
  }
}
function stepHit(delta) {
  if (!hits.length) return;
  hitIdx = (hitIdx + delta + hits.length) % hits.length;
  focusHit();
}

let searchTimer = null;
searchInput.addEventListener('input', () => {
  clearTimeout(searchTimer);
  searchTimer = setTimeout(() => runSearch(searchInput.value), 160);
});
searchInput.addEventListener('keydown', e => {
  if (e.key === 'Enter') { e.preventDefault(); stepHit(e.shiftKey ? -1 : 1); }
  if (e.key === 'Escape') { searchInput.value = ''; runSearch(''); searchInput.blur(); }
});
document.addEventListener('keydown', e => {
  if ((e.key === '/' || ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k')) && document.activeElement !== searchInput) {
    e.preventDefault();
    searchInput.focus();
    searchInput.select();
  }
});

// === Sidebar ScrollSpy ===
const sections = Array.from(document.querySelectorAll('section.wiki-section'));
const tocLinks = new Map();
document.querySelectorAll('.toc-main').forEach(a => tocLinks.set(a.getAttribute('href').slice(1), a));
const obs = new IntersectionObserver(entries => {
  entries.forEach(entry => {
    if (entry.isIntersecting) {
      tocLinks.forEach(el => el.classList.remove('active'));
      const active = tocLinks.get(entry.target.id);
      if (active) active.classList.add('active');
    }
  });
}, { rootMargin: '-12% 0px -78% 0px' });
sections.forEach(s => obs.observe(s));

// Close mobile drawer on link click
document.querySelectorAll('#sidebar a').forEach(a => {
  a.addEventListener('click', () => document.getElementById('sidebar').classList.remove('open'));
});
</script>
</body>
</html>
"""


def main() -> None:
    md_text = SRC_MD.read_text(encoding="utf-8")
    body_html, toc = parse_markdown(md_text)
    sidebar_toc = build_sidebar_toc(toc)
    page = (
        HTML_TEMPLATE
        .replace("__SIDEBAR_TOC__", sidebar_toc)
        .replace("__INTERACTIVE_LAB__", INTERACTIVE_LAB_HTML)
        .replace("__BODY_HTML__", body_html)
    )
    OUT_HTML.write_text(page, encoding="utf-8")
    print(f"[+] Built {OUT_HTML} ({OUT_HTML.stat().st_size:,} bytes, {len(toc)} chapters)")


if __name__ == "__main__":
    main()
