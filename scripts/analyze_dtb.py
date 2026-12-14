#!/usr/bin/env python3
"""Analyze a Device Tree (.dtb or .dts) by splitting it into node clusters
and querying the Gemini API using $GEMINI_API_KEY.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path
from typing import List, Optional


DEFAULT_MODEL = "gemini-3.5-flash-lite"
API_BASE = "https://generativelanguage.googleapis.com/v1beta/models"


@dataclass
class DtsNode:
    name: str
    start_line: int
    end_line: int
    raw_text: str
    children: List["DtsNode"] = field(default_factory=list)


@dataclass
class NodeCluster:
    cluster_id: str
    description: str
    text: str
    node_names: List[str]


def decompile_dtb(dtb_path: Path) -> str:
    """Decompile a .dtb binary into .dts text using dtc."""
    try:
        proc = subprocess.run(
            ["dtc", "-I", "dtb", "-O", "dts", "-q", str(dtb_path)],
            capture_output=True,
            text=True,
            check=True,
        )
        return proc.stdout
    except FileNotFoundError as exc:
        raise RuntimeError(
            "dtc (Device Tree Compiler) not found in PATH. "
            "Install device-tree-compiler or pass a .dts file directly."
        ) from exc
    except subprocess.CalledProcessError as exc:
        raise RuntimeError(f"dtc failed: {exc.stderr.strip()}") from exc


def load_dts_text(input_path: Path) -> str:
    """Load DTS text from a .dts or .dtb file."""
    if not input_path.exists():
        raise FileNotFoundError(f"Input file not found: {input_path}")
    if input_path.suffix.lower() == ".dtb":
        return decompile_dtb(input_path)
    return input_path.read_text(encoding="utf-8", errors="replace")


def _count_braces_outside_strings(line: str) -> tuple[int, int]:
    """Count '{' and '}' characters outside double-quoted strings and // comments."""
    opens = 0
    closes = 0
    in_string = False
    escape = False
    i = 0
    n = len(line)
    while i < n:
        ch = line[i]
        if escape:
            escape = False
        elif ch == "\\" and in_string:
            escape = True
        elif ch == '"':
            in_string = not in_string
        elif not in_string:
            if ch == "/" and i + 1 < n and line[i + 1] == "/":
                break
            if ch == "{":
                opens += 1
            elif ch == "}":
                closes += 1
        i += 1
    return opens, closes


def parse_dts_nodes(dts_text: str) -> tuple[str, List[DtsNode]]:
    """Parse DTS text into root header properties and top-level (depth=1) nodes,
    also capturing depth=2 children for large nodes such as /soc.
    """
    lines = dts_text.splitlines()
    depth = 0
    root_header_lines: List[str] = []
    top_nodes: List[DtsNode] = []

    l1_name = ""
    l1_start = 0
    l1_lines: List[str] = []
    l1_children: List[DtsNode] = []

    l2_name = ""
    l2_start = 0
    l2_lines: List[str] = []

    node_open_re = re.compile(r"^\s*([^\s{};/][^{};]*?)\s*\{\s*(?://.*)?$")

    for lineno, line in enumerate(lines, 1):
        opens, closes = _count_braces_outside_strings(line)
        prev_depth = depth
        new_depth = prev_depth + opens - closes

        if prev_depth == 0:
            if opens > 0 and new_depth == 1:
                # Root "/" {
                root_header_lines.append(line)
            else:
                root_header_lines.append(line)
        elif prev_depth == 1:
            if opens > 0 and new_depth == 2:
                m = node_open_re.match(line)
                l1_name = m.group(1).strip() if m else line.strip().rstrip("{").strip()
                l1_start = lineno
                l1_lines = [line]
                l1_children = []
            elif new_depth == 0 and closes > 0:
                # Closing root "/" };
                pass
            else:
                root_header_lines.append(line)
        elif prev_depth >= 2:
            l1_lines.append(line)
            if prev_depth == 2 and opens > 0 and new_depth >= 3:
                m = node_open_re.match(line)
                l2_name = m.group(1).strip() if m else line.strip().rstrip("{").strip()
                l2_start = lineno
                l2_lines = [line]
            elif prev_depth >= 3:
                l2_lines.append(line)
                if new_depth == 2:
                    l1_children.append(
                        DtsNode(
                            name=l2_name,
                            start_line=l2_start,
                            end_line=lineno,
                            raw_text="\n".join(l2_lines),
                        )
                    )
                    l2_lines = []
            if new_depth == 1:
                top_nodes.append(
                    DtsNode(
                        name=l1_name,
                        start_line=l1_start,
                        end_line=lineno,
                        raw_text="\n".join(l1_lines),
                        children=l1_children,
                    )
                )
                l1_lines = []
                l1_children = []

        depth = new_depth

    return "\n".join(root_header_lines), top_nodes


def build_clusters(
    root_header: str,
    top_nodes: List[DtsNode],
    max_chars: int = 24000,
    include_symbols: bool = False,
) -> List[NodeCluster]:
    """Group DTS nodes into clusters that fit within max_chars."""
    clusters: List[NodeCluster] = []

    if root_header.strip():
        clusters.append(
            NodeCluster(
                cluster_id="root",
                description="Root properties (model, compatible, board-id)",
                text=root_header.strip(),
                node_names=["/"],
            )
        )

    pending_small: List[DtsNode] = []
    pending_chars = 0

    def flush_pending() -> None:
        nonlocal pending_small, pending_chars
        if not pending_small:
            return
        names = [n.name for n in pending_small]
        cid = names[0] if len(names) == 1 else f"misc_{len(clusters)}"
        clusters.append(
            NodeCluster(
                cluster_id=cid,
                description="Top-level nodes: " + ", ".join(names),
                text="\n\n".join(n.raw_text for n in pending_small),
                node_names=names,
            )
        )
        pending_small = []
        pending_chars = 0

    for node in top_nodes:
        if not include_symbols and node.name == "__symbols__":
            continue

        node_len = len(node.raw_text)
        if node_len <= max_chars:
            if pending_small and (pending_chars + node_len + 2 > max_chars):
                flush_pending()
            pending_small.append(node)
            pending_chars += node_len + 2
            continue

        # Large node (e.g., soc): flush small nodes first, then split by children.
        flush_pending()
        if not node.children:
            # Fallback: split by lines if no parsed children
            lines = node.raw_text.splitlines()
            part = 1
            buf: List[str] = []
            buf_len = 0
            for ln in lines:
                if buf and buf_len + len(ln) + 1 > max_chars:
                    clusters.append(
                        NodeCluster(
                            cluster_id=f"{node.name}_part{part}",
                            description=f"{node.name} (part {part})",
                            text="\n".join(buf),
                            node_names=[node.name],
                        )
                    )
                    part += 1
                    buf = []
                    buf_len = 0
                buf.append(ln)
                buf_len += len(ln) + 1
            if buf:
                clusters.append(
                    NodeCluster(
                        cluster_id=f"{node.name}_part{part}",
                        description=f"{node.name} (part {part})",
                        text="\n".join(buf),
                        node_names=[node.name],
                    )
                )
            continue

        child_buf: List[DtsNode] = []
        child_chars = 0
        part = 1

        def flush_children() -> None:
            nonlocal child_buf, child_chars, part
            if not child_buf:
                return
            cnames = [c.name for c in child_buf]
            preview = ", ".join(cnames[:4]) + ("..." if len(cnames) > 4 else "")
            clusters.append(
                NodeCluster(
                    cluster_id=f"{node.name}_cluster_{part}",
                    description=f"{node.name} cluster {part} ({len(cnames)} nodes: {preview})",
                    text=f"// Parent node: /{node.name}\n"
                    + "\n\n".join(c.raw_text for c in child_buf),
                    node_names=cnames,
                )
            )
            part += 1
            child_buf = []
            child_chars = 0

        for child in node.children:
            clen = len(child.raw_text)
            if clen > max_chars:
                flush_children()
                # Truncate extremely huge single child only if needed, or split by lines
                lines = child.raw_text.splitlines()
                sub_buf: List[str] = []
                sub_len = 0
                sub_part = 1
                for ln in lines:
                    if sub_buf and sub_len + len(ln) + 1 > max_chars:
                        clusters.append(
                            NodeCluster(
                                cluster_id=f"{node.name}_{child.name}_p{sub_part}",
                                description=f"{node.name}/{child.name} (part {sub_part})",
                                text=f"// Parent node: /{node.name}\n" + "\n".join(sub_buf),
                                node_names=[f"{node.name}/{child.name}"],
                            )
                        )
                        sub_part += 1
                        sub_buf = []
                        sub_len = 0
                    sub_buf.append(ln)
                    sub_len += len(ln) + 1
                if sub_buf:
                    clusters.append(
                        NodeCluster(
                            cluster_id=f"{node.name}_{child.name}_p{sub_part}",
                            description=f"{node.name}/{child.name} (part {sub_part})",
                            text=f"// Parent node: /{node.name}\n" + "\n".join(sub_buf),
                            node_names=[f"{node.name}/{child.name}"],
                        )
                    )
            else:
                if child_buf and (child_chars + clen + 2 > max_chars):
                    flush_children()
                child_buf.append(child)
                child_chars += clen + 2

        flush_children()

    flush_pending()
    return clusters


def call_gemini(
    api_key: str,
    model: str,
    prompt_text: str,
    max_retries: int = 3,
    timeout: int = 90,
) -> str:
    """Call Gemini generateContent REST API using urllib."""
    url = f"{API_BASE}/{model}:generateContent?key={api_key}"
    payload = {
        "contents": [{"parts": [{"text": prompt_text}]}],
        "generationConfig": {
            "temperature": 0.2,
        },
    }
    data = json.dumps(payload).encode("utf-8")
    req = urllib.request.Request(
        url,
        data=data,
        headers={"Content-Type": "application/json"},
        method="POST",
    )

    last_err: Optional[Exception] = None
    for attempt in range(1, max_retries + 1):
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                body = json.loads(resp.read().decode("utf-8"))
            candidates = body.get("candidates") or []
            if not candidates:
                raise RuntimeError(f"Empty response from Gemini: {body}")
            parts = candidates[0].get("content", {}).get("parts", [])
            return "".join(p.get("text", "") for p in parts).strip()
        except urllib.error.HTTPError as exc:
            err_body = exc.read().decode("utf-8", errors="replace")
            last_err = RuntimeError(f"HTTP {exc.code}: {err_body}")
            if exc.code in (429, 500, 502, 503, 504) and attempt < max_retries:
                time.sleep(2 ** attempt)
                continue
            raise last_err from exc
        except urllib.error.URLError as exc:
            last_err = RuntimeError(f"Network error: {exc.reason}")
            if attempt < max_retries:
                time.sleep(2 ** attempt)
                continue
            raise last_err from exc

    raise last_err or RuntimeError("Gemini API call failed")


def build_cluster_prompt(cluster: NodeCluster, user_focus: Optional[str]) -> str:
    focus = (
        user_focus
        or "Phân tích kỹ thuật cho bare-metal AArch64 OS kernel bring-up: "
        "liệt kê các node quan trọng, compatible strings, địa chỉ MMIO/RAM (reg), "
        "interrupts, clocks/power, và ghi chú hữu ích cho việc viết driver."
    )
    return (
        f"Bạn là chuyên gia phân tích Device Tree (DTB/DTS) cho hệ điều hành nhúng ARM64.\n"
        f"Hãy phân tích cụm node sau đây một cách súc tích, chính xác (chỉ nêu thông số có trong DTS).\n"
        f"Yêu cầu trọng tâm: {focus}\n\n"
        f"=== CỤM NODE: {cluster.cluster_id} ===\n"
        f"Mô tả: {cluster.description}\n\n"
        f"```dts\n{cluster.text}\n```"
    )


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Analyze a DTB/DTS file by node clusters using Gemini API ($GEMINI_API_KEY)."
    )
    parser.add_argument("input", type=Path, help="Path to .dtb or .dts file")
    parser.add_argument(
        "--model",
        default=DEFAULT_MODEL,
        help=f"Gemini model ID (default: {DEFAULT_MODEL})",
    )
    parser.add_argument(
        "--max-chars",
        type=int,
        default=24000,
        help="Maximum characters per node cluster (default: 24000)",
    )
    parser.add_argument(
        "--filter",
        default="",
        help="Comma-separated substring filters for cluster IDs or node names (e.g. 'cpus,reserved-memory')",
    )
    parser.add_argument(
        "--max-clusters",
        type=int,
        default=0,
        help="Limit number of clusters sent to Gemini (0 = all)",
    )
    parser.add_argument(
        "--include-symbols",
        action="store_true",
        help="Include __symbols__ node (skipped by default)",
    )
    parser.add_argument(
        "--list",
        action="store_true",
        help="List parsed node clusters without calling Gemini API",
    )
    parser.add_argument(
        "--prompt",
        default=None,
        help="Custom analysis instruction for each cluster",
    )
    parser.add_argument(
        "--summarize",
        action="store_true",
        help="Run a final Gemini pass to synthesize all cluster analyses",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=None,
        help="Write markdown report to file",
    )
    args = parser.parse_args()

    dts_text = load_dts_text(args.input)
    root_header, top_nodes = parse_dts_nodes(dts_text)
    clusters = build_clusters(
        root_header,
        top_nodes,
        max_chars=args.max_chars,
        include_symbols=args.include_symbols,
    )

    if args.filter:
        terms = [t.strip().lower() for t in args.filter.split(",") if t.strip()]
        clusters = [
            c
            for c in clusters
            if any(
                t in c.cluster_id.lower()
                or t in c.description.lower()
                or any(t in n.lower() for n in c.node_names)
                for t in terms
            )
        ]

    if args.max_clusters > 0:
        clusters = clusters[: args.max_clusters]

    if args.list:
        print(f"Found {len(clusters)} cluster(s) from {args.input}:")
        for idx, c in enumerate(clusters, 1):
            lines = c.text.count("\n") + 1
            print(
                f"  [{idx:02d}] {c.cluster_id:<28} | {len(c.text):>6} chars | {lines:>4} lines | {c.description}"
            )
        return 0

    api_key = os.environ.get("GEMINI_API_KEY", "").strip()
    if not api_key:
        print("Error: GEMINI_API_KEY environment variable is not set.", file=sys.stderr)
        return 1

    if not clusters:
        print("No matching clusters found.", file=sys.stderr)
        return 1

    report_sections: List[str] = [
        f"# DTB Cluster Analysis: `{args.input}`",
        f"- Model: `{args.model}`",
        f"- Clusters analyzed: `{len(clusters)}`",
        "",
    ]

    for idx, c in enumerate(clusters, 1):
        print(
            f"[{idx}/{len(clusters)}] Analyzing cluster '{c.cluster_id}' ({len(c.text)} chars)...",
            file=sys.stderr,
        )
        prompt = build_cluster_prompt(c, args.prompt)
        analysis = call_gemini(api_key, args.model, prompt)
        section = (
            f"## {idx}. {c.cluster_id}\n"
            f"_{c.description}_\n\n"
            f"{analysis}\n"
        )
        report_sections.append(section)

    if args.summarize and len(clusters) > 1:
        print("[*] Generating overall synthesis...", file=sys.stderr)
        combined = "\n\n".join(report_sections[4:])
        synth_prompt = (
            "Dựa trên các phân tích từng cụm node DTB dưới đây, hãy tổng hợp một bản tóm tắt kiến trúc "
            "ngắn gọn (CPU/Memory/Reserved-Memory/Interrupts/Peripherals chính) cho kernel bring-up:\n\n"
            + combined[:40000]
        )
        summary = call_gemini(api_key, args.model, synth_prompt)
        report_sections.insert(4, f"## Tổng hợp (Synthesis)\n\n{summary}\n")

    final_report = "\n".join(report_sections)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(final_report, encoding="utf-8")
        print(f"Report written to {args.output}", file=sys.stderr)
    else:
        print(final_report)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
