#!/usr/bin/env python3
"""Generate docs/dashboard.html from docs/progress.json and real artefacts.

The dashboard is deliberately a *build product*: every number comes from a file
that a test run produced, never from someone editing HTML by hand.

Usage:
    python3 tools/dashboard.py [--root .]

Outputs:
    docs/dashboard.html   (self-contained: inline CSS/JS, no CDN, works offline)
"""

from __future__ import annotations

import argparse
import json
import subprocess
from datetime import datetime, timezone
from html import escape
from pathlib import Path

STATUS_LABEL = {
    "done": "done",
    "doing": "in progress",
    "todo": "todo",
    "blocked": "blocked",
}


def load_json(path: Path) -> dict:
    with path.open(encoding="utf-8") as handle:
        return json.load(handle)


def git_summary(root: Path) -> str:
    try:
        result = subprocess.run(
            ["git", "log", "-1", "--format=%h · %s (%cs)"],
            cwd=root,
            capture_output=True,
            text=True,
            check=False,
            timeout=10,
        )
        return result.stdout.strip() or "no commits yet"
    except (OSError, subprocess.SubprocessError):
        return "git unavailable"


def count_lines(root: Path) -> int:
    total = 0
    for directory in ("headers", "srcs"):
        for pattern in ("*.cpp", "*.hpp", "*.ipp", "*.tpp"):
            for path in sorted((root / directory).rglob(pattern)):
                try:
                    total += sum(
                        1 for _ in path.open(encoding="utf-8", errors="replace")
                    )
                except OSError:
                    continue
    return total


def unit_report(root: Path) -> dict:
    report_path = root / "reports" / "unit.json"
    if not report_path.exists():
        return {"total": 0, "passed": 0, "failed": 0}
    try:
        report = load_json(report_path)
    except (OSError, json.JSONDecodeError):
        return {"total": 0, "passed": 0, "failed": 0}
    return {
        "total": int(report.get("total", 0)),
        "passed": int(report.get("passed", 0)),
        "failed": int(report.get("failed", 0)),
    }


def percent(done: int, total: int) -> int:
    return 0 if total == 0 else round(done * 100 / total)


def phase_stats(phase: dict) -> tuple[int, int, int]:
    tasks = phase.get("tasks", [])
    done = sum(1 for task in tasks if task.get("done"))
    return done, len(tasks), percent(done, len(tasks))


def status_badge(status: str) -> str:
    label = STATUS_LABEL.get(status, status)
    return f'<span class="pill pill-{escape(status)}">{escape(label)}</span>'


def bar(value: int, kind: str = "") -> str:
    return (
        f'<div class="bar {kind}"><span style="width:{value}%"></span></div>'
        f'<span class="bar-label">{value}%</span>'
    )


def render_phase(phase: dict) -> str:
    done, total, pct = phase_stats(phase)
    estimate = phase.get("estimate_hours", [0, 0])
    tasks = "\n".join(
        f'<li class="{"task-done" if task["done"] else "task-todo"}">'
        f'<span class="tick">{"✓" if task["done"] else "○"}</span>'
        f"{escape(task['title'])}</li>"
        for task in phase.get("tasks", [])
    )
    return f"""
    <section class="phase" data-status="{escape(phase['status'])}">
      <header class="phase-head">
        <div class="phase-title">
          <span class="phase-id">P{phase['id']}</span>
          <h3>{escape(phase['title'])}</h3>
          {status_badge(phase['status'])}
        </div>
        <div class="phase-meta">{done}/{total} tasks · {estimate[0]}–{estimate[1]} h</div>
      </header>
      {bar(pct, 'phase-bar')}
      <details>
        <summary>tasks and gate</summary>
        <ul class="tasks">{tasks}</ul>
        <p class="gate"><strong>Gate:</strong> {escape(phase.get('gate', ''))}</p>
      </details>
    </section>
    """


def render_requirements(requirements: list[dict]) -> str:
    rows = []
    for req in requirements:
        rows.append(
            "<tr data-status='{status}' data-area='{area}'>"
            "<td class='mono'>{id}</td><td>{area}</td><td>{text}</td>"
            "<td class='mono'>P{phase}</td><td>{status}</td>"
            "<td class='dim'>{proof}</td></tr>".format(
                status=escape(req.get("status", "todo")),
                area=escape(req.get("area", "")),
                id=escape(req.get("id", "")),
                text=escape(req.get("text", "")),
                phase=req.get("phase", "?"),
                proof=escape(req.get("proof", "")),
            )
        )
    return (
        "<table class='reqs'><thead><tr><th>ID</th><th>Area</th>"
        "<th>Requirement</th><th>Phase</th><th>Status</th><th>Proof</th>"
        "</tr></thead><tbody>" + "".join(rows) + "</tbody></table>"
    )


def render_bonus(bonus: list[dict]) -> str:
    return "".join(
        f"<li class='{'task-done' if item.get('status') == 'done' else 'task-todo'}'>"
        f"<span class='tick'>{'✓' if item.get('status') == 'done' else '○'}</span>"
        f"<span class='mono'>{escape(item['id'])}</span> {escape(item['text'])}</li>"
        for item in bonus
    )


def render_risks(risks: list[dict]) -> str:
    return "".join(
        f"<tr><td><span class='pill pill-{escape(risk['level'])}'>"
        f"{escape(risk['level'])}</span></td><td>{escape(risk['text'])}</td>"
        f"<td class='dim'>{escape(risk['mitigation'])}</td></tr>"
        for risk in risks
    )


CSS = """
:root {
  --bg: #0e1116;
  --panel: #161b23;
  --panel-2: #1c222c;
  --line: #2a3240;
  --text: #e6edf3;
  --dim: #96a1b3;
  --accent: #58c4dd;
  --done: #3ddc97;
  --doing: #f5c451;
  --todo: #6b7688;
  --blocked: #f4737d;
}
* { box-sizing: border-box; }
body {
  margin: 0; background: var(--bg); color: var(--text);
  font: 15px/1.55 ui-sans-serif, system-ui, -apple-system, "Segoe UI", Roboto, sans-serif;
}
.wrap { max-width: 1120px; margin: 0 auto; padding: 40px 24px 64px; }
header.top { display: flex; justify-content: space-between; gap: 24px; align-items: flex-end;
  border-bottom: 1px solid var(--line); padding-bottom: 22px; margin-bottom: 28px; flex-wrap: wrap; }
h1 { margin: 0 0 6px; font-size: 30px; letter-spacing: -0.02em; }
h1 .accent { color: var(--accent); }
.sub { color: var(--dim); font-size: 14px; }
.grid { display: grid; gap: 14px; grid-template-columns: repeat(auto-fit, minmax(160px, 1fr)); margin-bottom: 30px; }
.card { background: var(--panel); border: 1px solid var(--line); border-radius: 12px; padding: 16px; }
.card .label { color: var(--dim); font-size: 12px; text-transform: uppercase; letter-spacing: .08em; }
.card .value { font-size: 26px; font-weight: 650; margin-top: 6px; font-variant-numeric: tabular-nums; }
.card .hint { color: var(--dim); font-size: 12px; margin-top: 4px; }
.bar { background: var(--panel-2); border-radius: 99px; height: 8px; overflow: hidden; flex: 1; }
.bar span { display: block; height: 100%; border-radius: 99px; background: linear-gradient(90deg, #2f9e8f, var(--done)); }
.bar.fail span { background: linear-gradient(90deg, #b23a48, var(--blocked)); }
.bar-row { display: flex; align-items: center; gap: 12px; }
.bar-label { color: var(--dim); font-size: 12px; min-width: 38px; text-align: right; }
h2 { font-size: 18px; margin: 36px 0 14px; letter-spacing: -0.01em; }
.phase { background: var(--panel); border: 1px solid var(--line); border-radius: 12px; padding: 16px 18px; margin-bottom: 12px; }
.phase-head { display: flex; justify-content: space-between; gap: 16px; align-items: baseline; flex-wrap: wrap; }
.phase-title { display: flex; align-items: center; gap: 10px; }
.phase-title h3 { margin: 0; font-size: 16px; font-weight: 600; }
.phase-id { font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 12px;
  color: var(--accent); border: 1px solid var(--line); border-radius: 6px; padding: 2px 6px; }
.phase-meta { color: var(--dim); font-size: 12px; }
.phase .bar { margin: 12px 0 10px; }
.pill { font-size: 11px; text-transform: uppercase; letter-spacing: .07em; padding: 3px 8px;
  border-radius: 99px; border: 1px solid transparent; }
.pill-done { color: var(--done); background: rgba(61,220,151,.12); border-color: rgba(61,220,151,.35); }
.pill-doing { color: var(--doing); background: rgba(245,196,81,.12); border-color: rgba(245,196,81,.35); }
.pill-todo { color: var(--todo); background: rgba(107,118,136,.14); border-color: rgba(107,118,136,.35); }
.pill-blocked, .pill-high { color: var(--blocked); background: rgba(244,115,125,.12); border-color: rgba(244,115,125,.35); }
.pill-medium { color: var(--doing); background: rgba(245,196,81,.12); border-color: rgba(245,196,81,.35); }
.pill-low { color: var(--dim); background: rgba(150,161,179,.12); border-color: rgba(150,161,179,.3); }
details summary { cursor: pointer; color: var(--dim); font-size: 13px; margin-top: 4px; }
.tasks { list-style: none; padding: 0; margin: 10px 0 12px; display: grid; gap: 6px; }
.tasks li { display: flex; gap: 9px; align-items: baseline; font-size: 14px; }
.tick { font-family: ui-monospace, monospace; width: 14px; color: var(--todo); }
.task-done .tick { color: var(--done); }
.task-done { color: var(--dim); }
.gate { margin: 5px 0 2px; font-size: 13px; color: var(--dim); background: var(--panel-2);
  border-left: 2px solid var(--accent); padding: 8px 12px; border-radius: 0 8px 8px 0; }
.filters { display: flex; gap: 8px; margin: 0 0 12px; flex-wrap: wrap; }
.filters button { background: var(--panel); color: var(--dim); border: 1px solid var(--line);
  border-radius: 8px; padding: 6px 12px; font: inherit; font-size: 13px; cursor: pointer; }
.filters button[aria-pressed="true"] { color: var(--text); border-color: var(--accent); }
table { width: 100%; border-collapse: collapse; background: var(--panel); border: 1px solid var(--line);
  border-radius: 12px; overflow: hidden; font-size: 13.5px; }
th, td { text-align: left; padding: 9px 12px; border-bottom: 1px solid var(--line); vertical-align: top; }
th { color: var(--dim); font-weight: 500; font-size: 12px; text-transform: uppercase; letter-spacing: .06em;
  background: var(--panel-2); }
tr:last-child td { border-bottom: none; }
.mono { font-family: ui-monospace, SFMono-Regular, Menlo, monospace; font-size: 12.5px; color: var(--dim); }
.dim { color: var(--dim); }
footer { margin-top: 44px; border-top: 1px solid var(--line); padding-top: 18px; color: var(--dim); font-size: 12.5px; }
footer code { color: var(--text); }
"""

JS = """
const buttons = document.querySelectorAll('[data-filter]');
const phases = document.querySelectorAll('.phase');
const rows = document.querySelectorAll('tr[data-status]');
function apply(filter) {
  buttons.forEach((button) => button.setAttribute('aria-pressed',
    String(button.dataset.filter === filter)));
  phases.forEach((phase) => {
    phase.style.display = (filter === 'all' || phase.dataset.status === filter) ? '' : 'none';
  });
  rows.forEach((row) => {
    row.style.display = (filter === 'all' || row.dataset.status === filter) ? '' : 'none';
  });
}
buttons.forEach((button) => button.addEventListener('click', () => apply(button.dataset.filter)));
apply('all');
"""


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=".", help="repository root")
    args = parser.parse_args()

    root = Path(args.root).resolve()
    data = load_json(root / "docs" / "progress.json")
    phases = data.get("phases", [])

    total_tasks = sum(len(phase.get("tasks", [])) for phase in phases)
    done_tasks = sum(
        1 for phase in phases for task in phase.get("tasks", []) if task.get("done")
    )
    overall = percent(done_tasks, total_tasks)
    done_phases = sum(1 for phase in phases if phase.get("status") == "done")

    report = unit_report(root)
    requirements = data.get("requirements", [])
    req_done = sum(1 for req in requirements if req.get("status") == "done")
    loc = count_lines(root)

    dashboard = f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{escape(data.get('project', 'webserv'))} — dashboard</title>
<style>{CSS}</style>
</head>
<body>
<div class="wrap">
  <header class="top">
    <div>
      <h1>{escape(data.get('project', 'webserv'))} <span class="accent">dashboard</span></h1>
      <div class="sub">{escape(data.get('tagline', ''))} · {escape(data.get('version', ''))} ·
        branch <code>{escape(data.get('branch', ''))}</code> ·
        {escape(', '.join(data.get('authors', [])))}</div>
    </div>
    <div class="sub">updated {escape(data.get('updated', ''))}</div>
  </header>

  <div class="grid">
    <div class="card"><div class="label">Overall</div>
      <div class="value">{overall}%</div><div class="hint">{done_tasks}/{total_tasks} tasks</div></div>
    <div class="card"><div class="label">Phases done</div>
      <div class="value">{done_phases}/{len(phases)}</div>
      <div class="hint">mandatory freeze at P9</div></div>
    <div class="card"><div class="label">Unit tests</div>
      <div class="value">{report['passed']}/{report['total']}</div>
      <div class="hint">{report['failed']} failing</div></div>
    <div class="card"><div class="label">Requirements</div>
      <div class="value">{req_done}/{len(requirements)}</div>
      <div class="hint">mandatory checklist</div></div>
    <div class="card"><div class="label">C++ lines</div>
      <div class="value">{loc}</div><div class="hint">headers/ + srcs/</div></div>
    <div class="card"><div class="label">Last commit</div>
      <div class="value" style="font-size:13px">{escape(git_summary(root))}</div></div>
  </div>

  <div class="bar-row" style="margin-bottom:8px">
    {bar(overall)}
  </div>

  <h2>Phases</h2>
  <div class="filters">
    <button data-filter="all" aria-pressed="true">all</button>
    <button data-filter="doing">in progress</button>
    <button data-filter="todo">todo</button>
    <button data-filter="done">done</button>
  </div>
  {''.join(render_phase(phase) for phase in phases)}

  <h2>Mandatory checklist</h2>
  {render_requirements(requirements)}

  <h2>Bonus</h2>
  <div class="card"><ul class="tasks">{render_bonus(data.get('bonus', []))}</ul></div>

  <h2>Risks</h2>
  <table><thead><tr><th>Level</th><th>Risk</th><th>Mitigation</th></tr></thead>
  <tbody>{render_risks(data.get('risks', []))}</tbody></table>

  <footer>
    Generated by <code>make dashboard</code> from <code>docs/progress.json</code>,
    <code>reports/unit.json</code>, <code>headers/</code> and <code>srcs/</code>.
    Do not edit this file by hand.
    · {datetime.now(timezone.utc).strftime('%Y-%m-%d %H:%M UTC')}
  </footer>
</div>
<script>{JS}</script>
</body>
</html>
"""

    output = root / "docs" / "dashboard.html"
    output.write_text(dashboard, encoding="utf-8")
    print(f"dashboard: {output} ({overall}% overall)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
